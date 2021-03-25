/*
 * cntlr_tlv_generator.c - tlv building function
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: jakob.olsson@iopsys.eu
 *
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <net/if_arp.h>
#include <pthread.h>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>

#include <easy/easy.h>
#include <wifi.h> // TODO: remove wifi.h

#include <map1905/map2.h>
#include <map1905/maputils.h>
#include <wsc.h>

#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "config.h"
#include "cntlr.h"
#include "cntlr_ubus.h"

#include "cntlr_map_debug.h"
#include "cntlr_tlv_generator.h"

/**
 * TODO: move to appropriate utils file
 * Convert wifi.h security format to WSC format
 */
uint16_t wifi_sec_to_auth_types(enum wifi_security sec)
{
	uint16_t auth_type = 0;

	if (sec >= WIFI_SECURITY_WPA) {
		if (sec == WIFI_SECURITY_WPA2) {
			auth_type = WPS_AUTH_WPA;
		} else if (sec == WIFI_SECURITY_WPA) {
			auth_type = WPS_AUTH_WPA;
		} else if ((sec & WIFI_SECURITY_WPA) && (sec & WIFI_SECURITY_WPA2)) {
			auth_type |= WPS_AUTH_WPA;
			auth_type |= WPS_AUTH_WPA2;
		}
	} else if (sec >= WIFI_SECURITY_WPAPSK) {
		if (sec == WIFI_SECURITY_WPA2PSK) {
			auth_type = WPS_AUTH_WPA2PSK;
		} else if (sec == WIFI_SECURITY_WPAPSK) {
			auth_type = WPS_AUTH_WPAPSK;
		} else if ((sec & WIFI_SECURITY_WPAPSK) && (sec & WIFI_SECURITY_WPA2PSK)) {
			auth_type |= WPS_AUTH_WPAPSK;
			auth_type |= WPS_AUTH_WPA2PSK;
		}
	} else if (sec == WIFI_SECURITY_NONE)
		auth_type = WPS_AUTH_OPEN;
	//TODO: ciphers (if any)

	return auth_type;
}


uint8_t *extract_tlv_by_type(struct cmdu_cstruct *cmdu, uint8_t tlv_type)
{
	uint8_t *tlv;
	int i;

	for (i = 0; i < cmdu->num_tlvs; i++) {
		tlv = cmdu->tlvs[i];
		if (*tlv == tlv_type)
			return tlv;
	}

	return NULL;

}

struct tlv_default_8021q_settings *cntlr_gen_8021q_settings(struct controller *c,
		struct agent_policy *a)
{
	struct tlv_default_8021q_settings *p;

	p = (struct tlv_default_8021q_settings *) calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_DEFAULT_8021Q_SETTINGS;
	p->primary_vid = a->pvid;
	p->pcp = a->pcp_default;

	return p;
}

struct tlv_traffic_sep_policy *cntlr_gen_traffic_sep_policy(struct controller *c,
	struct cmdu_cstruct *cmdu)
{
	struct tlv_traffic_sep_policy *p;
	struct iface_credential *cred;
	int i = 0;

	p = (struct tlv_traffic_sep_policy *) calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_TRAFFIC_SEPARATION_POLICY;
	p->nbr_ssid = c->cfg.num_fh;
	p->data = calloc(p->nbr_ssid, sizeof(*(p->data)));
	if (!p->data) {
		map_free_tlv_cstruct((uint8_t *) p);
		return NULL;
	}

	list_for_each_entry(cred, &c->cfg.fhlist, list) {
		int len;

		len = strlen((char *)cred->ssid);

		p->data[i].ssid_len = len;
		p->data[i].vid = cred->vlanid;
		p->data[i].ssid = calloc(1, len + 1);
		if (!p->data[i].ssid)
			continue;

		strncpy(p->data[i].ssid, (char *)cred->ssid, len);
		i++;
	}

	return p;
}

struct tlv_wsc *cntlr_gen_wsc(struct controller *c,
	struct cmdu_cstruct *cmdu, struct cmdu_cstruct *rec_cmdu,
	struct iface_credential *cred)
{
	struct tlv_ap_radio_basic_cap *ap_caps = NULL;
	struct tlv_wsc *m2, *m1;
	enum wifi_band band = BAND_UNKNOWN;
	struct mdata cfg = {0};
	int i, rv;

