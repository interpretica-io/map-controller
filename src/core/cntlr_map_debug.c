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
#include <map22.h>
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
	trace("parsing topology response |" MACFMT "|CMDU: %s\n",
			MAC2STR(cmdu->origin),
			map_stringify_cmdu_type(cmdu_get_type(cmdu)));

	if (tv[0][0]) {
		int i;
		uint8_t *tlv = (uint8_t *) tv[0][0]->data;

		trace("TLV: %s\n", map_stringify_tlv_type(tv[0][0]->type));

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

		trace("TLV: %s\n", map_stringify_tlv_type(tv[1][0]->type));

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
				offset += ssidlen;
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

		trace("TLV: %s\n", map_stringify_tlv_type(tv[2][0]->type));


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

		trace("TLV: %s\n", map_stringify_tlv_type(tv[3][0]->type));
		trace("\tprofile: %d\n", tlv->profile);
	}

	dbg("%s %d\n", __func__, __LINE__);

	return 0;
//	uint8_t *tlv;
//	int i, j, k;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing topology response |" MACFMT "|CMDU: %s\n",
//			MAC2STR(cmdu->origin),
//			map_stringify_cmdu_type(cmdu->message_type));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *)cmdu->tlvs[i];
//		trace("TLV: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case TLV_TYPE_DEVICE_INFORMATION_TYPE:
//			{
//				struct tlv_device_info *p =
//					(struct tlv_device_info *)tlv;
//
//				trace("\tal_mac_address: " MACFMT "\n",
//				      MAC2STR(p->al_mac_address));
//				trace("\tlocal_interfaces_nr: %d\n",
//				      p->local_interfaces_nr);
//				for (j = 0; j < p->local_interfaces_nr; j++) {
//					trace("\t\tmac_address: " MACFMT "\n",
//					      MAC2STR(p->local_interfaces[j].mac_address));
//					trace("\t\tmedia_type: 0x%04hx\n",
//					      p->local_interfaces[j].media_type);
//					trace("\t\tmedia_specific_data_size: %d\n",
//					      p->local_interfaces[j].media_specific_data_size);
//					if ((p->local_interfaces[j].media_type & 0xff00) == 0x0100) {
//						/* IEEE 802.11 devices */
//						trace("\t\tnetwork_membership: " MACFMT "\n",
//						      MAC2STR(p->local_interfaces[j].media_specific_data.ieee80211.network_membership));
//						trace("\t\trole: ");
//						print_bits(p->local_interfaces[j].media_specific_data.ieee80211.role,
//							   4, 4);
//						trace("\t\tap_channel_band: 0x%02hx\n",
//						      p->local_interfaces[j].media_specific_data.ieee80211.ap_channel_band);
//						trace("\t\tap_ch_freq_1: 0x%02hx\n",
//						      p->local_interfaces[j].media_specific_data.ieee80211.ap_ch_freq_1);
//						trace("\t\tap_ch_freq_2: 0x%02hx\n",
//						      p->local_interfaces[j].media_specific_data.ieee80211.ap_ch_freq_2);
//					}
//				}
//				break;
//			}
//		case TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES:
//			{
//				struct tlv_device_bridge_cap *p =
//					(struct tlv_device_bridge_cap *)tlv;
//
//				trace("\tbridging_tuples_nr: %d\n",
//				      p->bridging_tuples_nr);
//				for (j = 0; j < p->bridging_tuples_nr; j++) {
//					trace("\t\tbridging_tuple_macs_nr: %d\n",
//					      p->bridging_tuples[j].bridging_tuple_macs_nr);
//					for (k = 0; k < p->bridging_tuples[j].bridging_tuple_macs_nr; k++) {
//						trace("\t\t\tmac_address: " MACFMT "\n",
//						      MAC2STR(p->bridging_tuples[j].bridging_tuple_macs[k].mac_address));
//					}
//				}
//				break;
//			}
//		case TLV_TYPE_NON_1905_NEIGHBOR_DEVICE_LIST:
//			{
//				struct tlv_non1905_neighbor *p =
//					(struct tlv_non1905_neighbor *)tlv;
//
//				trace("\tlocal_mac_address: " MACFMT "\n",
//				      MAC2STR(p->local_mac_address));
//				trace("\tnon_1905_neighbors_nr: %d\n",
//				      p->non_1905_neighbors_nr);
//				for (j = 0; j < p->non_1905_neighbors_nr; j++) {
//					trace("\t\tmac_address: " MACFMT "\n",
//					      MAC2STR(p->non_1905_neighbors[j].mac_address));
//				}
//				break;
//			}
//		case TLV_TYPE_NEIGHBOR_DEVICE_LIST:
//			{
//				struct tlv_neighbor_device *p =
//					(struct tlv_neighbor_device *)tlv;
//
//				trace("\tlocal_mac_address: " MACFMT "\n",
//				      MAC2STR(p->local_mac_address));
//				trace("\tneighbors_nr: %d\n",
//				      p->neighbors_nr);
//				for (j = 0; j < p->neighbors_nr; j++) {
//					trace("\t\tmac_address: " MACFMT "\n",
//					      MAC2STR(p->neighbors[j].mac_address));
//					trace("\t\tbridge_flag: %s\n",
//					      (p->neighbors[j].bridge_flag ? "true" : "false"));
//				}
//				break;
//			}
//		case MAP_TLV_SUPPORTED_SERVICE:
//			{
//				struct tlv_supp_service *p =
//					(struct tlv_supp_service *)tlv;
//
//				trace("\tsupported_services_list: %d\n",
//				      p->supported_services_list);
//				for (j = 0; j < p->supported_services_list; j++) {
//					trace("\t\tservice: %s\n",
//					      (p->supported_services[j].service ?
//					       "Multi-AP Agent" : "Multi-AP Controller"));
//				}
//				break;
//			}
//		case MAP_TLV_AP_OPERATIONAL_BSS:
//			{
//				struct tlv_ap_oper_bss *p =
//					(struct tlv_ap_oper_bss *)tlv;
//
//				trace("\tradios_nr: %d\n", p->radios_nr);
//				for (j = 0; j < p->radios_nr; j++) {
//					trace("\t\tradio_id: " MACFMT "\n",
//					      MAC2STR(p->radio[j].radio_id));
//					trace("\t\tbss_nr: %d\n",
//					      p->radio[j].bss_nr);
//					for (k = 0; k < p->radio[j].bss_nr; k++) {
//						trace("\t\t\tbssid: " MACFMT "\n",
//						      MAC2STR(p->radio[j].bss[k].bssid));
//						trace("\t\t\tssid_len: %d\n",
//						      p->radio[j].bss[k].ssid_len);
//						trace("\t\t\tssid: %.*s\n",
//						      p->radio[j].bss[k].ssid_len,
//						      p->radio[j].bss[k].ssid);
//					}
//				}
//				break;
//			}
//		case MAP_TLV_ASSOCIATED_CLIENTS:
//			{
//				struct tlv_assoc_client *p =
//					(struct tlv_assoc_client *)tlv;
//
//				trace("\tbss_nr: %d\n", p->bss_nr);
//				for (j = 0; j < p->bss_nr; j++) {
//					trace("\t\tbssid: " MACFMT "\n",
//					      MAC2STR(p->bss[j].bssid));
//					trace("\t\tassoc_clients_nr: %d\n",
//					      p->bss[j].assoc_clients_nr);
//					for (k = 0; k < p->bss[j].assoc_clients_nr; k++) {
//						trace("\t\t\tclient_addr: " MACFMT "\n",
//						      MAC2STR(p->bss[j].clients[k].client_addr));
//						trace("\t\t\tuptime: 0x%04x\n",
//						      p->bss[j].clients[k].uptime);
//					}
//				}
//				break;
//			}
//		case MAP_TLV_MULTIAP_PROFILE:
//			{
//				struct tlv_map_profile *p =
//					(struct tlv_map_profile *)tlv;
//
//				trace("\tprofile: 0x%02hx\n", p->profile);
//				break;
//			}
//		default:
//			{
//				trace("unknown TLV\n");
//				break;
//			}
//		}
//		trace("\n");
//	}
//	return 0;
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
	return 0;
