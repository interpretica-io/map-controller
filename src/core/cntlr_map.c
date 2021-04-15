/*
 * cntlr_map.c - implements MAP2 CMDUs handling
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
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
#include <uci.h>

#include <easy/easy.h>
#include <wifi.h> // TODO: remove wifi.h

#include <map1905/map2.h>
#include <map1905/maputils.h>
#include <ieee1905/1905_tlvs.h>

#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "liblist.h"
#include "config.h"
#include "comm.h"
#include "msgqueue.h"
#include "worker.h"
#include "cntlr.h"
#include "cntlr_ubus.h"

#include "cntlr_map_debug.h"
#include "cntlr_tlv_generator.h"

#define for_each_tlv(e, _buf, _len)					  \
for ((e) = (struct tlv *)(_buf);					  \
	(e)->len && (_buf) + (_len) - (uint8_t *)(e) - 3 - (e)->len >= 0; \
		(e) = (struct tlv *)(_buf + 3 + (e)->len))

struct tlv {
	uint8_t type;
	uint16_t len;
	uint8_t value[];
} __attribute__ ((packed));

int verbose;
typedef int (*map_cmdu_handler_t)(void *cntlr, struct cmdu_cstruct *cmdu);

struct map_cmdu_calltable_t {
	map_cmdu_handler_t handle;
	map_cmdu_handler_t debug;
};

int handle_topology_notification(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_topology_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_ap_autoconfig_search(void *cntlr, struct cmdu_cstruct *rec_cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	uint16_t tlv_index = 0;
	struct cmdu_cstruct *cmdu;
	struct tlv_map_profile *p;
	struct tlv_supp_service *p1;
	struct tlv_supported_freq_band *p2;
	struct tlv_al_mac *almac_tlv;
	struct tlv_autoconf_freq_band *freq_tlv;
	char mac_str[18] = {0};
	int ret;

	almac_tlv = extract_tlv_by_type(rec_cmdu, TLV_TYPE_AL_MAC_ADDRESS_TYPE);
	if (!almac_tlv)
		return -1;

	freq_tlv = extract_tlv_by_type(rec_cmdu, TLV_TYPE_AUTOCONFIG_FREQ_BAND);
	if (!freq_tlv)
		return -1;

	if (freq_tlv->freq_band == 0x00) {
		if (!c->cfg.has_registrar_2g)
			return -1;
	} else if (freq_tlv->freq_band == 0x01) {
		if (!c->cfg.has_registrar_5g)
			return -1;
	} else
		return -1;

	if (!hwaddr_ntoa(almac_tlv->al_mac_address, mac_str))
		return -1;

	ret = cntlr_config_add_agent(&c->cfg, mac_str);
	if (!ret)
		cntlr_config_reload(&c->cfg);

	cmdu = (struct cmdu_cstruct *)calloc(1,
			sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "Out of memory!\n");
		return -1;
	}

	cmdu->message_type = CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE;
	memcpy(cmdu->origin, rec_cmdu->origin, 6);
	cmdu->message_id = rec_cmdu->message_id;
	strncpy(cmdu->intf_name, rec_cmdu->intf_name,
			sizeof(cmdu->intf_name) - 1);

	p = cntlr_gen_map_profile(c, cmdu);
	if (!p)
		goto fail_cmdu;
	cmdu->num_tlvs++;

	p1 = cntlr_gen_supp_service(c, cmdu);
	if (!p1)
		goto fail_p;
	cmdu->num_tlvs++;

	p2 = cntlr_gen_supported_freq_band(c, freq_tlv->freq_band);
	if (!p2)
		goto fail_p1;
	cmdu->num_tlvs++;

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,	sizeof(uint8_t *));
	if (!cmdu->tlvs)
		goto fail_p2;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

	ret = send_cmdu(c, cmdu);
	map_free_cmdu(cmdu);

	return ret;
fail_p2:
	map_free_tlv_cstruct((uint8_t *) p2);
fail_p1:
	map_free_tlv_cstruct((uint8_t *) p1);
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	free(cmdu);
	return -1;
}

/* disable and quit on controller response */
int handle_ap_autoconfig_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	struct tlv_supp_service *tlv;
	int i;
	bool has_cntlr = false;

	tlv = extract_tlv_by_type(cmdu, MAP_TLV_SUPPORTED_SERVICE);
	if (!tlv)
		return 0;

	/* find if supported services containts controller */
	for (i = 0; i < tlv->supported_services_list; i++) {
		if (tlv->supported_services[i].service == SUPPORTED_SERVICE_MULTIAP_CONTROLLER) {
			has_cntlr = true;
			break;
		}
	}
	/* if does not support controller - return */
	if (!has_cntlr)
		return 0;

	/* discard self response */
	if (!memcmp(cmdu->origin, c->almac, 6))
		return 0;

	trace("Received AP-Autoconfig Response which was not from self\n");


	if (c->state == CNTLR_INIT) {
		trace("Disable and exit\n");
		set_value_by_string("mapcontroller", "controller", "enabled", "0",
				UCI_TYPE_STRING);
		exit(0);
	} else {
		char data[128] = {0};

		snprintf(data, sizeof(data), "{\"type\":\"error\", \"reason\":\"multiple controllers\", \"almac\":\""MACFMT"\"}", MAC2STR(cmdu->origin));
		cntlr_notify_event(c, "map.controller", data);
	}

	return 0;
}

