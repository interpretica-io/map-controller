/*
 * cntlr_map_debug.c - implements MAP2 CMDUs debug/test handling
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: jakob.olsson@iopsys.eu
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <easy/easy.h>

#include "utils.h"
#include "debug.h"

#include <timer_impl.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <map2.h>
#include <map_module.h>

#include "cntlr_map_debug.h"

int debug_topology_notification(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	uint8_t *tlv = NULL;
//	trace("%s: --->\n", __func__);
//	tlv = (uint8_t *) cmdu->tlvs[0];
//	trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//	struct tlv_client_assoc_event *p =
//			(struct tlv_client_assoc_event *)tlv;
//	trace("\tclient_addr: " MACFMT "\n", MAC2STR(p->client_addr));
//	trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
//	trace("\tassoc_event: %d\n\n", p->assoc_event);
//	return 0;
}

int debug_topology_response(void *cntlr, struct cmdu_buff *cmdu)
{
	/* TODO: TODO: debug base TLVs */
	struct tlv_policy a_policy[] = {
		[0] = { .type = MAP_TLV_SUPPORTED_SERVICE, .present = TLV_PRESENT_ONE },
		[1] = { .type = MAP_TLV_AP_OPERATIONAL_BSS, .present = TLV_PRESENT_ONE },
		[2] = { .type = MAP_TLV_ASSOCIATED_CLIENTS, .present = TLV_PRESENT_ONE },
		[3] = { .type = MAP_TLV_MULTIAP_PROFILE, .present = TLV_PRESENT_ONE }
	};
	struct tlv *tv[4][16] = {0};

	cmdu_parse_tlvs(cmdu, tv, a_policy, 4);

	trace("%s: --->\n", __func__);
	trace("parsing topology response |" MACFMT "|CMDU: topology response\n",
			MAC2STR(cmdu->origin));

	if (tv[0][0]) {
		int i;
		uint8_t *tlv = (uint8_t *) tv[0][0]->data;

		trace("TLV: supported service\n");

		trace("\tsupported_services_list: %d\n",
			tlv[0]);
		for (i = 0; i < tlv[0]; i++) {
			trace("\t\tservice: %s\n",
				(tlv[(i+1)] ?
				"Multi-AP Agent" : "Multi-AP Controller"));
		}
	}


	if (tv[1][0]) {
		/*
struct tlv_ap_oper_bss {
	uint8_t num_radio;
	struct ap_oper_bss_radiolist {
		uint8_t radio[6];
		uint8_t num_bss;
		struct ap_oper_bss_bss {
			uint8_t bssid[6];
			uint8_t ssidlen;
			char ssid[32];
		} bss[];
	} radiolist[];
} __attribute__((packed));
		*/
		struct tlv_ap_oper_bss *tlv = (struct tlv_ap_oper_bss *)tv[1][0]->data;
		uint8_t *data = (uint8_t *) tlv + 1;
		int i, offset = 0;

		offset += 1;

		trace("TLV: oper bss\n");

		trace("\tradios_nr: %d\n", tlv->num_radio);
		for (i = 0; i < tlv->num_radio; i++) {
			uint8_t num_bss = 0;
			int j;

			trace("\t\tradio_id: " MACFMT "\n",
				MAC2STR(&tlv[offset]));
			offset += 6;

			memcpy(&num_bss, &tlv[offset], 1);
			offset += 1;

			trace("\t\tbss_nr: %d\n",
				num_bss);
			for (j = 0; j < num_bss; j++) {
				uint8_t ssidlen = 0;

				trace("\t\t\tbssid: " MACFMT "\n",
					MAC2STR(&tlv[offset]));
				offset += 6;

				memcpy(&ssidlen, &tlv[offset], 1);
				trace("\t\t\tssid_len: %d\n",
					ssidlen);
				offset += 1;

				trace("\t\t\tssid: %.*s\n",
					ssidlen,
					&tlv[offset]);
				offset += 32;
			}
		}
	}

	if (tv[2][0]) {
/*
struct tlv_assoc_client {
	uint8_t num_bss;
	struct assoc_client_bss {
		uint8_t bssid[6];
		uint16_t num_client;
		struct assoc_client_sta {
			uint8_t macaddr[6];
			uint16_t conntime;
		} sta[];
	} bss[];
} __attribute__((packed));
*/
		struct tlv_assoc_client *tlv = (struct tlv_assoc_client *)tv[2][0]->data;
		int i, offset = 0;

		offset += 1;

		trace("TLV: assoc client\n");


		trace("\tbss_nr: %d\n", tlv->num_bss);
		for (i = 0; i < tlv->num_bss; i++) {
			uint16_t num_client = 0;
			int j;

			trace("\t\tbssid: " MACFMT "\n",
				MAC2STR(&tlv[offset]));
			offset += 6;

			num_client = BUF_GET_BE16(tlv[offset]);
			offset += 2;

			trace("\t\tassoc_clients_nr: %u\n", num_client);
			for (j = 0; j < num_client; j++) {
				uint16_t conntime = 0;

				trace("\t\t\tclient_addr: " MACFMT "\n",
					MAC2STR(&tlv[offset]));
				offset += 6;

				conntime = BUF_GET_BE16(tlv[offset]);
				offset += 2;
				trace("\t\t\tuptime: 0x%04x\n", conntime);
			}
		}
	}

	if (tv[3][0]) {
/*
struct tlv_map_profile {
	uint8_t profile;
} __attribute__((packed));
*/
		struct tlv_map_profile *tlv = (struct tlv_map_profile *)tv[3][0]->data;

		trace("TLV: map profile\n");
		trace("\tprofile: %d\n", tlv->profile);
	}

	dbg("%s %d\n", __func__, __LINE__);

	return 0;
}

