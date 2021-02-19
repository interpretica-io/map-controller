/*
 * agent_tlv_generator.c - tlv building function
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

#include <map1905/map2.h>
#include <map1905/maputils.h>
#include <wsc.h>

#include <uci.h>

#include <easy/easy.h>
#include <wifi.h>

#include "map_module.h"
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

static void cmdu_defaults(struct cmdu_cstruct *cmdu, uint8_t *origin,
		char *intf_name, uint16_t type)
{
	memcpy(cmdu->origin, origin, 6);
	if (intf_name)
		strncpy(cmdu->intf_name, intf_name,
				sizeof(cmdu->intf_name) - 1);
	else
		strncpy(cmdu->intf_name, "br-lan", sizeof(cmdu->intf_name) - 1);

	cmdu->message_type = type;
}

struct cmdu_cstruct *cntlr_gen_ap_autoconfig_renew(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *almac)
{
	struct cmdu_cstruct *cmdu;
	struct tlv_al_mac *p;
	struct tlv_supported_freq_band *p1;
	struct tlv_supported_role *p2;
	int tlv_index = 0;

	cmdu = (struct cmdu_cstruct *)calloc(1,	sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name,
			CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW);

	p = cntlr_gen_al_mac(c, almac);
	if (!p)
		goto fail_cmdu;
	cmdu->num_tlvs++;

	/* Hard-code dummy 5GHz, ignored by agent according to spec */
	p1 = cntlr_gen_supported_freq_band(c, 0x01);
	if (!p1)
		goto fail_p;
	cmdu->num_tlvs++;

	/* Hard-code dummy registrar role, only valid value */
	p2 = cntlr_gen_supported_role(c, 0x00);
	if (!p2)
		goto fail_p1;
	cmdu->num_tlvs++;

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs)
		goto fail_p2;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

	return cmdu;
fail_p2:
	map_free_tlv_cstruct((uint8_t *) p2);
fail_p1:
	map_free_tlv_cstruct((uint8_t *) p1);
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_ap_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name)
{
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,	sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_AP_CAPABILITY_QUERY);

	return cmdu;
}

struct cmdu_cstruct *cntlr_gen_client_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta, uint8_t *bssid)
{
	struct tlv_client_info *p;
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,
			sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_CLIENT_CAPABILITY_QUERY);

	p = cntlr_gen_client_info(c, sta, bssid);
	if (!p)
		goto fail_cmdu;

	cmdu->num_tlvs = 1;
	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));

	if (!cmdu->tlvs)
		goto fail_p;

	cmdu->tlvs[0] = (uint8_t *)p;

	return cmdu;
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_backhaul_steer_request(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *bssid,
		uint8_t *bkhaul, uint8_t op_class, uint8_t channel)
{
	struct tlv_backhaul_steer_req *p;
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,
			sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_BACKHAUL_STEER_REQUEST);

	p = cntlr_gen_backhaul_steer_req(c, bkhaul, bssid, op_class, channel);
	if (!p)
		goto fail_cmdu;

	cmdu->num_tlvs = 1;
	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));

	if (!cmdu->tlvs)
		goto fail_p;

	cmdu->tlvs[0] = (uint8_t *)p;

	return cmdu;
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_ap_metrics_query(struct controller *c,
		uint8_t *origin, char *intf_name, int num_bss,
		uint8_t *bsslist, int num_radio, uint8_t *radiolist)
{
	int i, tlv_index = 0;
	struct cmdu_cstruct *cmdu;
	struct tlv_ap_metric_query *p1;
// #ifdef PROFILE2
	struct tlv_ap_radio_identifier *p2;
// #endif

	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_AP_METRICS_QUERY);

	/* AP Metric Query TLV */
	cmdu->num_tlvs += 1;
// #ifdef PROFILE2
	/* AP Radio Identifier TLV */
	cmdu->num_tlvs += num_radio;
// #endif

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));
	if (!cmdu->tlvs) {
		cmdu->num_tlvs = 0;
		goto fail_cmdu;
	}

	/* AP Metric Query TLV */
	p1 = cntlr_gen_ap_metric_query(c, num_bss, bsslist);
	if (!p1)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;