//	int i, j;
//	uint8_t *tlv;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing ap metric response |" MACFMT "|CMDU: %s\n",
//			MAC2STR(cmdu->origin),
//			map_stringify_cmdu_type(cmdu->message_type));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *)cmdu->tlvs[i];
//		trace("TLV: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_RADIO_METRICS:
//			{
//				struct tlv_radio_metrics *p =
//					(struct tlv_radio_metrics *)tlv;
//
//				trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
//				trace("\tnoise: %d\n", p->noise);
//				trace("\ttransmit: %d\n", p->transmit);
//				trace("\treceive_self: %d\n", p->receive_self);
//				trace("\treceive_other: %d\n", p->receive_other);
//				break;
//			}
//		case MAP_TLV_AP_METRICS:
//			{
//				size_t out_len;
//				unsigned char est_str[16];
//				struct tlv_ap_metrics *p = (struct tlv_ap_metrics *)tlv;
//
//				trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
//				trace("\tchannel_utilization: %d\n",
//						p->channel_utilization);
//				trace("\ttotal_assoc_stas: %d\n",
//						p->total_assoc_stas);
//				trace("\tis_ac_be: %d\n", p->is_ac_be);
//				trace("\tis_ac_bk: %d\n", p->is_ac_bk);
//				trace("\tis_ac_vo: %d\n", p->is_ac_vo);
//				trace("\tis_ac_vi: %d\n", p->is_ac_vi);
//				if (p->is_ac_be) {
//					out_len = sizeof(est_str);
//					memset(est_str, 0, sizeof(est_str));
//					base64_encode(p->service_param_info_be, 3, est_str, &out_len);
//					trace("\tservice_param_info_be:%s\n", (char *)est_str);
//				}
//				if (p->is_ac_bk) {
//					out_len = sizeof(est_str);
//					memset(est_str, 0, sizeof(est_str));
//					base64_encode(p->service_param_info_bk, 3, est_str, &out_len);
//					trace("\tservice_param_info_bk:%s\n", (char *)est_str);
//				}
//				if (p->is_ac_vo) {
//					out_len = sizeof(est_str);
//					memset(est_str, 0, sizeof(est_str));
//					base64_encode(p->service_param_info_vo, 3, est_str, &out_len);
//					trace("\tservice_param_info_vo:%s\n", (char *)est_str);
//				}
//				if (p->is_ac_vi) {
//					out_len = sizeof(est_str);
//					memset(est_str, 0, sizeof(est_str));
//					base64_encode(p->service_param_info_vi, 3, est_str, &out_len);
//					trace("\tservice_param_info_vi:%s\n", (char *)est_str);
//				}
//				break;
//			}
//		case MAP_TLV_AP_EXTENDED_METRICS:
//			{
//				struct tlv_ap_ext_metrics *p = (struct tlv_ap_ext_metrics *)tlv;
//
//				trace("\tbssid: " MACFMT "\n", MAC2STR(p->bssid));
//				trace("\tuni_bytes_sent: %lu\n", p->uni_bytes_sent);
//				trace("\tuni_bytes_recv: %lu\n", p->uni_bytes_recv);
//				trace("\tmulti_bytes_sent: %lu\n", p->multi_bytes_sent);
//				trace("\tmulti_bytes_recv: %lu\n", p->multi_bytes_recv);
//				trace("\tbro_bytes_sent: %lu\n", p->bro_bytes_sent);
//				trace("\tbro_bytes_recv: %lu\n", p->bro_bytes_recv);
//				break;
//			}
//		case MAP_TLV_ASSOCIATED_STA_TRAFFIC_STATS:
//			{
//				struct tlv_assoc_sta_traffic_stats *p =
//					(struct tlv_assoc_sta_traffic_stats *)tlv;
//
//				trace("\tsta: " MACFMT "\n", MAC2STR(p->addr));
//				trace("\tbytes_sent: %lu\n", p->bytes_sent);
//				trace("\tbytes_received: %lu", p->bytes_received);
//				trace("\tpackets_sent: %lu\n", p->packets_sent);
//				trace("\tpackets_received: %lu\n", p->packets_received);
//				trace("\ttx_packets_err: %lu\n", p->tx_packets_err);
//				trace("\trx_packets_err: %lu\n", p->rx_packets_err);
//				trace("\tretransmission_cnt: %lu\n", p->retransmission_cnt);
//				break;
//			}
//		case MAP_TLV_ASSOCIATED_STA_LINK_METRICS:
//			{
//				struct tlv_assoc_sta_link_metrics *p =
//					(struct tlv_assoc_sta_link_metrics *)tlv;
//
//				trace("\tsta: " MACFMT "\n", MAC2STR(p->addr));
//				trace("\tbssid_nr: %d\n", p->bssid_nr);
//				for (j = 0; j < p->bssid_nr; j++) {
//					trace("\t\tbssid: " MACFMT "\n",
//							MAC2STR(p->sta_link_metrics_bssid[j].bssid));
//					trace("\t\ttime_delta: %lu\n",
//							p->sta_link_metrics_bssid[j].time_delta);
//					trace("\t\tdl_mac_data_rate: %lu\n",
//							p->sta_link_metrics_bssid[j].dl_mac_data_rate);
//					trace("\t\tul_mac_data_rate: %lu\n",
//							p->sta_link_metrics_bssid[j].ul_mac_data_rate);
//					trace("\t\tul_rcpi: %d\n",
//							p->sta_link_metrics_bssid[j].ul_rcpi);
//				}
//				break;
//			}
//		case MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS:
//			{
//				struct tlv_assoc_sta_ext_link_metric *p =
//					(struct tlv_assoc_sta_ext_link_metric *)tlv;
//
//				trace("\tsta: " MACFMT "\n", MAC2STR(p->mac));
//				trace("\tnbr_bssid: %d\n", p->nbr_bssid);
//				for (j = 0; j < p->nbr_bssid; j++) {
//					trace("\t\tbssid: " MACFMT "\n",
//							MAC2STR(p->data[j].bssid));
//					trace("\t\tlast_data_dwn_rate: %lu\n",
//							p->data[j].last_data_dwn_rate);
//					trace("\t\tlast_data_up_rate: %lu\n",
//							p->data[j].last_data_up_rate);
//					trace("\t\tuti_recv: %lu\n",
//							p->data[j].uti_recv);
//					trace("\t\tuti_transmit: %lu\n",
//							p->data[j].uti_transmit);
//				}
//				break;
//			}
//		default:
//			{
//				trace("unknown TLV\n");
//				break;
//			}
//		}
//	}
//	return 0;
}