int debug_ap_autoconfig_search(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int debug_ap_autoconfig_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int debug_ap_autoconfig_wsc(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}


int debug_1905_ack(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing 1905 ack of |%s:" MACFMT "|\n", cmdu->intf_name,
//		MAC2STR(cmdu->origin));
//
//	int i, j, k;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_ERROR_CODE:
//			{
//				struct tlv_error_code *p = (struct tlv_error_code *)tlv;
//
//				trace("\treason_code: %d\n",
//						p->reason_code);
//				trace("\tsta addr: " MACFMT "\n",
//						MAC2STR(p->addr));
//				break;
//			}
//		default:
//				fprintf(stdout, "unknown TLV in CMDU:|%s|",
//					map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_ap_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing AP capabilities of |%s:" MACFMT "|\n", cmdu->intf_name,
//			MAC2STR(cmdu->origin));
//
//	int i, j, k;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_AP_CAPABILITY:
//			{
//				struct tlv_ap_cap *p = (struct tlv_ap_cap *)tlv;
//
//				trace("\top_ch_metric_reporting: %d\n",
//						p->op_ch_metric_reporting);
//				trace("\tnon_op_ch_metric_reporting: %d\n",
//						p->non_op_ch_metric_reporting);
//				trace("\tagent_init_rcpi_steering: %d\n",
//						p->agent_init_rcpi_steering);
//				break;
//			}
//		case MAP_TLV_AP_RADIO_BASIC_CAPABILITIES:
//			{
//				struct tlv_ap_radio_basic_cap *p =
//					(struct tlv_ap_radio_basic_cap *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
//				trace("\tmax_bss_nr: %d\n", p->max_bss_nr);
//				trace("\toperating_classes_nr: %d\n", p->operating_classes_nr);
//				for (j = 0; j < p->operating_classes_nr; j++) {
//					trace("\t\top_class: %d\n",
//							p->operating_class[j].op_class);
//					trace("\t\tmax_tx_power: %d\n",
//							p->operating_class[j].max_tx_power);
//					trace("\t\tnon_op_ch_nr: %d\n",
//							p->operating_class[j].non_op_ch_nr);
//
//					for (k = 0; k < p->operating_class[j].non_op_ch_nr; k++)
//						trace("\t\t\tchannel: %d\n",
//								p->operating_class[j].channel[k]);
//				}
//				break;
//			}
//		case MAP_TLV_AP_HT_CAPABILITIES:
//			{
//				struct tlv_ap_ht_cap *p =
//						(struct tlv_ap_ht_cap *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//						MAC2STR(p->radio_id));
//				trace("\tmax_tx_streams_supported: %d\n",
//						p->max_tx_streams_supported);
//				trace("\tmax_tx_streams_supported: ");
//				print_bits(p->max_tx_streams_supported, 2, 2);
//				trace("\tmax_rx_streams_supported: ");
//				print_bits(p->max_rx_streams_supported, 2, 2);
//				trace("\tgi_20_support: %s\n",
//						(p->gi_20_support ? "true" : "false"));
//				trace("\tgi_40_support: %s\n",
//						(p->gi_40_support ? "true" : "false"));
//				trace("\tht_40_support: %s\n",
//						(p->ht_40_support ? "true" : "false"));
//				break;
//			}
//		case MAP_TLV_AP_VHT_CAPABILITIES:
//			{
//				struct tlv_ap_vht_cap *p =
//					(struct tlv_ap_vht_cap *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//					MAC2STR(p->radio_id));
//				trace("\tvht_tx_mcs_supported: ");
//				print_bits(p->vht_tx_mcs_supported, 16, 2);
//				trace("\tvht_rx_mcs_supported: ");
//				print_bits(p->vht_rx_mcs_supported, 16, 2);
//				trace("\tmax_tx_streams_supported: ");
//				print_bits(p->max_tx_streams_supported, 3, 3);
//				trace("\tmax_rx_streams_supported: ");
//				print_bits(p->max_rx_streams_supported, 3, 3);
//				trace("\tgi_80_support: %s\n",
//						(p->gi_80_support ? "true" : "false"));
//				trace("\tgi_160_support: %s\n",
//						(p->gi_160_support ? "true" : "false"));
//				trace("\tvht160_support: %s\n",
//						(p->vht_160_support ? "true" : "false"));
//				trace("\tsu_beamformer_capable: %s\n",
//						(p->su_beamformer_capable ? "true" : "false"));
//				trace("\tmu_beamformer_capable: %s\n",
//						(p->mu_beamformer_capable ? "true" : "false"));
//				break;
//			}
//		case MAP_TLV_CHANNEL_SCAN_CAPABILITY:
//			{
//				struct tlv_ch_scan_cap *p =
//					(struct tlv_ch_scan_cap *)tlv;
//				int j;
//
//				trace("\tnbr_radios: %d\n", p->nbr_radios);
//				for (j = 0; j < p->nbr_radios; j++) {
//					int k;
//
//					trace("\t\tradio_id: " MACFMT "\n",
//							MAC2STR(p->radio[j].radio_id));
//					trace("\t\ton_boot: %d\n", p->radio[j].on_boot);
//					trace("\t\tscan_impact: 0x%02x\n", p->radio[j].scan_impact);
//					trace("\t\tmin_scan_interval: %d\n",
//							p->radio[j].min_scan_interval);
//					trace("\t\tnbr_op_classes: %d\n",
//						p->radio[j].nbr_op_classes);
//
//					for (k = 0; k < p->radio[j].nbr_op_classes; k++) {
//						int l;
//
//						trace("\t\t\top_class: %d\n",
//							p->radio[j].op_class[k].op_class);
//						trace("\t\t\tnbr_ch: %d\n",
//							p->radio[j].op_class[k].nbr_ch);
//
//						for (l = 0; l < p->radio[j].op_class[k].nbr_ch; l++) {
//							trace("\t\t\t\tch: %d\n",
//								p->radio[j].op_class[k].ch[l]);
//						}
//					}
//					trace("\n");
//				}
//				break;
//			}
//		case MAP_TLV_CAC_CAPABILITY:
//			{
//				struct tlv_cac_cap *p =
//					(struct tlv_cac_cap *)tlv;
//				int j;
//
//				trace("\tcountry_code: %c%c\n", p->country_code[0], p->country_code[1]);
//				trace("\tnbr_radios: %d\n", p->nbr_radios);
//				for (j = 0; j < p->nbr_radios; j++) {
//					int k;
//
//					trace("\t\tradio_id: " MACFMT "\n",
//							MAC2STR(p->radio_data[j].radio_id));
//					trace("\t\tnbr_cac_types: %d\n",
//							p->radio_data[j].nbr_cac_types);
//					for (k = 0; k < p->radio_data[j].nbr_cac_types; k++) {
//						int l;
//
//						trace("\t\t\tcac_method_supported: 0x%02x\n",
//							p->radio_data[j].cac_data[k].cac_method_supported);
//						trace("\t\t\tduration: %d\n",
//							p->radio_data[j].cac_data[k].duration);
//						trace("\t\t\tnbr_op_classes: %d\n",
//							p->radio_data[j].cac_data[k].nbr_op_classes);
//
//						for (l = 0; l < p->radio_data[j].cac_data[k].nbr_op_classes; l++) {
//							int m;
//
//							trace("\t\t\t\top_class: %d\n",
//								p->radio_data[j].cac_data[k].op_class_data[l].op_class);
//							trace("\t\t\t\tnbr_ch: %d\n",
//								p->radio_data[j].cac_data[k].op_class_data[l].nbr_ch);
//
//							for (m = 0; m < p->radio_data[j].cac_data[k].op_class_data[l].nbr_ch; m++)
//								trace("\t\t\t\t\tch: %d\n",
//									p->radio_data[j].cac_data[k].op_class_data[l].ch[m]);
//						}
//					}
//					trace("\n");
//				}
//				break;
//			}
//		case MAP_TLV_PROFILE2_AP_CAPABILITY:
//			{
//				struct tlv_profile2_ap_cap *p =
//						(struct tlv_profile2_ap_cap *)tlv;
//
//				trace("\tbyte_counter: 0x%02x\n", p->byte_counter);
//				trace("\tmax_vids: 0x%02x\n", p->max_vids);
//				break;
//			}
//		case MAP_TLV_METRIC_COLLECTION_INTERVAL:
//			{
//				struct tlv_metric_collection_interval *p =
//						(struct tlv_metric_collection_interval *)tlv;
//
//				trace("\tcollection_interval: %d ms\n", p->collection_interval);
//				break;
//			}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|",
//					map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//	return 0;
}


int debug_channel_pref_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing channel pref of |%s:" MACFMT "|\n", cmdu->intf_name,
//		MAC2STR(cmdu->origin));
//
//	int i, j, k;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_CHANNEL_PREFERENCE:
//			{
//				struct tlv_channel_pref  *p =
//					(struct tlv_channel_pref *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//						MAC2STR(p->radio_id));
//				trace("\tch_preference_op_class_nr: %d\n",
//						p->ch_preference_op_class_nr);
//
//				for (j = 0; j < p->ch_preference_op_class_nr; j++) {
//					trace("\t\top_class: %d\n",
//						p->op_class[j].op_class);
//					trace("\t\top_channel_nr: %d\n",
//						p->op_class[j].channel_nr);
//
//					for (k = 0; k < p->op_class[j].channel_nr; k++) {
//						trace("\t\t\tchannel: %d\n",
//							p->op_class[j].channel_list[k]);
//					}
//					trace("\t\tpreference: %d\n",
//						p->op_class[j].preference);
//					trace("\t\tpreference_reason: %d\n",
//						p->op_class[j].preference_reason);
//				}
//				break;
//			}
//		case MAP_TLV_RADIO_OPERATION_RESTRICTION:
//			{
//				struct tlv_radio_oper_restrict *p =
//					(struct tlv_radio_oper_restrict *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//					MAC2STR(p->radio_id));
//				trace("\top_restricted_op_class_nr: %d\n",
//					p->op_restricted_op_class_nr);
//
//				for (j = 0; j < p->op_restricted_op_class_nr; j++) {
//					trace("\t\top_class: %d\n",
//						p->restricted_op_class[j].op_class);
//					trace("\t\top_channel_nr: %d\n",
//						p->restricted_op_class[j].channel_nr);
//
//					for (k = 0; k < p->restricted_op_class[j].channel_nr; k++) {
//						trace("\t\t\tchannel: %d\n",
//							p->restricted_op_class[j].restricted_channels[k].channel);
//						trace("\t\t\tmin_freq_sep: %d\n",
//							p->restricted_op_class[j].restricted_channels[k].min_freq_sep);
//					}
//				}
//				break;
//			}
//		case MAP_TLV_CAC_COMPLETION_REPORT:
//			{
//				struct tlv_cac_comp_report *p =
//					(struct tlv_cac_comp_report *)tlv;
//
//				trace("\tnbr_radios: %d\n",
//					p->nbr_radios);
//
//				for (j = 0; j < p->nbr_radios; j++) {
//					trace("\t\tradio_id: " MACFMT "\n",
//						MAC2STR(p->radio_data[j].radio_id));
//					trace("\t\top_class: %d\n",
//						p->radio_data[j].op_class);
//					trace("\t\tchannel: %d\n",
//						p->radio_data[j].ch);
//					trace("\t\tcompletion_status %d\n",
//						p->radio_data[j].completion_status);
//					trace("\t\tnbr_pairs %d\n",
//						p->radio_data[j].nbr_pairs);
//
//					for (k = 0; k < p->radio_data[j].nbr_pairs; k++) {
//						trace("\t\t\top_class_detected: %d\n",
//							p->radio_data[j].pair_data[k].op_class_detected);
//						trace("\t\t\tch_detected: %d\n",
//							p->radio_data[j].pair_data[k].ch_detected);
//					}
//				}
//				break;
//			}
//		case MAP_TLV_CAC_STATUS_REPORT:
//			{
//				struct tlv_cac_status_report *p =
//					(struct tlv_cac_status_report *)tlv;
//
//				trace("\tnbr_available_ch: %d\n",
//					p->nbr_available_ch);
//
//				for (j = 0; j < p->nbr_available_ch; j++) {
//					trace("\t\top_class: %d\n",
//						p->ch_data[j].op_class);
//					trace("\t\tchannel: %d\n",
//						p->ch_data[j].ch);
//					trace("\t\ttime: %d\n",
//						p->ch_data[j].time);
//				}
//
//				trace("\tnbr_pairs_duration: %d\n",
//					p->nbr_pairs_duration);
//
//				for (j = 0; j < p->nbr_pairs_duration; j++) {
//					trace("\t\top_class: %d\n",
//						p->duration_pair_data[j].op_class);
//					trace("\t\tchannel: %d\n",
//						p->duration_pair_data[j].ch);
//					trace("\t\ttime: %d\n",
//						p->duration_pair_data[j].time);
//				}
//
//				trace("\tnbr_pairs_coundown: %d\n",
//					p->nbr_pairs_coundown);
//
//				for (j = 0; j < p->nbr_pairs_coundown; j++) {
//					trace("\t\top_class: %d\n",
//						p->count_pair_data[j].op_class);
//					trace("\t\tchannel: %d\n",
//						p->count_pair_data[j].ch);
//					trace("\t\ttime: %d\n",
//						p->count_pair_data[j].time);
//				}
//				break;
//			}
//		default:
//				fprintf(stdout, "unknown TLV in CMDU:|%s|",
//				map_stringify_cmdu_type(cmdu->message_type));
//				break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_channel_sel_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing channel selection response of |%s:" MACFMT "|\n",
//		cmdu->intf_name,
//		MAC2STR(cmdu->origin));
//
//	int i;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_CHANNEL_SELECTION_RESPONSE:
//			{
//				struct tlv_ch_selection_resp *p =
//					(struct tlv_ch_selection_resp *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//					MAC2STR(p->radio_id));
//				trace("\tresponse_code: %d\n",
//					p->response_code);
//				break;
//			}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|",
//				map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_oper_channel_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing operating channel report of |%s:" MACFMT "|\n",
//		cmdu->intf_name,
//		MAC2STR(cmdu->origin));
//
//	int i, j;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_OPERATING_CHANNEL_REPORT:
//			{
//				struct tlv_oper_ch_report *p =
//					(struct tlv_oper_ch_report *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n",
//					MAC2STR(p->radio_id));
//				trace("\tch_preference_op_class_nr: %d\n",
//					p->op_ch_op_class_nr);
//				for (j = 0; j < p->op_ch_op_class_nr; j++) {
//					trace("\t\top_class: %d\n",
//						p->op_ch_op_class[j].op_class);
//					trace("\t\top_channel: %d\n",
//						p->op_ch_op_class[j].channel);
//				}
//				trace("\tcurr_tx_power: %d\n",
//					p->curr_tx_power);
//				break;
//			}
//		default:
//				fprintf(stdout, "unknown TLV in CMDU:|%s|",
//				map_stringify_cmdu_type(cmdu->message_type));
//				break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_sta_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	int i;
//	uint8_t *tlv = NULL;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing AP capabilities of |%s:" MACFMT "|\n",
//			cmdu->intf_name, MAC2STR(cmdu->origin));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = cmdu->tlvs[i];
//		trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_CLIENT_INFO:
//			{
//				struct tlv_client_info *p =
//						(struct tlv_client_info *)tlv;
//
//				trace("\tbssid: " MACFMT "\n",
//						MAC2STR(p->bssid));
//				trace("\tclient_addr: " MACFMT "\n",
//						MAC2STR(p->client_addr));
//				break;
//			}
//		case MAP_TLV_CLIENT_CAPABILITY_REPORT:
//			{
//				struct tlv_client_cap_report *p =
//						(struct tlv_client_cap_report *)tlv;
//				char *frame;
//				int offset = 1 + 2 + 1;
//
//				trace("\tresult_code: 0x%02x\n", p->result_code);
//
//				/* if tlv is shorter or equal to the offset len,
//				 * then no frame is passed
//				 */
//				if (p->tlv_len <= offset)
//					break;
//
//				frame = calloc(1,
//						(2 * (p->tlv_len - offset)) + 1);
//				if (!frame)
//					break;
//
//				btostr(p->frame_body + offset,
//						p->tlv_len - offset, frame);
//
//				trace("\tframe: 0x%s\n", frame);
//				break;
//			}
//		case MAP_TLV_ERROR_CODE:
//			{
//				struct tlv_error_code *p =
//						(struct tlv_error_code *)tlv;
//
//				trace("\treason_code: 0x%02x\n", p->reason_code);
//				if (p->reason_code == 0x02)
//					trace("\tclient_addr: " MACFMT "\n",
//							MAC2STR(p->addr));
//
//				break;
//			}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|",
//					map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//
//	return 0;
}