int handle_ap_autoconfig_wsc(void *cntlr, struct cmdu_cstruct *rec_cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	struct agent_policy *a, *found = NULL;
	struct tlv_default_8021q_settings *p;
	struct tlv_traffic_sep_policy *p1;
	struct tlv_ap_radio_identifier *p2;
	struct tlv_ap_radio_basic_cap *rec_basic_cap;
	struct tlv_wsc *p3;
	struct cmdu_cstruct *cmdu;
	struct iface_credential *cred;
	int tlv_index = 0, ret, i;
	uint8_t **tlvs;

	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return -1;
	}

	memcpy(cmdu->origin, rec_cmdu->origin, 6);
	cmdu->message_type = CMDU_TYPE_AP_AUTOCONFIGURATION_WSC;
	cmdu->message_id = rec_cmdu->message_id;
	strncpy(cmdu->intf_name, rec_cmdu->intf_name,
			sizeof(cmdu->intf_name) - 1);

	list_for_each_entry(a, &c->cfg.policylist, list) {
		if (!memcmp(rec_cmdu->origin, a->agent_id, 6)) {
			found = a;
			break;
		}
	}

	if (!found)
		return -1;

	p = cntlr_gen_8021q_settings(c, a);
	if (!p)
		goto fail_cmdu;
	cmdu->num_tlvs++;

	p1 = cntlr_gen_traffic_sep_policy(c, cmdu);
	if (!p1)
		goto fail_p;
	cmdu->num_tlvs++;

	rec_basic_cap = extract_tlv_by_type(rec_cmdu,
			MAP_TLV_AP_RADIO_BASIC_CAPABILITIES);
	if (!rec_basic_cap)
		goto fail_p1;

	p2 = cntlr_gen_ap_radio_identifier(c, cmdu, rec_basic_cap->radio_id);
	if (!p2)
		goto fail_p1;
	cmdu->num_tlvs++;

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs)
		goto fail_p2;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

	/* Generate all fBSS wsc tlvs for this BSS */
	list_for_each_entry(cred, &c->cfg.fhlist, list) {
		/* Will return null if band did not match OR on failure */
		p3 = cntlr_gen_wsc(c, cmdu, rec_cmdu, cred);
		if (!p3)
			continue;
		cmdu->num_tlvs++;

		tlvs = (uint8_t **)realloc(cmdu->tlvs, cmdu->num_tlvs * sizeof(uint8_t *));
		if (!tlvs) {
			cmdu->num_tlvs--;
			map_free_tlv_cstruct((uint8_t *) p3);
			continue;
		}

		cmdu->tlvs = tlvs;
		cmdu->tlvs[tlv_index++] = (uint8_t *)p3;
	}

	/* Generate all bBSS wsc tlvs for this BSS */
	list_for_each_entry(cred, &c->cfg.bklist, list) {
		/* Will return null if band did not match OR on failure */
		p3 = cntlr_gen_wsc(c, cmdu, rec_cmdu, cred);
		if (!p3)
			continue;
		cmdu->num_tlvs++;

		tlvs = (uint8_t **)realloc(cmdu->tlvs, cmdu->num_tlvs * sizeof(uint8_t *));
		if (!tlvs) {
			cmdu->num_tlvs--;
			map_free_tlv_cstruct((uint8_t *) p3);
			continue;
		}

		cmdu->tlvs = tlvs;
		cmdu->tlvs[tlv_index++] = (uint8_t *)p3;
	}

	if (cmdu->num_tlvs < 4)
		goto fail_tlvs;

	ret = send_cmdu(c, cmdu);
	map_free_cmdu(cmdu);
	return ret;