	ap_caps = (struct tlv_ap_radio_basic_cap *) extract_tlv_by_type(rec_cmdu,
			MAP_TLV_AP_RADIO_BASIC_CAPABILITIES);
	if (!ap_caps)
		return NULL;

	m1 = (struct tlv_wsc *) extract_tlv_by_type(rec_cmdu,
			TLV_TYPE_WSC);
	if (!m1)
		return NULL;

	/* determine radio frequency */
	for (i = 0; i < ap_caps->operating_classes_nr; i++) {
		if (ap_caps->operating_class[i].op_class >= 81 &&
				ap_caps->operating_class[i].op_class <= 84)
			band = BAND_2;
		else if (ap_caps->operating_class[i].op_class >= 112 &&
				ap_caps->operating_class[i].op_class <= 130)
			band = BAND_5;

	}

	if (cred->band != band)
		return NULL;

	m2 = (struct tlv_wsc *) calloc(1, sizeof(struct tlv_wsc));
	if (!m2)
		return NULL;

	m2->tlv_type = TLV_TYPE_WSC;

	cfg.input.auth_types = wifi_sec_to_auth_types(cred->sec);

	/* backhaul STA - DEPRECATED
	 * cfg.input.mapie |= (cred->mode == WIFI_MODE_STA ? 1 << 7 : 0);
	 */
	/* backhaul BSS */
	cfg.input.mapie |= (cred->multi_ap & 0x01) << 6;
	cfg.input.mapie |= (cred->mode == AP_WIFI_BBSS ? (1 << 6) : 0);
	/* fronthaul BSS */
	cfg.input.mapie |= (cred->multi_ap & 0x02) << 4;
	cfg.input.mapie |= (cred->mode == AP_WIFI_FBSS ? (1 << 5) : 0);
	/* backhaul STA */
	cfg.input.mapie |= (cred->disallow_bsta << 2);
	/* teardown bit */
	//cfg.input.mapie |= 1 << 4;

	memcpy(cfg.input.ssid, cred->ssid, 32);
	memcpy(cfg.input.network_key, cred->key, 64);

	cfg.input.encryption_types = 0; // Will not match any
	if (!cred->br) {
		memcpy(cfg.input.bridge, c->cfg.al_bridge, sizeof(c->cfg.al_bridge));
	} else {
		cfg.input.vid = cred->br->id;
		memcpy(cfg.input.bridge, cred->br->network,
				strlen(cred->br->network));
		memcpy(cfg.input.proto, cred->br->proto,
				strlen(cred->br->proto));

		if (!strcmp(cfg.input.proto, "static"))
			cfg.input.br_ip = cred->br->ipaddr.addr.ip4.s_addr;
	}
	memcpy(cfg.input.bk_ssid, cred->bk_ssid, sizeof(cred->bk_ssid));
	memcpy(cfg.input.bk_key, cred->bk_key, sizeof(cred->bk_key));


	rv = wscBuildM2(m1->wsc_frame, m1->wsc_frame_size, &m2->wsc_frame,
			&m2->wsc_frame_size, band, NULL, &cfg);
	if (!rv)
		err("Failed to build m2!\n");

	return m2;
}

struct tlv_ap_radio_identifier *cntlr_gen_ap_radio_identifier(struct controller *c,
		struct cmdu_cstruct *cmdu, uint8_t *hwaddr)
{
	struct tlv_ap_radio_identifier *p;

	p = (struct tlv_ap_radio_identifier *)calloc(1,
			sizeof(struct tlv_ap_radio_identifier));
	if (!p) {
		fprintf(stderr, "failed to malloc tlv\n");
		return NULL;
	}

	p->tlv_type = MAP_TLV_AP_RADIO_IDENTIFIER;
	memcpy(p->radio_id, hwaddr, 6);

	return p;
}

struct tlv_supp_service *cntlr_gen_supp_service(struct controller *c,
		struct cmdu_cstruct *cmdu)
{
	struct tlv_supp_service *p;
	int i;

	p = (struct tlv_supp_service *)calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_SUPPORTED_SERVICE;
	p->supported_services_list = 1;
	p->supported_services = calloc(p->supported_services_list,
			sizeof(*p->supported_services));
	if (!p->supported_services) {
		map_free_tlv_cstruct((uint8_t *) p);
		return NULL;
	}