int debug_ap_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	int i;
	int offset, idx = 0;
	struct tlv *tv[6][16] = { 0 };
	struct tlv_policy metric_policy[] = {
		[0] = { .type = MAP_TLV_AP_METRICS, .present = TLV_PRESENT_MORE },
		[1] = { .type = MAP_TLV_ASSOCIATED_STA_TRAFFIC_STATS, .present = TLV_PRESENT_MORE },
		[2] = { .type = MAP_TLV_ASSOCIATED_STA_LINK_METRICS, .present = TLV_PRESENT_MORE },
		[3] = { .type = MAP_TLV_AP_EXTENDED_METRICS, .present = TLV_PRESENT_MORE },
		[4] = { .type = MAP_TLV_RADIO_METRICS, .present = TLV_PRESENT_MORE },
		[5] = { .type = MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS, .present = TLV_PRESENT_MORE }
	};

	trace("%s: --->\n", __func__);
	trace("parsing ap metric response |" MACFMT "\n",
			MAC2STR(cmdu->origin));

	cmdu_parse_tlvs(cmdu, tv, metric_policy, 6);

	idx = 0;
	while (tv[0][idx]) {
		size_t out_len;
		int index = 0;
		unsigned char est_str[16];
		struct tlv_ap_metrics *p = (struct tlv_ap_metrics *) tv[0][idx++]->data;

		trace("MAP_TLV_AP_METRICS:\n");
		trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
		trace("\tchannel_utilization: %d\n", p->channel_utilization);
		trace("\tnum_station: %d\n", BUF_GET_BE16(p->num_station));
		trace("\tesp_ac: %d\n", p->esp_ac);
		if (p->esp_ac & ESP_AC_BE) {
			out_len = sizeof(est_str);
			memset(est_str, 0, sizeof(est_str));
			base64_encode(p->esp_be, 3, est_str, &out_len);
			trace("\tservice_param_info_be:%s\n", (char *)est_str);
		}
		if (p->esp_ac & ESP_AC_BK) {
			out_len = sizeof(est_str);
			memset(est_str, 0, sizeof(est_str));
			base64_encode(p->esp + index, 3, est_str, &out_len);
			trace("\tservice_param_info_bk:%s\n", (char *)est_str);
			index += 3;
		}
		if (p->esp_ac & ESP_AC_VO) {
			out_len = sizeof(est_str);
			memset(est_str, 0, sizeof(est_str));
			base64_encode(p->esp + index, 3, est_str, &out_len);
			trace("\tservice_param_info_vo:%s\n", (char *)est_str);
			index += 3;
		}
		if (p->esp_ac & ESP_AC_VI) {
			out_len = sizeof(est_str);
			memset(est_str, 0, sizeof(est_str));
			base64_encode(p->esp + index, 3, est_str, &out_len);
			trace("\tservice_param_info_vi:%s\n", (char *)est_str);
		}
	}

	idx = 0;
	while (tv[1][idx]) {
		struct tlv_assoc_sta_traffic_stats *p =
			(struct tlv_assoc_sta_traffic_stats *) tv[1][idx++]->data;

		trace("MAP_TLV_ASSOCIATED_STA_TRAFFIC_STATS:\n");
		trace("\tsta: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tbytes_sent: %lu\n", BUF_GET_BE32(p->tx_bytes));
		trace("\tbytes_received: %lu", BUF_GET_BE32(p->rx_bytes));
		trace("\tpackets_sent: %lu\n", BUF_GET_BE32(p->tx_packets));
		trace("\tpackets_received: %lu\n", BUF_GET_BE32(p->rx_packets));
		trace("\ttx_packets_err: %lu\n", BUF_GET_BE32(p->tx_err_packets));
		trace("\trx_packets_err: %lu\n", BUF_GET_BE32(p->rx_err_packets));
		trace("\tretransmission_cnt: %lu\n", BUF_GET_BE32(p->rtx_packets));
	}

	idx = 0;
	while (tv[2][idx]) {
		uint8_t *tv_data = (uint8_t *)tv[2][idx++]->data;
		struct tlv_assoc_sta_link_metrics *p =
			(struct tlv_assoc_sta_link_metrics *)tv_data;

		trace("MAP_TLV_ASSOCIATED_STA_LINK_METRICS:\n");
		trace("\tsta: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tnum_bss: %d\n", p->num_bss);
		offset = sizeof(*p);
		for (i = 0; i < p->num_bss; i++) {
			struct assoc_sta_link_metrics_bss *b =
				(struct assoc_sta_link_metrics_bss *)&tv_data[offset];

			trace("\t\tbssid: " MACFMT "\n", MAC2STR(b->bssid));
			trace("\t\ttime_delta: %lu\n",
					BUF_GET_BE32(b->time_delta));
			trace("\t\tdl_thput: %lu\n",
					BUF_GET_BE32(b->dl_thput));
			trace("\t\tul_thput: %lu\n",
					BUF_GET_BE32(b->ul_thput));
			trace("\t\tul_rcpi: %d\n", b->ul_rcpi);
			offset += sizeof(*b);
		}
	}

	idx = 0;
	while (tv[3][idx]) {
		struct tlv_ap_ext_metrics *p =
			(struct tlv_ap_ext_metrics *) tv[3][idx++]->data;

		trace("MAP_TLV_AP_EXTENDED_METRICS:\n");
		trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
		trace("\ttx_bytes_ucast: %lu\n", BUF_GET_BE32(p->tx_bytes_ucast));
		trace("\trx_bytes_ucast: %lu\n", BUF_GET_BE32(p->rx_bytes_ucast));
		trace("\ttx_bytes_mcast: %lu\n", BUF_GET_BE32(p->tx_bytes_mcast));
		trace("\trx_bytes_mcast: %lu\n", BUF_GET_BE32(p->rx_bytes_mcast));
		trace("\ttx_bytes_bcast: %lu\n", BUF_GET_BE32(p->tx_bytes_bcast));
		trace("\trx_bytes_bcast: %lu\n", BUF_GET_BE32(p->rx_bytes_bcast));
	}

	idx = 0;
	while (tv[4][idx]) {
		struct tlv_radio_metrics *p =
			(struct tlv_radio_metrics *) tv[4][idx++]->data;

		trace("MAP_TLV_RADIO_METRICS:\n");
		trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio));
		trace("\tnoise: %d\n", p->noise);
		trace("\ttransmit: %d\n", p->transmit);
		trace("\treceive_self: %d\n", p->receive_self);
		trace("\treceive_other: %d\n", p->receive_other);
	}

	idx = 0;
	while (tv[5][idx]) {
		uint8_t *tv_data = (uint8_t *)tv[5][idx++]->data;
		struct tlv_sta_ext_link_metric *p =
			(struct tlv_sta_ext_link_metric *)tv_data;

		trace("MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS:\n");
		trace("\tsta: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tnum_bss: %d\n", p->num_bss);
		offset = sizeof(*p);
		for (i = 0; i < p->num_bss; i++) {
			struct sta_ext_link_metric_bss *b =
				(struct sta_ext_link_metric_bss *)&tv_data[offset];

			trace("\t\tbssid: " MACFMT "\n", MAC2STR(b->bssid));
			trace("\t\tdl_rate: %lu\n", BUF_GET_BE32(b->dl_rate));
			trace("\t\tul_rate: %lu\n", BUF_GET_BE32(b->ul_rate));
			trace("\t\trx_util: %lu\n", BUF_GET_BE32(b->rx_util));
			trace("\t\ttx_util: %lu\n", BUF_GET_BE32(b->tx_util));
			offset += sizeof(*b);
		}
	}

	return 0;
}