fail_tlvs:
	free(cmdu->tlvs);
fail_p2:
	map_free_tlv_cstruct((uint8_t *) p2);
fail_p1:
	map_free_tlv_cstruct((uint8_t *) p1);
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	free(cmdu);
	return -1;
}


int handle_1905_ack(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_ap_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	trace("parsing AP capabilities of |%s:" MACFMT "|\n",
			cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}


int handle_channel_pref_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_channel_sel_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_oper_channel_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	trace("parsing AP capabilities of |%s:" MACFMT "|\n",
			cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}

int handle_ap_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_link_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_unassoc_sta_link_metrics_response(void *cntlr,
		struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_beacon_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_steer_btm_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_steer_complete(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_backhaul_sta_steer_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_channel_scan_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	trace("parsing channel scan report of |%s:" MACFMT "|\n",
			cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}

int handle_sta_disassoc_stats(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_assoc_status_notification(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_tunneled_message(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_backhaul_sta_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}


int handle_failed_connection_msg(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}


#define CMDU_TYPE_1905_START	0x0001
#define CMDU_TYPE_1905_END	0x0009


#define CMDU_TYPE_MAP_START	0x8000
#define CMDU_TYPE_MAP_END	0x8033

/* mind the holes in the following two tables */
static const struct map_cmdu_calltable_t i1905ftable[] = {
	[0x01] = {
		.handle = handle_topology_notification,
		.debug = debug_topology_notification
	},
	[0x03] = {
		.handle = handle_topology_response,
		.debug = debug_topology_response
	},
	[0x07] = {
		.handle = handle_ap_autoconfig_search,
		.debug = debug_ap_autoconfig_search
	},
	[0x08] = {
		.handle = handle_ap_autoconfig_response,
		.debug = debug_ap_autoconfig_response
	},
	[0x09] = {
		.handle = handle_ap_autoconfig_wsc,
		.debug = debug_ap_autoconfig_wsc
	},
};

static const struct map_cmdu_calltable_t cntlr_mapftable[] = {
	[0x00] = {
		.handle = handle_1905_ack,
		.debug = debug_1905_ack
	},
	[0x02] = {
		.handle = handle_ap_caps_report,
		.debug = debug_ap_caps_report
	},
	[0x05] = {
		.handle = handle_channel_pref_report,
		.debug = debug_channel_pref_report
	},
	[0x07] = {
		.handle = handle_channel_sel_response,
		.debug = debug_channel_sel_response
	},
	[0x08] = {
		.handle = handle_oper_channel_report,
		.debug = debug_oper_channel_report
	},
	[0x0a] = {
		.handle = handle_sta_caps_report,
		.debug = debug_sta_caps_report
	},
	[0x0c] = {
		.handle = handle_ap_metrics_response,
		.debug = debug_ap_metrics_response
	},
	[0x0e] = {
		.handle = handle_sta_link_metrics_response,
		.debug = debug_sta_link_metrics_response
	},
	[0x10] = {
		.handle = handle_unassoc_sta_link_metrics_response,
		.debug = debug_unassoc_sta_link_metrics_response
	},
	[0x12] = {
		.handle = handle_beacon_metrics_response,
		.debug = debug_beacon_metrics_response
	},
	[0x15] = {
		.handle = handle_sta_steer_btm_report,
		.debug = debug_sta_steer_btm_report
	},
	[0x17] = {
		.handle = handle_sta_steer_complete,
		.debug = debug_sta_steer_complete
	},
	[0x1a] = {
		.handle = handle_backhaul_sta_steer_response,
		.debug = debug_backhaul_sta_steer_response
	},
	[0x1c] = {
		.handle = handle_channel_scan_report,
		.debug = debug_channel_scan_report
	},
	[0x22] = {
		.handle = handle_sta_disassoc_stats,
		.debug = debug_sta_disassoc_stats
	},
	[0x25] = {
		.handle = handle_assoc_status_notification,
		.debug = debug_assoc_status_notification
	},
	[0x26] = {
		.handle = handle_tunneled_message,
		.debug = debug_tunneled_message
	},
	[0x28] = {
		.handle = handle_backhaul_sta_caps_report,
		.debug = debug_backhaul_sta_caps_report
	},
	[0x33] = {
		.handle = handle_failed_connection_msg,
		.debug = debug_failed_connection_msg
	},
};


bool is_cmdu_for_us(void *module, uint16_t type)
{
	struct controller *c = (struct controller *)module;

	/* TODO: handle cmdu types relevant for operating profile. */

	/* discard responses that are not to ACS during initilization */
	if (c->state == CNTLR_INIT &&
			type != CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE) {
		trace("Controller is initializing, waitfor ACS response or "\
				"start timer (%ds) to finish\n",
				uloop_timeout_remaining(&c->start_timer));
		return false;
	}

	if (type >= CMDU_TYPE_1905_START && type <= CMDU_TYPE_1905_END) {
		if (i1905ftable[type].handle)
			return true;
	} else if (type >= CMDU_TYPE_MAP_START && type <= CMDU_TYPE_MAP_END) {
		if (cntlr_mapftable[type - CMDU_TYPE_MAP_START].handle)
			return true;
	}

	return false;
}

int cntlr_handle_map_event(void *module, uint16_t cmdutype, uint16_t mid,
		char *rxif, uint8_t *src, uint8_t *tlvs, int len)
{
	struct controller *c = (struct controller *)module;
	const struct map_cmdu_calltable_t *f;
	struct cmdu_cstruct *cmdu;
	int ret = 0;
	int idx;

	trace("%s: ---> cmdu = %d\n", __func__, cmdutype);

	if (cmdutype >= CMDU_TYPE_MAP_START) {
		idx = cmdutype - CMDU_TYPE_MAP_START;
		f = cntlr_mapftable;
	} else {
		idx = cmdutype;
		f = i1905ftable;
	}

	cmdu = map_build_cmdu(cmdutype, mid, rxif, src, tlvs);
	if (!cmdu) {
		dbg("%s: map_build_cmdu() failed!\n", __func__);
		return -1;
	}

	fprintf(stderr, " %s -", __func__); test_cmdu(cmdu);

	if (f[idx].handle)
		ret = f[idx].handle(c, cmdu);

	if (verbose >= 4 && f[idx].debug)
		f[idx].debug(c, cmdu);

	map_free_cmdu(cmdu);

	//TODO: check ret

	return ret;
}