	for (i = 0; i < p->supported_services_list; i++)
		p->supported_services[i].service = SUPPORTED_SERVICE_MULTIAP_CONTROLLER;

	return p;
}

struct tlv_map_profile *cntlr_gen_map_profile(struct controller *c,
		struct cmdu_cstruct *cmdu)
{
	struct tlv_map_profile *p;

	p = calloc(1, sizeof(struct tlv_map_profile));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_MULTIAP_PROFILE;
	p->profile = 0x02;

	return p;
}

struct tlv_ch_scan_rep_policy *cntlr_gen_ch_scan_rep_policy(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu)
{
	struct tlv_ch_scan_rep_policy *p;

	p = calloc(1, sizeof(struct tlv_ch_scan_rep_policy));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_CHANNEL_SCAN_REPORTING_POLICY;
	p->ch_scans = a->report_scan;

	return p;
}

struct tlv_al_mac *cntlr_gen_al_mac(struct controller *c, uint8_t *hwaddr)
{
	struct tlv_al_mac *p;

	p = calloc(1, sizeof(struct tlv_al_mac));
	if (!p)
		return NULL;

	p->tlv_type = TLV_TYPE_AL_MAC_ADDRESS_TYPE;
	memcpy(p->al_mac_address, hwaddr, 6);

	return p;
}

struct tlv_unsuccess_assoc_policy *cntlr_gen_unsuccess_assoc_policy(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu)
{
	struct tlv_unsuccess_assoc_policy *p;

	p = calloc(1, sizeof(struct tlv_unsuccess_assoc_policy));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_UNSUCCESS_ASSOCIATION_POLICY;
	p->report = a->report_sta_assocfails;
	p->max_reporting_rate = a->report_sta_assocfails_rate;

	return p;
}

struct tlv_supported_freq_band *cntlr_gen_supported_freq_band(struct controller *c,
		uint8_t freq_band)
{
	struct tlv_supported_freq_band *p;

	p = calloc(1, sizeof(struct tlv_supported_freq_band));
	if (!p)
		return NULL;

	p->tlv_type = TLV_TYPE_SUPPORTED_FREQ_BAND;
	p->freq_band = freq_band;

	return p;
}

struct tlv_backhaul_bss_config *cntlr_gen_backhaul_bss_config(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu, const uint8_t *bssid)
{
	struct tlv_backhaul_bss_config *p;

	p = calloc(1, sizeof(struct tlv_backhaul_bss_config));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_BACKHAUL_BSS_CONFIG;
	memcpy(p->bssid, bssid, 6);
	p->p1 = a->disallow_bsta_p1;
	p->p2 = a->disallow_bsta_p2;

	return p;
}

struct tlv_steering_policy *cntlr_gen_steering_policy(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu, int num_radio, uint8_t *radiolist)
{
	int i = 0, index;
	struct tlv_steering_policy *p;
	struct stax *x;
	uint8_t sta_mac[6] = {0};

	p = calloc(1, sizeof(struct tlv_steering_policy));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_STEERING_POLICY;

	p->local_disallowed_sta_nr = 0;
	list_for_each_entry(x, &a->steer_exlist, list) {
		p->local_disallowed_sta_nr++;
		index = p->local_disallowed_sta_nr - 1;
		p->local_disallowed_sta_macs = realloc(p->local_disallowed_sta_macs,
				p->local_disallowed_sta_nr * sizeof(*p->local_disallowed_sta_macs));
		if (!p->local_disallowed_sta_macs)
			goto fail_alloc;

		hwaddr_aton(x->macstring, sta_mac);
		memcpy(p->local_disallowed_sta_macs[index].addr, sta_mac, 6);
	}

	p->btm_disallowed_sta_nr = 0;
	list_for_each_entry(x, &a->btmsteer_exlist, list) {
		p->btm_disallowed_sta_nr++;
		index = p->btm_disallowed_sta_nr - 1;
		p->btm_disallowed_sta_macs = realloc(p->btm_disallowed_sta_macs,
				p->btm_disallowed_sta_nr * sizeof(*p->btm_disallowed_sta_macs));
		if (!p->btm_disallowed_sta_macs)
			goto fail_alloc;

		hwaddr_aton(x->macstring, sta_mac);
		memcpy(p->btm_disallowed_sta_macs[index].addr, sta_mac, 6);
	}

