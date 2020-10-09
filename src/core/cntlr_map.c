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

#define for_each_tlv(e, _buf, _len)					  \
for ((e) = (struct tlv *)(_buf);					  \
	(e)->len && (_buf) + (_len) - (uint8_t *)(e) - 3 - (e)->len >= 0; \
		(e) = (struct tlv *)(_buf + 3 + (e)->len))

struct tlv {
	uint8_t type;
	uint16_t len;
	uint8_t value[];
} __attribute__ ((packed));


typedef int (*map_cmdu_handler_t)(void *cntlr, struct cmdu_cstruct *cmdu);


int handle_topology_notification(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_topology_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_ap_autoconfig_search(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_ap_autoconfig_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_ap_autoconfig_wsc(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}


int handle_1905_ack(void *cntlr, struct cmdu_cstruct *cmdu)
{

	return 0;
}


static bool ap_caps_info_from_tlv(struct controller *c,
					struct cmdu_cstruct *cmdu_data)
{
	int i, j, k;
	int radio_index, bss_index;
	uint8_t *tlv = NULL;

	for (i = 0; i < cmdu_data->num_tlvs; i++) {
		tlv = cmdu_data->tlvs[i];
		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
		switch (*tlv) {
		case MAP_TLV_AP_CAPABILITY:
			{
				struct tlv_ap_cap *p = (struct tlv_ap_cap *)tlv;

				trace("\top_ch_metric_reporting: %d\n", p->op_ch_metric_reporting);
				trace("\tnon_op_ch_metric_reporting: %d\n", p->non_op_ch_metric_reporting);
				trace("\tagent_init_rcpi_steering: %d\n", p->agent_init_rcpi_steering);
				break;
			}
		case MAP_TLV_AP_RADIO_BASIC_CAPABILITIES:
			{
				struct tlv_ap_radio_basic_cap *p = (struct tlv_ap_radio_basic_cap *)tlv;

				trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
				trace("\tmax_bss_nr: %d\n", p->max_bss_nr);
				trace("\toperating_classes_nr: %d\n", p->operating_classes_nr);
				for (j = 0; j < p->operating_classes_nr; j++) {
					trace("\t\top_class: %d\n", p->operating_class[j].op_class);
					trace("\t\tmax_tx_power: %d\n", p->operating_class[j].max_tx_power);
					trace("\t\tnon_op_ch_nr: %d\n", p->operating_class[j].non_op_ch_nr);

					for (k = 0; k < p->operating_class[j].non_op_ch_nr; k++)
						trace("\t\t\tchannel: %d\n", p->operating_class[j].channel[k]);
				}
				break;
			}
		case MAP_TLV_AP_HT_CAPABILITIES:
			{
				struct tlv_ap_ht_cap *p = (struct tlv_ap_ht_cap *)tlv;

				trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
				trace("\tmax_tx_streams_supported: %d\n", p->max_tx_streams_supported);
				trace("\tmax_tx_streams_supported: ");
				print_bits(p->max_tx_streams_supported, 2, 2);
				trace("\tmax_rx_streams_supported: ");
				print_bits(p->max_rx_streams_supported, 2, 2);
				trace("\tgi_20_support: %s\n", (p->gi_20_support ? "true" : "false"));
				trace("\tgi_40_support: %s\n", (p->gi_40_support ? "true" : "false"));
				trace("\tht_40_support: %s\n", (p->ht_40_support ? "true" : "false"));
				break;
			}
		case MAP_TLV_AP_VHT_CAPABILITIES:
			{
				struct tlv_ap_vht_cap *p = (struct tlv_ap_vht_cap *)tlv;

				trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
				trace("\tvht_tx_mcs_supported: ");
				print_bits(p->vht_tx_mcs_supported, 16, 2);
				trace("\tvht_rx_mcs_supported: ");
				print_bits(p->vht_rx_mcs_supported, 16, 2);
				trace("\tmax_tx_streams_supported: ");
				print_bits(p->max_tx_streams_supported, 3, 3);
				trace("\tmax_rx_streams_supported: ");
				print_bits(p->max_rx_streams_supported, 3, 3);
				trace("\tgi_80_support: %s\n", (p->gi_80_support ? "true" : "false"));
				trace("\tgi_160_support: %s\n", (p->gi_160_support ? "true" : "false"));
				trace("\tvht160_support: %s\n", (p->vht_160_support ? "true" : "false"));
				trace("\tsu_beamformer_capable: %s\n", (p->su_beamformer_capable ? "true" : "false"));
				trace("\tmu_beamformer_capable: %s\n", (p->mu_beamformer_capable ? "true" : "false"));
				break;
			}
		default:
			fprintf(stdout, "unknown TLV in CMDU:|%s|", map_stringify_cmdu_type(cmdu_data->message_type));
			break;
		}
		trace("\n");
	}

	return 0;
}

int handle_ap_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("%s: --->\n", __func__);
	trace("parsing AP capabilities of |%s:" MACFMT "|\n", cmdu->intf_name, MAC2STR(cmdu->origin));

	ap_caps_info_from_tlv(cntlr, cmdu);

	return 0;
}


int handle_channel_pref_report(void *cntlr, struct cmdu_cstruct *cmdu)
{

	return 0;
}

int handle_channel_sel_response(void *cntlr, struct cmdu_cstruct *cmdu)
{

	return 0;
}

int handle_oper_channel_report(void *cntlr, struct cmdu_cstruct *cmdu)
{

	return 0;
}

static bool sta_caps_info_from_tlv(struct controller *c,
					struct cmdu_cstruct *cmdu_data)
{
	int i, j, k;
	int radio_index, bss_index;
	uint8_t *tlv = NULL;

	for (i = 0; i < cmdu_data->num_tlvs; i++) {
		tlv = cmdu_data->tlvs[i];
		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
		switch (*tlv) {
		case MAP_TLV_CLIENT_INFO:
			{
				struct tlv_client_info *p = (struct tlv_client_info *)tlv;

				trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
				trace("\tclient_addr: " MACFMT "\n", MAC2STR(p->client_addr));
				break;
			}
		case MAP_TLV_CLIENT_CAPABILITY_REPORT:
			{
				struct tlv_client_cap_report *p = (struct tlv_client_cap_report *)tlv;
				char *frame;
				int offset = 1 + 2 + 1;

				frame = calloc(1, (2 * (p->tlv_len - offset)) + 1);
				if (!frame)
					continue;

				btostr(p->frame_body + offset, p->tlv_len - offset, frame);

				trace("\tresult_code: 0x%02x\n", p->result_code);
				trace("\tframe: 0x%s\n", frame);
				break;
			}
		case MAP_TLV_ERROR_CODE:
			{
				struct tlv_error_code *p = (struct tlv_error_code *)tlv;

				trace("\treason_code: 0x%02x\n", p->reason_code);
				if (p->reason_code == 0x02)
					trace("\tclient_addr: " MACFMT "\n", MAC2STR(p->addr));

				break;
			}
		default:
			fprintf(stdout, "unknown TLV in CMDU:|%s|", map_stringify_cmdu_type(cmdu_data->message_type));
			break;
		}
		trace("\n");
	}

	return 0;
}

int handle_sta_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	trace("received sta caps report!\n");
	sta_caps_info_from_tlv(cntlr, cmdu);
	return 0;
}

int handle_ap_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_sta_link_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_unassoc_sta_link_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_beacon_metrics_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_sta_steer_btm_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_sta_steer_complete(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_backhaul_sta_steer_response(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_channel_scan_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_sta_disassoc_stats(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_assoc_status_notification(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_tunneled_message(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}

int handle_backhaul_sta_caps_report(void *cntlr, struct cmdu_cstruct *cmdu)
{
	return 0;
}


int handle_failed_connection_msg(void *cntlr, struct cmdu_cstruct *cmdu)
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
	//struct controller *c = (struct controller *)module;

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
			   char *rxif, uint8_t *src, uint8_t *tlvs, int len)
{
	struct controller *c = (struct controller *)module;
	const map_cmdu_handler_t *f;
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

	if (f[idx]) {
		cmdu = map_build_cmdu(cmdutype, mid, rxif, src, tlvs);
		if (cmdu) {
			ret = f[idx](c, cmdu);
			map_free_cmdu(cmdu);
		} else {
			dbg("%s: map_build_cmdu() failed!\n", __func__);
		}
	}

	//TODO: check ret

	return ret;
}
