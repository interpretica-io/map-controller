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

#include <easy/easy.h>
#include <wifi.h> // TODO: remove wifi.h

#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "liblist.h"
#include "config.h"
#include "comm.h"
#include "msgqueue.h"
#include "worker.h"
#include "cntlr.h"

#include <map1905/map2.h>
#include <map1905/maputils.h>

#include "cntlr_map_debug.h"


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

int handle_ap_autoconfig_search(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_ap_autoconfig_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_ap_autoconfig_wsc(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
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
	//struct controller *c = (struct controller *)module;

	/* TODO: handle cmdu types relevant for operating profile. */

	if (type >= CMDU_TYPE_1905_START && type <= CMDU_TYPE_MAP_START) {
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

	test_cmdu(cmdu);

	if (f[idx].handle)
		ret = f[idx].handle(c, cmdu);

	if (verbose >= 4 && f[idx].debug)
		f[idx].debug(c, cmdu);


	map_free_cmdu(cmdu);

	//TODO: check ret

	return ret;
}
