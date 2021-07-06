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

#include <i1905_wsc.h>

#include <uci.h>

#include <easy/easy.h>
#include <wifi.h>

#include <timer_impl.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <map22.h>
#include <map_module22.h>

//#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "liblist.h"
#include "config.h"
#include "comm.h"
#include "msgqueue.h"
#include "worker.h"
#include "cntlr.h"
#include "cntlr_tlv_generator.h"
#include "cntlr_cmdu_generator.h"
#include "cntlr_map.h"

static void cmdu_defaults(struct controller *c, struct cmdu_buff *cmdu,
		uint8_t *origin, char *intf_name, uint16_t type)
{
//	memcpy(cmdu->origin, origin, 6);
//	if (intf_name)
//		strncpy(cmdu->intf_name, intf_name,
//				sizeof(cmdu->intf_name) - 1);
//	else
//		strncpy(cmdu->intf_name, c->cfg.al_bridge, sizeof(cmdu->intf_name) - 1);
//
//	cmdu->message_type = type;
}

struct cmdu_buff *cntlr_gen_ap_autoconfig_renew(struct controller *c,
		uint8_t *dst)
{
	struct cmdu_buff *resp;
	struct tlv *t;
	int ret;
	uint16_t mid = 0;

	resp = cmdu_alloc_simple(CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW, &mid);
	if (!resp) {
		trace("%s: -ENOMEM\n", __func__);
		return -1;
	}

	ret = cntlr_gen_supp_role(c, resp, IEEE80211_ROLE_REGISTRAR);
	if (ret)
		goto out;

	ret = cntlr_gen_al_mac(c, resp, c->almac);
	if (ret)
		goto out;

	/* Hard-code dummy 5GHz, ignored by agent according to spec */
	ret = cntlr_gen_supported_freq_band(c, resp, IEEE80211_FREQUENCY_BAND_5_GHZ);
	if (ret)
		goto out;

	cmdu_put_eom(resp);
	memcpy(resp->origin, dst, 6);
	return resp;
out:
	cmdu_free(resp);
	return NULL;
}

struct cmdu_buff *cntlr_gen_ap_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name)
{
	return NULL;
//	struct cmdu_cstruct *cmdu;
//
//	cmdu = (struct cmdu_cstruct *)calloc(1,	sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, origin, intf_name, CMDU_AP_CAPABILITY_QUERY);
//
//	return cmdu;
}

struct cmdu_buff *cntlr_gen_client_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta, uint8_t *bssid)
{
	return NULL;
//	struct tlv_client_info *p;
//	struct cmdu_cstruct *cmdu;
//
//	cmdu = (struct cmdu_cstruct *)calloc(1,
//			sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, origin, intf_name, CMDU_CLIENT_CAPABILITY_QUERY);
//
//	p = cntlr_gen_client_info(c, sta, bssid);
//	if (!p)
//		goto fail_cmdu;
//
//	cmdu->num_tlvs = 1;
//	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
//			sizeof(uint8_t *));
//
//	if (!cmdu->tlvs)
//		goto fail_p;
//
//	cmdu->tlvs[0] = (uint8_t *)p;
//
//	return cmdu;
//fail_p:
//	map_free_tlv_cstruct((uint8_t *) p);
//fail_cmdu:
//	map_free_cmdu(cmdu);
//	return NULL;
}