int debug_sta_link_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	int i, j;
//	uint8_t *tlv;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing sta link metric response |" MACFMT "|CMDU: %s\n",
//			MAC2STR(cmdu->origin),
//			map_stringify_cmdu_type(cmdu->message_type));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *)cmdu->tlvs[i];
//		trace("TLV: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_ASSOCIATED_STA_LINK_METRICS:
//			{
//				struct tlv_assoc_sta_link_metrics *p =
//					(struct tlv_assoc_sta_link_metrics *)tlv;
//
//				trace("\tsta: " MACFMT "\n", MAC2STR(p->addr));
//				trace("\tbssid_nr: %d\n", p->bssid_nr);
//				for (j = 0; j < p->bssid_nr; j++) {
//					trace("\t\tbssid: " MACFMT "\n",
//							MAC2STR(p->sta_link_metrics_bssid[j].bssid));
//					trace("\t\ttime_delta: %lu\n",
//							p->sta_link_metrics_bssid[j].time_delta);
//					trace("\t\tdl_mac_data_rate: %lu\n",
//							p->sta_link_metrics_bssid[j].dl_mac_data_rate);
//					trace("\t\tul_mac_data_rate: %lu\n",
//							p->sta_link_metrics_bssid[j].ul_mac_data_rate);
//					trace("\t\tul_rcpi: %d\n",
//							p->sta_link_metrics_bssid[j].ul_rcpi);
//				}
//				break;
//			}
//		case MAP_TLV_ASSOCIATED_STA_EXT_LINK_METRICS:
//			{
//				struct tlv_assoc_sta_ext_link_metric *p =
//					(struct tlv_assoc_sta_ext_link_metric *)tlv;
//
//				trace("\tsta: " MACFMT "\n", MAC2STR(p->mac));
//				trace("\tnbr_bssid: %d\n", p->nbr_bssid);
//				for (j = 0; j < p->nbr_bssid; j++) {
//					trace("\t\tbssid: " MACFMT "\n",
//							MAC2STR(p->data[j].bssid));
//					trace("\t\tlast_data_dwn_rate: %lu\n",
//							p->data[j].last_data_dwn_rate);
//					trace("\t\tlast_data_up_rate: %lu\n",
//							p->data[j].last_data_up_rate);
//					trace("\t\tuti_recv: %lu\n",
//							p->data[j].uti_recv);
//					trace("\t\tuti_transmit: %lu\n",
//							p->data[j].uti_transmit);
//				}
//				break;
//			}
//		case MAP_TLV_ERROR_CODE:
//			{
//				struct tlv_error_code *p =
//					(struct tlv_error_code *)tlv;
//
//				trace("\treason_code: %d\n", p->reason_code);
//				trace("\taddr: " MACFMT "\n", MAC2STR(p->addr));
//				break;
//			}
//		default:
//			{
//				trace("unknown TLV\n");
//				break;
//			}
//		}
//	}
//
//	return 0;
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
	trace("%s: --->\n", __func__);
	return 0;