int debug_sta_link_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	int i;
	int offset = 0;
	struct tlv *tv[3][16] = { 0 };
	struct tlv_policy sta_policy[] = {
		[0] = { .type = MAP_TLV_ASSOCIATED_STA_LINK_METRICS, .present = TLV_PRESENT_MORE },
		[1] = { .type = MAP_TLV_ERROR_CODE, .present = TLV_PRESENT_MORE },
		[2] = { .type = MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS, .present = TLV_PRESENT_MORE }
	};

	trace("%s: --->\n", __func__);
	trace("parsing sta link metric response |" MACFMT "\n",
			MAC2STR(cmdu->origin));
	cmdu_parse_tlvs(cmdu, tv, sta_policy, 3);

	if (tv[0][0]) {
		uint8_t *tv_data = (uint8_t *)tv[0][0]->data;
		struct tlv_assoc_sta_link_metrics *p =
			(struct tlv_assoc_sta_link_metrics *)tv_data;

		trace("MAP_TLV_ASSOCIATED_STA_LINK_METRICS:\n");
		trace("\tsta: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tnum_bss: %d\n", p->num_bss);
		offset = sizeof(*p);
		for (i = 0; i < p->num_bss; i++) {
			struct assoc_sta_link_metrics_bss *b =
				(struct assoc_sta_link_metrics_bss *)&tv_data[offset];

			trace("\t\tbssid: " MACFMT "\n", MAC2STR(b->bssid));
			trace("\t\ttime_delta: %lu\n",
					BUF_GET_BE32(b->time_delta));
			trace("\t\tdl_thput: %lu\n",
					BUF_GET_BE32(b->dl_thput));
			trace("\t\tul_thput: %lu\n",
					BUF_GET_BE32(b->ul_thput));
			trace("\t\tul_rcpi: %d\n", b->ul_rcpi);
			offset += sizeof(*b);
		}
	}

	if (tv[1][0]) {
		struct tlv_error_code *p =
			(struct tlv_error_code *)tv[1][0]->data;

		trace("MAP_TLV_ERROR_CODE:\n");
		trace("\treason_code: %d\n", p->reason);
		trace("\taddr: " MACFMT "\n", MAC2STR(p->macaddr));
	}

	if (tv[2][0]) {
		uint8_t *tv_data = (uint8_t *)tv[2][0]->data;
		struct tlv_sta_ext_link_metric *p =
			(struct tlv_sta_ext_link_metric *)tv_data;

		trace("MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS:\n");
		trace("\tsta: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tnum_bss: %d\n", p->num_bss);
		offset = sizeof(*p);
		for (i = 0; i < p->num_bss; i++) {
			struct sta_ext_link_metric_bss *b =
				(struct sta_ext_link_metric_bss *)&tv_data[offset];

			trace("\t\tbssid: " MACFMT "\n", MAC2STR(b->bssid));
			trace("\t\tdl_rate: %lu\n", BUF_GET_BE32(b->dl_rate));
			trace("\t\tul_rate: %lu\n", BUF_GET_BE32(b->ul_rate));
			trace("\t\trx_util: %lu\n", BUF_GET_BE32(b->rx_util));
			trace("\t\ttx_util: %lu\n", BUF_GET_BE32(b->tx_util));
			offset += sizeof(*b);
		}
	}

	return 0;
}