// #ifdef PROFILE2
	/* AP Radio Identifier TLV */
	for (i = 0; i < num_radio; i++) {
		uint8_t radio_mac[6] = {0};

		memcpy(radio_mac, &radiolist[i * 6], 6);
		p2 = cntlr_gen_ap_radio_identifier(c, cmdu, radio_mac);
		if (!p2)
			goto fail_cmdu;

		cmdu->tlvs[tlv_index++] = (uint8_t *)p2;
	}
// #endif

	return cmdu;

fail_cmdu:
	map_free_cmdu(cmdu);

	return NULL;

}

struct cmdu_cstruct *cntlr_gen_policy_config_req(struct controller *c,
		char *intf_name, struct agent_policy *found,
		int num_radio, uint8_t *radiolist,
		int num_bss, uint8_t *bsslist)
{
	struct cmdu_cstruct *cmdu;
	int tlv_index = 0;
	int i;
	/* TLVs */
	struct tlv_steering_policy *p1;
	struct tlv_metric_report_policy *p2;
	/* Map-2 tlvs */
// #ifdef PROFILE2
	struct tlv_default_8021q_settings *p3;
	struct tlv_traffic_sep_policy *p4;
	struct tlv_ch_scan_rep_policy *p5;
	struct tlv_unsuccess_assoc_policy *p6;
	struct tlv_backhaul_bss_config *p7;
// #endif

	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, found->agent_id, intf_name, CMDU_POLICY_CONFIG_REQ);

	cmdu->num_tlvs = 2;
// #ifdef PROFILE2
	cmdu->num_tlvs += 4 + num_bss;
// #endif

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs) {
		cmdu->num_tlvs = 0;
		goto fail_cmdu;
	}

	/* Steering Policy TLV */
	p1 = cntlr_gen_steering_policy(c, found, cmdu, num_radio, radiolist);
	if (!p1)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;

	/* Metric Reporting Policy TLV */
	p2 = cntlr_gen_metric_report_policy(c, found, cmdu, num_radio, radiolist);
	if (!p2)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

// #ifdef PROFILE2
	/* Default 802.1Q setting TLV */
	p3 = cntlr_gen_8021q_settings(c, found);
	if (!p3)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p3;

	/* Traffic Seperation Policy TLV */
	p4 = cntlr_gen_traffic_sep_policy(c, cmdu);
	if (!p4)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p4;

	/* Channel Scan Reporting Policy TLV */
	p5 = cntlr_gen_ch_scan_rep_policy(c, found, cmdu);
	if (!p5)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p5;

	/* Unsuccessful Association Policy TLV */
	p6 = cntlr_gen_unsuccess_assoc_policy(c, found, cmdu);
	if (!p6)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p6;

	/* Backhaul BSS Configuration TLV */
	for (i = 0; i < num_bss; i++) {
		uint8_t bssid[6] = {0};

		memcpy(bssid, &bsslist[i*6], 6);
		p7 = cntlr_gen_backhaul_bss_config(c, found, cmdu, bssid);
		if (!p7)
			goto fail_cmdu;

		cmdu->tlvs[tlv_index++] = (uint8_t *)p7;
	}
// #endif

	return cmdu;

fail_cmdu:
	map_free_cmdu(cmdu);

	return NULL;
}

struct cmdu_cstruct *cntlr_gen_sta_metric_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta)
{
	struct cmdu_cstruct *cmdu;
	struct tlv_sta_mac *p1;

	cmdu = calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name,
			CMDU_ASSOC_STA_LINK_METRICS_QUERY);

	cmdu->num_tlvs = 1;
	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs) {
		cmdu->num_tlvs = 0;
		goto fail_cmdu;
	}

	p1 = cntlr_gen_sta_mac(c, sta);
	if (!p1)
		goto fail_cmdu;

	cmdu->tlvs[0] = (uint8_t *)p1;

	return cmdu;

fail_cmdu:
	map_free_cmdu(cmdu);

	return NULL;
}