struct cmdu_buff *cntlr_gen_beacon_metrics_query(struct controller *c,
		uint8_t *agent_mac, uint8_t *sta_addr, uint8_t opclass,
		uint8_t channel, uint8_t *bssid,
		uint8_t reporting_detail, char *ssid,
		uint8_t num_report, struct sta_channel_report *report,
		uint8_t num_element, uint8_t *element)
{
	struct cmdu_buff *resp = NULL;
	int ret = 0;
	uint16_t mid = 0;

	trace("%s:--->\n", __func__);

	if (!agent_mac || !sta_addr || !bssid)
		return NULL;

	resp = cmdu_alloc_simple(CMDU_BEACON_METRICS_QUERY, &mid);
	if (!resp) {
		dbg("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	/* Beacon metrics query TLV */
	ret = cntlr_gen_tlv_beacon_metrics_query(c, resp,
			sta_addr, opclass, channel, bssid,
			reporting_detail, ssid, num_report,
			report, num_element, element);

	if (ret)
		goto fail;

	/* destination agent */
	memcpy(resp->origin, agent_mac, 6);

	cmdu_put_eom(resp);

	return resp;
fail:
	cmdu_free(resp);
	return NULL;
}

struct cmdu_buff *cntlr_gen_backhaul_steer_request(struct controller *c,
		uint8_t *origin, uint8_t *bkhaul, uint8_t *target_bssid,
		uint8_t op_class, uint8_t channel)
{
	int ret;
	struct cmdu_buff *resp;

	resp = cmdu_alloc_frame(1500);
	if (!resp) {
		trace("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	cmdu_set_type(resp, CMDU_BACKHAUL_STEER_REQUEST);

	ret = cntlr_gen_backhaul_steer_req(c, resp, bkhaul, target_bssid, op_class,
						channel);
	if (ret)
		return NULL;

	memcpy(resp->origin, origin, 6);
	cmdu_put_eom(resp);
	return resp;
}

struct cmdu_buff *cntlr_gen_ap_metrics_query(struct controller *c,
		uint8_t *origin, char *intf_name, int num_bss,
		uint8_t *bsslist, int num_radio, uint8_t *radiolist)
{
	return NULL;
//	int i, tlv_index = 0;
//	struct cmdu_cstruct *cmdu;
//	struct tlv_ap_metric_query *p1;
//// #ifdef PROFILE2
//	struct tlv_ap_radio_identifier *p2;
//// #endif
//
//	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, origin, intf_name, CMDU_AP_METRICS_QUERY);
//
//	/* AP Metric Query TLV */
//	cmdu->num_tlvs += 1;
//// #ifdef PROFILE2
//	/* AP Radio Identifier TLV */
//	cmdu->num_tlvs += num_radio;
//// #endif
//
//	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
//			sizeof(uint8_t *));
//	if (!cmdu->tlvs) {
//		cmdu->num_tlvs = 0;
//		goto fail_cmdu;
//	}
//
//	/* AP Metric Query TLV */
//	p1 = cntlr_gen_ap_metric_query(c, num_bss, bsslist);
//	if (!p1)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
//
//// #ifdef PROFILE2
//	/* AP Radio Identifier TLV */
//	for (i = 0; i < num_radio; i++) {
//		uint8_t radio_mac[6] = {0};
//
//		memcpy(radio_mac, &radiolist[i * 6], 6);
//		p2 = cntlr_gen_ap_radio_identifier(c, cmdu, radio_mac);
//		if (!p2)
//			goto fail_cmdu;
//
//		cmdu->tlvs[tlv_index++] = (uint8_t *)p2;
//	}
//// #endif
//
//	return cmdu;
//
//fail_cmdu:
//	map_free_cmdu(cmdu);
//
//	return NULL;
}

struct cmdu_buff *cntlr_gen_policy_config_req(struct controller *c,
		char *intf_name, struct agent_policy *found,
		int num_radio, uint8_t *radiolist,
		int num_bss, uint8_t *bsslist)
{
	return NULL;
//	struct cmdu_cstruct *cmdu;
//	int tlv_index = 0;
//	int i;
//	/* TLVs */
//	struct tlv_steering_policy *p1;
//	struct tlv_metric_report_policy *p2;
//	/* Map-2 tlvs */
//// #ifdef PROFILE2
//	struct tlv_default_8021q_settings *p3;
//	struct tlv_traffic_sep_policy *p4;
//	struct tlv_ch_scan_rep_policy *p5;
//	struct tlv_unsuccess_assoc_policy *p6;
//	struct tlv_backhaul_bss_config *p7;
//// #endif
//
//	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, found->agent_id, intf_name, CMDU_POLICY_CONFIG_REQ);
//
//	cmdu->num_tlvs = 2;
//// #ifdef PROFILE2
//	cmdu->num_tlvs += 4 + num_bss;
//// #endif
//
//	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
//	if (!cmdu->tlvs) {
//		cmdu->num_tlvs = 0;
//		goto fail_cmdu;
//	}
//
//	/* Steering Policy TLV */
//	p1 = cntlr_gen_steering_policy(c, found, cmdu, num_radio, radiolist);
//	if (!p1)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
//
//	/* Metric Reporting Policy TLV */
//	p2 = cntlr_gen_metric_report_policy(c, found, cmdu, num_radio, radiolist);
//	if (!p2)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;
//
//// #ifdef PROFILE2
//	/* Default 802.1Q setting TLV */
//	p3 = cntlr_gen_8021q_settings(c, found);
//	if (!p3)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p3;
//
//	/* Traffic Seperation Policy TLV */
//	p4 = cntlr_gen_traffic_sep_policy(c, cmdu);
//	if (!p4)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p4;
//
//	/* Channel Scan Reporting Policy TLV */
//	p5 = cntlr_gen_ch_scan_rep_policy(c, found, cmdu);
//	if (!p5)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p5;
//
//	/* Unsuccessful Association Policy TLV */
//	p6 = cntlr_gen_unsuccess_assoc_policy(c, found, cmdu);
//	if (!p6)
//		goto fail_cmdu;
//
//	cmdu->tlvs[tlv_index++] = (uint8_t *)p6;
//
//	/* Backhaul BSS Configuration TLV */
//	for (i = 0; i < num_bss; i++) {
//		uint8_t bssid[6] = {0};
//
//		memcpy(bssid, &bsslist[i*6], 6);
//		p7 = cntlr_gen_backhaul_bss_config(c, found, cmdu, bssid);
//		if (!p7)
//			goto fail_cmdu;
//
//		cmdu->tlvs[tlv_index++] = (uint8_t *)p7;
//	}
//// #endif
//
//	return cmdu;
//fail_cmdu:
//	map_free_cmdu(cmdu);
//	return NULL;
}

struct cmdu_buff *cntlr_gen_sta_metric_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta)
{
	return NULL;
//	struct cmdu_cstruct *cmdu;
//	struct tlv_sta_mac *p1;
//
//	cmdu = calloc(1, sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, origin, intf_name,
//			CMDU_ASSOC_STA_LINK_METRICS_QUERY);
//
//	cmdu->num_tlvs = 1;
//	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
//	if (!cmdu->tlvs) {
//		cmdu->num_tlvs = 0;
//		goto fail_cmdu;
//	}
//
//	p1 = cntlr_gen_sta_mac(c, sta);
//	if (!p1)
//		goto fail_cmdu;
//
//	cmdu->tlvs[0] = (uint8_t *)p1;
//
//	return cmdu;
//
//fail_cmdu:
//	map_free_cmdu(cmdu);
//	return NULL;
}

struct cmdu_buff *cntlr_gen_bk_caps_query(struct controller *c,
		uint8_t *origin, char *intf_name)
{
	return NULL;
//	struct cmdu_cstruct *cmdu;
//
//	cmdu = calloc(1, sizeof(struct cmdu_cstruct));
//	if (!cmdu) {
//		trace("failed to malloc cmdu\n");
//		return NULL;
//	}
//
//	cmdu_defaults(c, cmdu, origin, intf_name,
//			CMDU_BACKHAUL_STA_CAPABILITY_QUERY);
//
//	cmdu->num_tlvs = 0;
//
//	return cmdu;
//
//fail_cmdu:
//	map_free_cmdu(cmdu);
//	return NULL;
}

struct cmdu_buff *cntlr_gen_ap_autoconfig_search(struct controller *c,
		uint8_t profile, uint8_t band)
{
	struct cmdu_buff *frm = NULL;
	struct tlv *t;
	int ret = 0;
	uint16_t mid = 0;
	uint8_t origin[6] = {0x01, 0x80, 0xc2, 0x00, 0x00, 0x13};

	frm = cmdu_alloc_simple(CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH, &mid);
	if (!frm) {
		dbg("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	CMDU_SET_RELAY_MCAST(frm->cdata);

	ret = cntlr_gen_al_mac(c, frm, c->almac);
	if (ret)
		goto out;

	ret = cntlr_gen_searched_role(c, frm, IEEE80211_ROLE_REGISTRAR);
	if (ret)
		goto out;

	ret = cntlr_gen_autoconf_freq_band(c, frm, band);
	if (ret)
		goto out;

	ret = cntlr_gen_supp_service(c, frm, SUPPORTED_SERVICE_MULTIAP_CONTROLLER);
	if (ret)
		goto out;

	ret = cnltr_gen_searched_service(c, frm,
			SEARCHED_SERVICE_MULTIAP_CONTROLLER);
	if (ret)
		goto out;

	ret = cntlr_gen_map_profile(c, frm, MULTIAP_PROFILE_2);
	if (ret)
		goto out;

	memcpy(frm->origin, origin, 6);
	cmdu_put_eom(frm);
	return frm;
out:
	cmdu_free(frm);
	return NULL;
}

struct cmdu_buff *cntlr_gen_ap_autoconfig_response(struct controller *c,
		uint8_t *dest, uint8_t band, uint16_t mid)
{
	struct cmdu_buff *resp;
	struct tlv *t;
	int ret;

	resp = cmdu_alloc_simple(CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE, &mid);
	if (!resp) {
		trace("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	ret = cntlr_gen_supp_role(c, resp, IEEE80211_ROLE_REGISTRAR);
	if (ret)
		goto out;

	ret = cntlr_gen_supported_freq_band(c, resp, band);
	if (ret)
		goto out;

	ret = cntlr_gen_supp_service(c, resp, SUPPORTED_SERVICE_MULTIAP_CONTROLLER);
	if (ret)
		goto out;

	ret = cntlr_gen_map_profile(c, resp, MULTIAP_PROFILE_2);
	if (ret)
		goto out;

	cmdu_put_eom(resp);
	memcpy(resp->origin, dest, 6);
	return resp;
out:
	cmdu_free(resp);
	return NULL;
}

struct cmdu_buff *cntlr_gen_ap_autoconfig_wsc(struct controller *c,
		struct agent_policy *a, struct cmdu_buff *rx_cmdu,
		struct tlv *basic_cap, struct tlv *wsc,
		uint16_t mid)
{
	struct iface_credential *cred;
	struct cmdu_buff *resp;
	struct tlv *t;
	uint16_t msglen;
	uint8_t *msg;
	uint8_t e_macaddr[6] = {0};
	uint8_t e_band = 0;
	uint16_t attrlen = 0;
	int ret, i = 0;

	resp = cmdu_alloc_frame(6400);
	if (!resp) {
		trace("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	cmdu_set_type(resp, CMDU_TYPE_AP_AUTOCONFIGURATION_WSC);
	cmdu_set_mid(resp, mid);

	msglen = tlv_length(wsc);
	msg = wsc->data;

	ret = wsc_msg_get_attr(msg, msglen, ATTR_RF_BANDS, &e_band, &attrlen);
	if (ret) {
		trace("Error getting band from wsc msg\n");
		return ret;
	}

	ret = wsc_msg_get_attr(msg, msglen, ATTR_MAC_ADDR, e_macaddr, &attrlen);
	if (ret) {
		trace("Error getting band from wsc msg\n");
		return ret;
	}

	ret = cntlr_gen_8021q_settings(c, resp, a);
	if (ret)
		goto out;

	ret = cntlr_gen_traffic_sep_policy(c, resp, e_band);
	if (ret)
		goto out;

	ret = cntlr_gen_ap_radio_identifier(c, resp, e_macaddr); /* TODO: send e_macaddr? */
	if (ret)
		goto out;

	/* Generate all fBSS wsc tlvs for this BSS */
	list_for_each_entry(cred, &c->cfg.fhlist, list) {
		if (cred->band != e_band)
			continue;

		/* Will return non-zero if band did not match OR on failure */
		ret = cntlr_gen_wsc(c, resp, cred, msg, msglen, e_band);
		if (ret)
			continue;
	}

	/* Generate all bBSS wsc tlvs for this BSS */
	list_for_each_entry(cred, &c->cfg.bklist, list) {
		if (cred->band != e_band)
			continue;

		/* Will return null if band did not match OR on failure */
		ret = cntlr_gen_wsc(c, resp, cred, msg, msglen, e_band);
		if (ret)
			continue;
	}

	memcpy(resp->origin, rx_cmdu->origin, 6);
	cmdu_put_eom(resp);
	return resp;
out:
	cmdu_free(resp);
	return NULL;
}

struct cmdu_buff *cntlr_gen_topology_query(struct controller *c,
		uint8_t *origin)
{
	int ret;
	struct cmdu_buff *resp;
	uint16_t mid = 0;

	resp = cmdu_alloc_simple(CMDU_TYPE_TOPOLOGY_QUERY, &mid);
	if (!resp) {
		dbg("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	memcpy(resp->origin, origin, 6);
	cmdu_put_eom(resp);
	return resp;
}

struct cmdu_buff *cntlr_gen_cmdu_1905_ack(struct controller *c,
		struct cmdu_buff *rx_cmdu,
		struct sta_error_response *sta_resp, uint32_t sta_count)
{
	struct cmdu_buff *resp = NULL;
	uint16_t mid;
	int j;

	trace("%s:--->\n", __func__);

	resp = cmdu_alloc_simple(CMDU_1905_ACK, &mid);
	if (!resp) {
		dbg("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	memcpy(resp->origin, rx_cmdu->origin, 6);

	/* Error Code TLV 17.2.36 */
	for (j = 0; j < sta_count; j++) {
		if (cntlr_gen_tlv_error_code(c, resp,
				sta_resp[j].sta_mac, sta_resp[j].response))
			continue;

	}

	cmdu_put_eom(resp);
	return resp;
}