int debug_unassoc_sta_link_metrics_response(void *cntlr,
		struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int debug_beacon_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int debug_sta_steer_btm_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing steer btm report of |%s:" MACFMT "|\n",
//		cmdu->intf_name, MAC2STR(cmdu->origin));
//
//	int i, j;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_STEERING_BTM_REPORT:
//			{
//				struct tlv_steer_btm_report *p =
//					(struct tlv_steer_btm_report *)tlv;
//
//				trace("\tbssid: " MACFMT "\n",
//					MAC2STR(p->bssid));
//				trace("\tsta_macaddr: " MACFMT "\n",
//					MAC2STR(p->sta_mac_addr));
//				trace("\tstatus_code: %d\n",
//					p->status_code);
//				if (p->status_code == 0x00)
//					trace("\ttarget_bbsid: " MACFMT "\n",
//					MAC2STR(p->target_bssid));
//				break;
//			}
//		default:
//				fprintf(stdout, "unknown TLV in CMDU:|%s|",
//				map_stringify_cmdu_type(cmdu->message_type));
//				break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_sta_steer_complete(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
//	trace("parsing sta steer complete of |%s:" MACFMT "|\n",
//		cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}

int debug_backhaul_sta_steer_response(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	int i;
//	uint8_t *tlv = NULL;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing backhaul sta steer response of |%s:" MACFMT "|\n",
//			cmdu->intf_name, MAC2STR(cmdu->origin));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = cmdu->tlvs[i];
//		trace("CMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_BACKHAUL_STEERING_RESPONSE:
//			{
//				struct tlv_backhaul_steer_resp *p =
//						(struct tlv_backhaul_steer_resp *)tlv;
//
//				trace("\tbssid: " MACFMT "\n",
//						MAC2STR(p->bssid));
//				trace("\taddr: " MACFMT "\n",
//						MAC2STR(p->addr));
//
//				trace("\tres_code: 0x%02x\n", p->res_code);
//
//				break;
//			}
//		case MAP_TLV_ERROR_CODE:
//			{
//				struct tlv_error_code *p =
//						(struct tlv_error_code *)tlv;
//
//				trace("\treason_code: 0x%02x\n", p->reason_code);
//				break;
//			}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|",
//					map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//
//	return 0;
}

int debug_channel_scan_report(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	int i, j;
//	uint8_t *tlv = NULL;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_TIMESTAMP:
//		{
//			struct tlv_timestamp *p =
//					(struct tlv_timestamp *)tlv;
//			trace("\ttime_len: %d\n", p->time_len);
//			trace("\ttime: %s\n", p->time);
//			break;
//		}
//		case MAP_TLV_CHANNEL_SCAN_RES:
//		{
//			struct tlv_ch_scan_res *p1 =
//					(struct tlv_ch_scan_res *)tlv;
//			trace("\tradio_id: " MACFMT "\n", MAC2STR(p1->radio_id));
//			trace("\top_class: %d\n", p1->op_class);
//			trace("\tch: %d\n", p1->ch);
//			trace("\tscan_res: 0x%02x\n", p1->scan_res);
//			if (p1->scan_res == 0x00) {
//				trace("\ttime_len: %d\n", p1->time_len);
//				if (!p1->timestamp)
//					trace("\ttimestamp: %s\n", p1->timestamp);
//				trace("\tutilization: %d\n", p1->utilization);
//				trace("\tnoise: %d\n", p1->noise);
//				trace("\tnbr_neighbor: %d\n", p1->nbr_neighbors);
//				for (j = 0; j < p1->nbr_neighbors; j++) {
//					trace("\n\t\tbssid: " MACFMT "\n", MAC2STR(p1->neighbor_data[j].bssid));
//					trace("\t\tssid: %s\n", p1->neighbor_data[j].ssid);
//					trace("\t\tssid_len: %d\n", p1->neighbor_data[j].ssid_len);
//					trace("\t\tsignal_strength: %d\n", (signed char)p1->neighbor_data[j].signal_strength);
//					trace("\t\tbss_load_elm_present: %d\n", p1->neighbor_data[j].bss_load_elm_present);
//				}
//			}
//			break;
//		}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|", map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//
//	return 0;
}

int debug_sta_disassoc_stats(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);

	struct tlv *tv[3][16];
	struct tlv_policy disassoc_policy[] = {
		[0] = { .type = MAP_TLV_STA_MAC_ADDRESS, .present = TLV_PRESENT_ONE },
		[1] = { .type = MAP_TLV_REASON_CODE, .present = TLV_PRESENT_ONE },
		[2] = { .type = MAP_TLV_ASSOCIATED_STA_TRAFFIC_STATS, .present = TLV_PRESENT_ONE }
	};

	cmdu_parse_tlvs(cmdu, tv, disassoc_policy, 3);

	if (!tv[0][0] || !tv[1][0] || !tv[2][0])
		return -1;

	if (tv[0][0]) {
		struct tlv_sta_mac *p = (struct tlv_sta_mac *)tv[0][0]->data;

		trace("\taddr: " MACFMT "\n", MAC2STR(p->macaddr));
	}

	if (tv[1][0]) {
		struct tlv_reason_code *p = (struct tlv_reason_code *)tv[1][0]->data;

		trace("\treason_code: %d\n", BUF_GET_BE16(p->code));
	}

	if (tv[2][0]) {
		struct tlv_assoc_sta_traffic_stats *p =
			(struct tlv_assoc_sta_traffic_stats *)tv[2][0]->data;

		trace("\taddr: " MACFMT "\n", MAC2STR(p->macaddr));
		trace("\tbytes_sent: %d\n", BUF_GET_BE32(p->tx_bytes));
		trace("\tbytes_received: %d\n", BUF_GET_BE32(p->rx_bytes));
		trace("\tpackets_sent: %d\n", BUF_GET_BE32(p->tx_packets));
		trace("\tpackets_received: %d\n", BUF_GET_BE32(p->rx_packets));
		trace("\ttx_packets_err: %d\n", BUF_GET_BE32(p->tx_err_packets));
		trace("\trx_packets_err: %d\n", BUF_GET_BE32(p->tx_err_packets));
		trace("\tretransmission_cnt: %d\n", BUF_GET_BE32(p->rtx_packets));
	}

	return 0;
}