	p->control_policy_radio_nr = num_radio;
	p->control_policy = calloc(p->control_policy_radio_nr,
			sizeof(*p->control_policy));
	if (!p->control_policy)
		goto fail_alloc;

	for (i = 0; i < p->control_policy_radio_nr; i++) {
		memcpy(p->control_policy[i].radio_id, &radiolist[i*6], 6);
		p->control_policy[i].steering_policy = a->policy;
		p->control_policy[i].channel_utilization_thres =
							a->util_threshold;
		p->control_policy[i].rcpi_steering_thres =
							a->rcpi_threshold;
	}

	return p;

fail_alloc:
	if (p->local_disallowed_sta_macs)
		free(p->local_disallowed_sta_macs);
	if (p->btm_disallowed_sta_macs)
		free(p->btm_disallowed_sta_macs);

	free(p);

	return NULL;
}

struct tlv_metric_report_policy *cntlr_gen_metric_report_policy(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu, int num_radio, uint8_t *radiolist)
{
	int i = 0;
	struct tlv_metric_report_policy *p;

	p = calloc(1, sizeof(struct tlv_metric_report_policy));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_METRIC_REPORTING_POLICY;
	p->interval = a->report_metric_periodic;
	p->metric_reporting_policy_radio_nr = num_radio;
	p->metric_reporting_policy = calloc(p->metric_reporting_policy_radio_nr,
					sizeof(*p->metric_reporting_policy));

	if (!p->metric_reporting_policy) {
		free(p);
		return NULL;
	}

	for (i = 0; i < p->metric_reporting_policy_radio_nr; i++) {
		memcpy(p->metric_reporting_policy[i].radio_id, &radiolist[i*6], 6);
		p->metric_reporting_policy[i].rcpi_thres =
						a->report_rcpi_threshold;
		p->metric_reporting_policy[i].rcpi_hysteresis_margin =
						a->rcpi_hysteresis_margin;
		p->metric_reporting_policy[i].channel_utilization_thres =
						a->report_util_threshold;
		p->metric_reporting_policy[i].is_assoc_sta_traffic_stats =
						a->include_sta_stats;
		p->metric_reporting_policy[i].is_assoc_sta_link_metrics =
						a->include_sta_metric;
	}

	return p;
}

struct tlv_supported_role *cntlr_gen_supported_role(struct controller *c,
		uint8_t role)
{
	struct tlv_supported_role *p;

	p = calloc(1, sizeof(struct tlv_supported_role));
	if (!p)
		return NULL;

	p->tlv_type = TLV_TYPE_SUPPORTED_ROLE;
	p->role = role;

	return p;
}

struct tlv_client_info *cntlr_gen_client_info(struct controller *c,
		uint8_t *sta, uint8_t *bssid)
{
	struct tlv_client_info *p;

	p = calloc(1, sizeof(struct tlv_client_info));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_CLIENT_INFO;
	memcpy(p->bssid, bssid, 6);
	memcpy(p->client_addr, sta, 6);

	return p;
}

struct tlv_backhaul_steer_req *cntlr_gen_backhaul_steer_req(struct controller *c,
		uint8_t *bssid, uint8_t *bkhaul, uint8_t op_class,
		uint8_t channel)
{
	struct tlv_backhaul_steer_req *p;

	p = calloc(1, sizeof(struct tlv_backhaul_steer_req));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_BACKHAUL_STEERING_REQUEST;
	memcpy(p->bssid, bssid, 6);
	memcpy(p->addr, bkhaul, 6);

	p->channel = channel;
	p->op_class = op_class;
	return p;
}

