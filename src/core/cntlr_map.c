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


#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "liblist.h"
#include "config.h"
#include "comm.h"
#include "msgqueue.h"
#include "worker.h"
#include "cntlr.h"


#define for_each_tlv(e, _buf, _len)					  \
for ((e) = (struct tlv *)(_buf);					  \
	(e)->len && (_buf) + (_len) - (uint8_t *)(e) - 3 - (e)->len >= 0; \
		(e) = (struct tlv *)(_buf + 3 + (e)->len))

struct tlv {
	uint8_t type;
	uint16_t len;
	uint8_t value[];
} __attribute__ ((packed));


typedef int (*map_cmdu_handler_t)(void *cntlr, uint16_t mid, uint8_t *tlvs,
								int len);


int handle_topology_notification(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_topology_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_ap_autoconfig_search(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_ap_autoconfig_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_ap_autoconfig_wsc(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}


int handle_1905_ack(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{

	return 0;
}

int handle_ap_caps_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{

	return 0;
}


int handle_channel_pref_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{

	return 0;
}

int handle_channel_sel_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{

	return 0;
}

int handle_oper_channel_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{

	return 0;
}

int handle_sta_caps_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_ap_metrics_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_sta_link_metrics_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_unassoc_sta_link_metrics_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_beacon_metrics_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_sta_steer_btm_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_sta_steer_complete(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_backhaul_sta_steer_response(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_channel_scan_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_sta_disassoc_stats(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_assoc_status_notification(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_tunneled_message(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}

int handle_backhaul_sta_caps_report(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}


int handle_failed_connection_msg(void *cntlr, uint16_t mid, uint8_t *tlvs, int len)
{
	return 0;
}


#define CMDU_TYPE_1905_START	0x0001
#define CMDU_TYPE_1905_END	0x0009


#define CMDU_TYPE_MAP_START	0x8000
#define CMDU_TYPE_MAP_END	0x8033

/* mind the holes in the following two tables */
static const map_cmdu_handler_t i1905ftable[] = {
	[0x01] = handle_topology_notification,
	[0x03] = handle_topology_response,
	[0x07] = handle_ap_autoconfig_search,
	[0x08] = handle_ap_autoconfig_response,
	[0x09] = handle_ap_autoconfig_wsc,
};

static const map_cmdu_handler_t cntlr_mapftable[] = {
	[0x00] = handle_1905_ack,
	[0x02] = handle_ap_caps_report,
	[0x05] = handle_channel_pref_report,
	[0x07] = handle_channel_sel_response,
	[0x08] = handle_oper_channel_report,
	[0x0a] = handle_sta_caps_report,
	[0x0c] = handle_ap_metrics_response,
	[0x0e] = handle_sta_link_metrics_response,
	[0x10] = handle_unassoc_sta_link_metrics_response,
	[0x12] = handle_beacon_metrics_response,
	[0x15] = handle_sta_steer_btm_report,
	[0x17] = handle_sta_steer_complete,
	[0x1a] = handle_backhaul_sta_steer_response,
	[0x1c] = handle_channel_scan_report,
	[0x22] = handle_sta_disassoc_stats,
	[0x25] = handle_assoc_status_notification,
	[0x26] = handle_tunneled_message,
	[0x28] = handle_backhaul_sta_caps_report,
	[0x33] = handle_failed_connection_msg,
};


bool is_cmdu_for_us(void *module, uint16_t type)
{
	struct controller *c = (struct controller *)module;

	/* TODO: handle cmdu types relevant for operating profile. */

	if (type >= CMDU_TYPE_1905_START && type <= CMDU_TYPE_MAP_START) {
		if (i1905ftable[type])
			return true;
	} else if (type >= CMDU_TYPE_MAP_START && type <= CMDU_TYPE_MAP_END) {
		if (cntlr_mapftable[type - CMDU_TYPE_MAP_START])
			return true;
	}

	return false;
}

int cntlr_handle_map_event(void *module, uint16_t cmdutype, uint16_t mid,
						uint8_t *tlvs, int len)
{
	struct controller *c = (struct controller *)module;
	const map_cmdu_handler_t *f;
	int idx;
	int ret;

	trace("%s: ---> cmdu = %d\n", __func__, cmdutype);

	if (cmdutype >= CMDU_TYPE_MAP_START) {
		idx = cmdutype - CMDU_TYPE_MAP_START;
		f = cntlr_mapftable;
	} else {
		idx = cmdutype;
		f = i1905ftable;
	}

	if (f[idx]) {
		ret = f[idx](c, mid, tlvs, len);
	}

	//TODO: check ret

	return ret;
}