int debug_assoc_status_notification(void *cntlr, struct cmdu_buff *cmdu)
{
	uint8_t *p;
	int i, num_bss;
	int offset = 0;
	struct tlv *tv[1][16];
	struct tlv_policy assoc_policy[] = {
		[0] = { .type = MAP_TLV_ASSOCIATION_STATUS_NOTIF, .present = TLV_PRESENT_ONE }
	};

	trace("%s: ---> origin: " MACFMT "\n", __func__, MAC2STR(cmdu->origin));
	cmdu_parse_tlvs(cmdu, tv, assoc_policy, 1);

	if (!tv[0][0])
		return -1;

	p = (uint8_t *)tv[0][0]->data;
	num_bss = p[offset++];
	trace("num_bss: %d\n", num_bss);
	for (i = 0; i < num_bss; i++) {
		trace("\tbssid: " MACFMT "\n", MAC2STR(&p[offset]));
		offset += 6;
		trace("\tstatus: %d\n", p[offset++]);
	}

	return 0;
}

int debug_tunneled_message(void *cntlr, struct cmdu_buff *cmdu)
{
	struct tlv *tv[3][16] = { 0 };
	struct tlv_policy tunnel_policy[] = {
		[0] = { .type = MAP_TLV_SOURCE_INFO, .present = TLV_PRESENT_ONE },
		[1] = { .type = MAP_TLV_TUNNELED_MSG_TYPE, .present = TLV_PRESENT_ONE },
		[2] = { .type = MAP_TLV_TUNNELED, .present = TLV_PRESENT_ONE }
	};

	trace("%s: --->\n", __func__);
	trace("parsing tunnel message |" MACFMT "\n",
			MAC2STR(cmdu->origin));

	cmdu_parse_tlvs(cmdu, tv, tunnel_policy, 3);

	if (tv[0][0]) {
		struct tlv_source_info *p =
			(struct tlv_source_info *) tv[0][0]->data;

		trace("\tmac: " MACFMT "\n", MAC2STR(p->macaddr));
	}

	if (tv[1][0]) {
		struct tlv_tunnel_msg_type *p =
			(struct tlv_tunnel_msg_type *) tv[1][0]->data;

		trace("\ttunnel_protocol_type: %d\n", p->type);
	}

	if (tv[2][0]) {
		struct tlv *t = (struct tlv *)tv[2][0];
		char *framestr = NULL;
		uint16_t frame_len;
		struct tlv_tunneled *p =
			(struct tlv_tunneled *) tv[2][0]->data;

		frame_len = BUF_GET_BE16(t->len);
		trace("\tlen: %d\n", frame_len);
		if (frame_len > 0) {
			framestr = calloc((2 * frame_len) + 1,
					sizeof(char));
		}

		if (framestr) {
			btostr(p->frame, frame_len, framestr);
			trace("\tframe_body: %s\n", framestr);
			free(framestr);
		}
	}

	return 0;
}