struct tlv_steer_Req *cntlr_gen_client_steering_req(
		char *bss_id, uint32_t steer_timeout,
		uint32_t sta_nr, char sta_id[][18], uint32_t bssid_nr,
		char target_bbsid[][18], uint32_t request_mode)
{
	int j = 0;
	struct tlv_steer_Req *p = NULL;

	trace("%s: --->\n", __func__);
	p = calloc(1, sizeof(struct tlv_steer_Req));
	if (!p) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	p->tlv_type = MAP_TLV_STEERING_REQUEST;
	hwaddr_aton(bss_id, p->bssid);

	//Here we need to know if the this is for
	//STA mandate or a STA opportunity
	if (request_mode == 1) {
		p->request_mode = 0x01;
		p->steer_opp_window = 0x00;
	} else if (request_mode == 0) {
		p->request_mode = 0x00;
		p->steer_opp_window = steer_timeout;
		p->target_bssid_list_cnt = 0x00;
		p->steering_req_target_bssids = NULL;
	} else {
		fprintf(stderr, "Unknown request mode\n");
		goto fail_p;
	}

	//Here we need to fill the BTM bits
	p->btm_disassoc_imminent = 0x00; //TODO default value
	p->btm_abridged = 0x00; //TODO default value
	p->reserved = 0x00;
	p->btm_disassoc_timer = 0x00; //TODO default value

	p->sta_list_cnt = (uint8_t) sta_nr;

	if (p->sta_list_cnt > 0) {
		p->steering_req_macs = calloc(p->sta_list_cnt,
					sizeof(*p->steering_req_macs));
		if (!p->steering_req_macs) {
			fprintf(stderr, "|%s:%d| out of memory!\n",
				__func__, __LINE__);
			p->sta_list_cnt = 0;
			goto fail_p;
		}
	}

	for (j = 0; j < p->sta_list_cnt; j++)
		hwaddr_aton(sta_id[j], p->steering_req_macs[j].addr);

	p->target_bssid_list_cnt = (uint8_t) bssid_nr;

	if (p->target_bssid_list_cnt > 0) {
		p->steering_req_target_bssids = calloc(
						p->target_bssid_list_cnt,
						sizeof(*p->steering_req_target_bssids));

		if (!p->steering_req_target_bssids) {
			fprintf(stderr, "|%s:%d| out of memory!\n",
				__func__, __LINE__);
			p->target_bssid_list_cnt = 0;
			goto fail_p;
		}
	}
	for (j = 0; j < p->target_bssid_list_cnt; j++) {
		hwaddr_aton(target_bbsid[j], p->steering_req_target_bssids[j].bssid);
		p->steering_req_target_bssids[j].op_class = 0x00;
		p->steering_req_target_bssids[j].channel = 0x00;
	}
	return p;

fail_p:
	if (p != NULL)
		map_free_tlv_cstruct((uint8_t *) p);
	return NULL;
}

#if PROFILE2
struct tlv_profile2_steer_req *cntlr_gen_client_steering_req_pr2(
		char *bss_id, uint32_t steer_timeout,
		uint32_t sta_multi_nr, char sta_multi_id[][18], uint32_t bssid_multi_nr,
		char target_bbsid_multi[][18], uint32_t request_mode)
{
	int j = 0;
	struct tlv_profile2_steer_req p1 = NULL;

	p1 = calloc(1, sizeof(struct tlv_profile2_steer_req));
	if (!p1) {
		fprintf(stderr, "failed to malloc cmdu\n");
		goto fail_cmdu;
	}

	p1->tlv_type = MAP_TLV_PROFILE2_STEERING_REQ;
	hwaddr_aton(bss_id, p1->bssid);

	//Here we need to know if the this is for
	//STA mandate or a STA opportunity
	if (request_mode == 1) {
		p1->req_mode = 0x01;
		p1->steering_opt_win = 0x00;
	} else if (request_mode == 0) {
		p1->req_mode = 0x00;
		p1->steering_opt_win = steer_timeout;
		p1->target_bssid_count = 0x00;
		p1->target_data = NULL;
	} else {
		fprintf(stderr, "Unknown request mode\n");
		goto fail_p;
	}

	//Here we need to fill the BTM bits
	p1->btm_imminent_bit = 0x00; //TODO default value
	p1->btm_abridged_bit = 0x00; //TODO default value
	p1->btm_dis_timer = 0x00; //TODO default value
	p1->sta_list_count = (uint8_t) sta_multi_nr;

	if (p1->sta_list_count > 0) {
		p1->sta_mac = calloc(p1->sta_list_count,
				sizeof(*p1->sta_mac));
		if (!p1->sta_mac) {
			fprintf(stderr, "|%s:%d| out of memory!\n",
				__func__, __LINE__);
			p1->sta_list_count = 0;
			goto fail_p;
		}
	}

	for (j = 0; j < p1->sta_list_count; j++)
		hwaddr_aton(sta_multi_id[j], p1->sta_mac[j].mac);

	p1->target_bssid_count = bssid_multi_nr;
	//Here we also need the bssid mapped to the STAs
	if (p1->target_bssid_count > 0) {
		p1->target_data = calloc(p1->target_bssid_count,
					sizeof(*p1->target_data));

		if (!p1->target_data) {
			fprintf(stderr, "|%s:%d| out of memory!\n",
				__func__, __LINE__);
			p1->target_bssid_count = 0;
			goto fail_p;
		}
	}

	for (j = 0; j < p1->target_bssid_count; j++) {
		hwaddr_aton(target_bbsid_multi[j], p1->target_data[j].bssid);
		p1->target_data[j].bss_op_class = 0x00;
		//TODO filled as a default value now
		p1->target_data[j].bss_ch = 0x00;
		//TODO filled as a default value now
	}
	return p1;

fail_p:
	if (p1 != NULL)
		map_free_tlv_cstruct((uint8_t *) p1);
	return NULL;
}
#endif