//	trace("parsing channel scan report of |%s:" MACFMT "|\n", cmdu->intf_name,
//		MAC2STR(cmdu->origin));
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
	return 0;
//	uint8_t *tlv = NULL;
//	int i;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_STA_MAC_ADDRESS:
//		{
//			struct tlv_sta_mac *p =
//					(struct tlv_sta_mac *)tlv;
//			trace("\taddr: " MACFMT "\n", MAC2STR(p->addr));
//			break;
//		}
//		case MAP_TLV_REASON_CODE:
//		{
//			struct tlv_reason_code *p2 =
//					(struct tlv_reason_code *)tlv;
//			trace("\treason_code: %d\n", p2->reason_code);
//			break;
//		}
//		case MAP_TLV_ASSOCIATED_STA_TRAFFIC_STATS:
//		{
//			struct tlv_assoc_sta_traffic_stats *p1 =
//					(struct tlv_assoc_sta_traffic_stats *)tlv;
//			trace("\taddr: " MACFMT "\n", MAC2STR(p1->addr));
//			trace("\tbytes_sent: %d\n", p1->bytes_sent);
//			trace("\tbytes_received: %d\n", p1->bytes_received);
//			trace("\tpackets_sent: %d\n", p1->packets_sent);
//			trace("\tpackets_received: %d\n", p1->packets_received);
//			trace("\ttx_packets_err: %d\n", p1->tx_packets_err);
//			trace("\trx_packets_err: %d\n", p1->rx_packets_err);
//			trace("\tretransmission_cnt: %d\n", p1->retransmission_cnt);
//			break;
//		}
//		default:
//			fprintf(stdout, "unknown TLV in CMDU:|%s|", map_stringify_cmdu_type(cmdu->message_type));
//			break;
//		}
//		trace("\n");
//	}
//	return 0;
}