int debug_backhaul_sta_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	uint8_t *tv_data;
	struct tlv *tv[1][16];
	struct tlv_policy d_policy[] = {
		[0] = { .type = MAP_TLV_BACKHAUL_STA_RADIO_CAPABILITY, .present = TLV_PRESENT_NUM }
	};
	int num = 0;

	cmdu_parse_tlvs(cmdu, tv, d_policy, 1);

	while (tv[0][num]) {
		if (!tv[0][num]) {
			dbg("No TLV_BACKHAUL_STA_RADIO_CAPABILITY received!\n");
			return -1;
		}
		if (tv[0][num]->type != MAP_TLV_BACKHAUL_STA_RADIO_CAPABILITY) {
			dbg("Wrong received TLV type!\n");
			return -1;
		}
		tv_data = (uint8_t *)tv[0][num]->data;
		struct tlv_bsta_radio_cap *p = (struct tlv_bsta_radio_cap *)tv_data;

		trace("\nTLV type: MAP_TLV_BACKHAUL_STA_RADIO_CAPABILITY\n");
		trace("\tradio: " MACFMT "\n", MAC2STR(p->radio));
		trace("\tmacaddr_included: %d\n", p->macaddr_included);
		if (p->macaddr_included)
			trace("\tmacaddr: " MACFMT "\n", MAC2STR((uint8_t *)p->macaddr));
		num++;
	}
	return 0;
}


int debug_failed_connection_msg(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}