struct tlv_client_assoc_control_req *cntlr_gen_assoc_control_req(
		uint8_t *bss_id, uint32_t assoc_cntl_mode, uint32_t assoc_timeout,
		uint32_t sta_nr, uint8_t sta_id[][18])
{
	struct tlv_client_assoc_control_req *p = NULL;
	int j = 0;

	p = calloc(1, sizeof(struct tlv_client_assoc_control_req));
	if (!p) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	p->tlv_type = MAP_TLV_CLIENT_ASSOCIATION_CONTROL_REQUEST;
	hwaddr_aton(bss_id, p->bssid);
	p->validity_period = assoc_timeout;
	p->assoc_control = assoc_cntl_mode;
	p->sta_list_cnt = sta_nr;

	if (p->sta_list_cnt > 0) {
		p->client_assoc_ctrl_req_stas = calloc(p->sta_list_cnt,
							sizeof(*p->client_assoc_ctrl_req_stas));
		if (!p->client_assoc_ctrl_req_stas) {
			fprintf(stderr, "|%s:%d| out of memory!\n",
				__func__, __LINE__);
			p->sta_list_cnt = 0;
			goto fail_p;
		}
	}
	for (j = 0; j < p->sta_list_cnt; j++)
		hwaddr_aton(sta_id[j], p->client_assoc_ctrl_req_stas[j].addr);

	return p;
fail_p:
	if (p != NULL)
		map_free_tlv_cstruct((uint8_t *) p);
	return NULL;
}

struct tlv_ap_metric_query *cntlr_gen_ap_metric_query(struct controller *c,
		uint8_t num_bss, uint8_t *bsslist)
{
	uint8_t i;
	struct tlv_ap_metric_query *p;

	p = calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_AP_METRIC_QUERY;
	p->bssid_nr = num_bss;
	if (p->bssid_nr > 0) {
		p->ap_metric_query_bssid = calloc(p->bssid_nr,
				sizeof(*p->ap_metric_query_bssid));
		if (!p->ap_metric_query_bssid) {
			free(p);
			return NULL;
		}
	}

	for (i = 0; i < p->bssid_nr; i++)
		memcpy(p->ap_metric_query_bssid[i].bssid, &bsslist[i * 6], 6);

	return p;
}

struct tlv_sta_mac *cntlr_gen_sta_mac(struct controller *c, uint8_t *sta)
{
	struct tlv_sta_mac *p;

	if (!sta)
		return NULL;

	p = calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->tlv_type = MAP_TLV_STA_MAC_ADDRESS;
	memcpy(p->addr, sta, 6);

	return p;
}

struct tlv_searched_role *cntlr_gen_searched_role(struct controller *c,
		uint8_t role)
{
	struct tlv_searched_role *p;

	p = calloc(1, sizeof(struct tlv_searched_role));
	if (!p)
		return NULL;

	p->tlv_type = TLV_TYPE_SEARCHED_ROLE;
	p->role = role;

	return p;
}

struct tlv_autoconf_freq_band *cntlr_gen_autoconf_freq_band(struct controller *c,
		uint8_t band)
{
	struct tlv_autoconf_freq_band *p;

	p = calloc(1, sizeof(struct tlv_autoconf_freq_band));
	if (!p)
		return NULL;

	p->tlv_type = TLV_TYPE_AUTOCONFIG_FREQ_BAND;
	p->freq_band = band;

	return p;
}