int debug_assoc_status_notification(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int debug_tunneled_message(void *cntlr, struct cmdu_buff *cmdu)
{
	return 0;
//	int i;
//	uint8_t *tlv;
//
//	trace("%s: --->\n", __func__);
//	trace("parsing tunnel message |" MACFMT "|CMDU: %s\n",
//			MAC2STR(cmdu->origin),
//			map_stringify_cmdu_type(cmdu->message_type));
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *)cmdu->tlvs[i];
//		trace("TLV: %s\n", map_stringify_tlv_type(*tlv));
//		switch (*tlv) {
//		case MAP_TLV_SOURCE_INFO:
//			{
//				struct tlv_source_info *p =
//					(struct tlv_source_info *)tlv;
//
//				trace("\tmac: " MACFMT "\n", MAC2STR(p->mac));
//				break;
//			}
//		case MAP_TLV_TUNNELED_MSG_TYPE:
//			{
//				struct tlv_tunnel_msg_type *p =
//					(struct tlv_tunnel_msg_type *)tlv;
//
//				trace("\ttunnel_protocol_type: %d\n",
//						p->tunnel_protocol_type);
//				break;
//			}
//		case MAP_TLV_TUNNELED:
//			{
//				char *framestr = NULL;
//				int frame_len;
//				struct tlv_tunneled *p = (struct tlv_tunneled *)tlv;
//
//				trace("\ttlv_len: %d\n", p->tlv_len);
//				if (p->tlv_len > 0) {
//					frame_len = (2 * p->tlv_len) + 1;
//					framestr = calloc(frame_len, sizeof(char));
//				}
//
//				if (framestr) {
//					btostr(p->frame_body, p->tlv_len, framestr);
//					trace("\tframe_body: %s\n", framestr);
//					free(framestr);
//				}
//				break;
//			}
//		default:
//			{
//				trace("unknown TLV\n");
//				break;
//			}
//		}
//	}
//
//	return 0;
}

int debug_backhaul_sta_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
//	uint8_t *tlv;
//	int i = 0;
//
//	for (i = 0; i < cmdu->num_tlvs; i++) {
//		tlv = (uint8_t *) cmdu->tlvs[i];
//		trace("\nCMDU type: %s\n", map_stringify_tlv_type(*tlv));
//		struct tlv_backhaul_sta_radio_cap *p =
//				(struct tlv_backhaul_sta_radio_cap *)tlv;
//		trace("\tradio_id: " MACFMT "\n", MAC2STR(p->radio_id));
//		trace("\tmac_include: %d\n", p->mac_include);
//		if (p->mac_include)
//			trace("\tmac: " MACFMT "\n", MAC2STR(p->mac));
//	}
//	return 0;
}


int debug_failed_connection_msg(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}
