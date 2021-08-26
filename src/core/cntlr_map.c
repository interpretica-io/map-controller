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

#include <timer_impl.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <map2.h>
#include <map_module.h>

//#include "map_module.h"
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
#include "cntlr_cmdu_generator.h"
#include "cntlr_tlv_generator.h"

int verbose;
typedef int (*map_cmdu_handler_t)(void *cntlr, struct cmdu_buff *cmdu);

struct map_cmdu_calltable_t {
	map_cmdu_handler_t handle;
	map_cmdu_handler_t debug;
};

int handle_topology_notification(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_topology_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

void send_cmdu_cb(struct ubus_request *req, int type, struct blob_attr *msg)
{
	struct json_object *jobj = NULL;
	struct json_object *tmp;
	uint16_t *mid;
	char *str;

	if (!msg || !req->priv) {
		fprintf(stderr, "%s:Message received is NULL\n", __func__);
		return;
	}

	mid = (uint16_t *)req->priv;

	str = (char *)blobmsg_format_json_indent(msg, true, -1);
	if (str) {
		jobj = json_tokener_parse(str);
		free(str);
	}

	if (jobj == NULL)
		return;

	if (json_object_object_get_ex(jobj, "mid", &tmp)) {
		*mid = json_object_get_int(tmp);
		fprintf(stdout, "%s:%d cntlr map-mid:%d\n", __func__, __LINE__, *mid); // typo ||
	}

	json_object_put(jobj);
}

uint16_t send_cmdu(struct controller *a, struct cmdu_buff *cmdu)
{
	char *tlv_data = NULL;
	uint16_t tlv_data_len = 1;
	uint16_t tlv_str_len = 0;
	int copy_index;
	struct blob_buf b = { 0 };
	char dst_addr[18] = { 0 };
	uint8_t *ss = NULL;
	uint16_t msgid = 0;
	int ret = 0;
	size_t i;
	uint32_t id;

	trace("|%s:%d| Entry\n", __func__, __LINE__);

	memset(&b, 0, sizeof(struct blob_buf));
	blob_buf_init(&b, 0);

	blobmsg_add_u32(&b, "type", cmdu_get_type(cmdu));

	if (hwaddr_is_zero(cmdu->origin))
		hwaddr_ntoa("\x01\x80\xC2\x00\x00\x13", dst_addr);
	else
		hwaddr_ntoa(cmdu->origin, dst_addr);
	blobmsg_add_string(&b, "dst", dst_addr);

	blobmsg_add_u32(&b, "mid", (uint32_t)cmdu_get_mid(cmdu));

	trace("|%s:%d|cmdu:%u|egress:%s|dst:%s|mid:%u|fid:%u\n", __func__, __LINE__,
			cmdu_get_type(cmdu),
			"TODO", dst_addr, cmdu_get_mid(cmdu), cmdu_get_fid(cmdu));

	if (cmdu->datalen) {
		char *tlv_str = NULL;
		uint16_t len = 0;

		//char tlv_str[1500] = {0};
		len = (cmdu->datalen * 2) + 1;
		dbg("datalen = %d, len = %d\n", cmdu->datalen, len);
		tlv_str = (char *)calloc(len, sizeof(char));
		if (!tlv_str)
			goto out;

		btostr(cmdu->data, cmdu->datalen, tlv_str);
		tlv_str[len-1] = '\0';
		blobmsg_add_string(&b, "data", tlv_str);
		trace("|%s:%d|data:%s|\n", __func__, __LINE__, tlv_str);
		free(tlv_str);
	}

	if (ubus_lookup_id(a->ubus_ctx, "ieee1905", &id)) {
		trace("[%s:%d] not present ieee1905", __func__, __LINE__);
		goto out;
	}

	ret = ubus_invoke(a->ubus_ctx, id, "cmdu",
				b.head, send_cmdu_cb,
				&msgid,
				1000);
	if (ret) {
		trace("[%s:%d] ubus call failed for |ieee1905 send|",
					__func__, __LINE__);
		goto out;
	}

	trace("|%s:%d| msgid = %d\n", __func__, __LINE__, msgid);
	ret = msgid;
out:
	blob_buf_free(&b);

	return ret;
}

int handle_ap_autoconfig_search(void *cntlr, struct cmdu_buff *rx_cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_AL_MAC_ADDRESS_TYPE, .present = TLV_PRESENT_ONE },
		[1] = { .type = TLV_TYPE_SEARCHED_ROLE, .present = TLV_PRESENT_ONE },
		[2] = { .type = TLV_TYPE_AUTOCONFIG_FREQ_BAND, .present = TLV_PRESENT_ONE },
		[3] = { .type = MAP_TLV_SUPPORTED_SERVICE, .present = TLV_PRESENT_ONE },
		[4] = { .type = MAP_TLV_SEARCHED_SERVICE, .present = TLV_PRESENT_ONE },
		[5] = { .type = MAP_TLV_MULTIAP_PROFILE, .present = TLV_PRESENT_ONE }
	};
	struct tlv_autoconfig_band *freq;
	struct cmdu_buff *cmdu;
	uint8_t aladdr_origin[6] = {0};
	struct tlv *tv[6][16] = {0};
	int ret = 0, i;
	char freq_band[8] = {0};

	ret = cmdu_parse_tlvs(rx_cmdu, tv, a_policy, 6);

	if (!tv[0][0] || !tv[1][0] || !tv[2][0] || !tv[3][0] || !tv[4][0]
			|| !tv[5][0])
		return -1;

	memcpy(aladdr_origin, tv[0][0]->data, 6);
	if (hwaddr_is_zero(aladdr_origin)) {
		trace("%s: Discard ap-autoconfig search from aladdr = 0!\n",
			__func__);

		return -1;
	}

	if (tv[1][0]->data[0] != IEEE80211_ROLE_REGISTRAR) {
		trace("%s: Discard ap-autoconfig search for role != registrar\n",
			__func__);
		return -1;
	}

	freq = (struct tlv_autoconfig_band *)tv[2][0]->data;
	if (freq->band > IEEE80211_FREQUENCY_BAND_60_GHZ) {
		trace("%s: Discard ap-autoconfig search for invalid WiFi band\n",
			__func__);
		return -1;
	}

	if (freq->band == IEEE80211_FREQUENCY_BAND_2_4_GHZ) {
		if (!c->cfg.has_registrar_2g)
			return -1;
	} else if (freq->band == IEEE80211_FREQUENCY_BAND_5_GHZ) {
		if (!c->cfg.has_registrar_5g)
			return -1;
	} else
		return -1;

	snprintf(freq_band, sizeof(freq_band), "%s",
			(freq->band == IEEE80211_FREQUENCY_BAND_2_4_GHZ) ? "2" : "5");

	/* if supports agent, add to config */
	for (i = 1; i <= tv[3][0]->data[0]; i++) {
		char mac_str[18] = {0};

		if (!hwaddr_ntoa(aladdr_origin, mac_str))
			return -1;

		if (tv[3][0]->data[i] ==
				SUPPORTED_SERVICE_MULTIAP_AGENT) {
			ret = cntlr_config_add_agent(&c->cfg, mac_str);
			if (!ret) {
				/* add 'band' config param */
				uci_set_option("mapcontroller", "agent-policy",
						"agent_id", mac_str,
						"band", freq_band);
				cntlr_config_reload(&c->cfg);
			}
		} else if (tv[3][0]->data[i] ==
				SUPPORTED_SERVICE_MULTIAP_CONTROLLER) {
			if (!memcmp(aladdr_origin, c->almac, 6)) {
				trace("%s: Discard ap-autoconfig search"\
						" from self\n", __func__);
				return -1;
			}

			if (c->state == CNTLR_INIT) {
				trace("Disable and exit\n");
				set_value_by_string("mapcontroller",
						"controller",
						"enabled", "0",
						UCI_TYPE_STRING);
				exit(0);
			} else {
				char data[128] = {0};

				snprintf(data, sizeof(data), "{\"type\":\"error\", \"reason\":\"multiple controllers\", \"data\": {\"remote_almac\":\""MACFMT"\"}}", MAC2STR(rx_cmdu->origin));
				cntlr_notify_event(c, "wifi.controller", data);
			}
		}
		break;
	}

	/* TODO: don't answer if searched service does not include controller */

	trace("%s: sending autoconfig response for band = %d\n",
			__func__, freq->band);
	cmdu = cntlr_gen_ap_autoconfig_response(cntlr, aladdr_origin,
			freq->band,
			cmdu_get_mid(rx_cmdu));
	if (!cmdu)
		return -1;

	ret = send_cmdu(c, cmdu);

	cmdu_free(cmdu);
	return 0;
}

/* disable and quit on controller response */
int handle_ap_autoconfig_response(void *cntlr, struct cmdu_buff *rx_cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	bool has_cntlr = false;
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_SUPPORTED_ROLE, .present = TLV_PRESENT_ONE },
		[1] = { .type = MAP_TLV_SUPPORTED_SERVICE, .present = TLV_PRESENT_ONE },
		[2] = { .type = MAP_TLV_MULTIAP_PROFILE, .present = TLV_PRESENT_ONE },
		[3] = { .type = TLV_TYPE_SUPPORTED_FREQ_BAND, .present = TLV_PRESENT_ONE }
	};
	struct tlv *tv[4][16] = {0};
	int i;

	cmdu_parse_tlvs(rx_cmdu, tv, a_policy, 4);

	if (!tv[0][0] || !tv[1][0] || !tv[2][0] || !tv[3][0])
		return -1;

	/* find if supported services containts controller */
	if (tv[1][0]->data[0] > 0) {
		int i;

		for (i = 0; i < tv[1][0]->data[0]; i++) {
			if (tv[1][0]->data[(i+1)] ==
					SUPPORTED_SERVICE_MULTIAP_CONTROLLER) {
				has_cntlr = true;
				break;
			}
		}
	}
	/* if does not support controller - return */
	if (!has_cntlr) {
		dbg("autoconfig response does not support controller!\n");
		return -1;
	}

	/* discard self response */
	if (!memcmp(rx_cmdu->origin, c->almac, 6))
		return 0;

	trace("Received AP-Autoconfig Response which was not from self\n");

	if (c->state == CNTLR_INIT) {
		trace("Disable and exit\n");
		set_value_by_string("mapcontroller", "controller", "enabled", "0",
				UCI_TYPE_STRING);
		exit(0);
	} else {
		char data[128] = {0};

		snprintf(data, sizeof(data), "{\"type\":\"error\", \"reason\":\"multiple controllers\", \"data\": {\"remote_almac\":\""MACFMT"\"}}", MAC2STR(rx_cmdu->origin));
		cntlr_notify_event(c, "wifi.controller", data);
	}

	return 0;
}

int handle_ap_autoconfig_wsc(void *cntlr, struct cmdu_buff *rx_cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	struct agent_policy *a, *found = NULL;
	struct tlv_policy a_policy[] = {
		[0] = { .type = MAP_TLV_AP_RADIO_BASIC_CAPABILITIES, .present = TLV_PRESENT_ONE },
		[1] = { .type = MAP_TLV_PROFILE2_AP_CAPABILITY, .present = TLV_PRESENT_ONE },
		[2] = { .type = MAP_TLV_AP_RADIO_ADV_CAPABILITY, .present = TLV_PRESENT_ONE },
		[3] = { .type = TLV_TYPE_WSC, .present = TLV_PRESENT_ONE }
	};
	struct cmdu_buff *cmdu;
	struct tlv *tv[4][16] = {0};
	bool agent_found;
	int ret = 0;

	ret = cmdu_parse_tlvs(rx_cmdu, tv, a_policy, 4);

	if (!tv[0][0] || !tv[1][0] || !tv[2][0] || !tv[3][0])
		return -1;

	list_for_each_entry(a, &c->cfg.policylist, list) {
		if (!memcmp(rx_cmdu->origin, a->agent_id, 6)) {
			agent_found = true;
			break;
		}
	}
	if (!agent_found)
		return -1;

	trace("%s: prepare autoconfig wsc response\n", __func__);
	cmdu = cntlr_gen_ap_autoconfig_wsc(cntlr, a, rx_cmdu, tv[1][0], tv[3][0],
		cmdu_get_mid(rx_cmdu));
	if (!cmdu)
		return -1;

	ret = send_cmdu(c, cmdu);
	cmdu_free(cmdu);
	return 0;
out:
	cmdu_free(cmdu);
	return -1;
}


int handle_1905_ack(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);

	return 0;
}

int handle_ap_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
//	trace("parsing AP capabilities of |%s:" MACFMT "|\n",
//			cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}


int handle_channel_pref_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_channel_sel_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_oper_channel_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
//	trace("parsing AP capabilities of |%s:" MACFMT "|\n",
//			cmdu->intf_name, MAC2STR(cmdu->origin));
	return 0;
}

int handle_ap_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_link_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_unassoc_sta_link_metrics_response(void *cntlr,
		struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int cntlr_send_1905_acknowledge(void *cntlr,
	struct cmdu_buff *rx_cmdu,
	struct sta_error_response *sta_resp, uint32_t sta_count)
{
	struct cmdu_buff *response;
	struct controller *c = (struct controller *) cntlr;

	trace("%s: --->\n", __func__);

	response = cntlr_gen_cmdu_1905_ack(c, rx_cmdu, sta_resp, sta_count);
	if (!response)
		return -1;

	send_cmdu(c, response);
	cmdu_free(response);

	return 0;
}

int handle_beacon_metrics_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	struct controller *c = (struct controller *) cntlr;
	struct tlv_policy a_policy[] = {
		[0] = { .type = MAP_TLV_BEACON_METRICS_RESPONSE,
				.present = TLV_PRESENT_ONE },
	};
	struct tlv_beacon_metrics_resp *resp;
	struct tlv *tv[1][16] = {0};
	char ev[1200] = {0};
	uint8_t *ppos;
	int i = 0;
	int ret = 0;

	if (!cntlr || !cmdu)
		return -1;

	/* If a Multi-AP Controller receives a Beacon Metrics Response message,
	 * then it shall respond within one second with a 1905 Ack message.
	 */
	cntlr_send_1905_acknowledge(cntlr, cmdu, NULL, 0);

	ret = cmdu_parse_tlvs(cmdu, tv, a_policy, 1);

	if (ret || !tv[0][0])
		return -1;

	resp = (struct tlv_beacon_metrics_resp *) tv[0][0]->data;

	const char *fmt =
			"{\"sta_macaddr\":\""MACFMT"\"" \
			",\"num_element\":%u" \
			",\"element\":%u" \
			",\"op_class\":%u" \
			",\"channel\":%u" \
			/*",\"phy_type\":%u" \*/
			",\"rcpi\":%u" \
			",\"rsni\":%u" \
			",\"bssid\":\""MACFMT"\"}";

	ppos = resp->element;

	while (i < resp->num_element) {
		struct bcn_meas_element {
			uint8_t tag_number;
			uint8_t tag_length;
			uint8_t meas_token;
			uint8_t meas_report_mode;
			uint8_t meas_report_type;
			uint8_t op_class;
			uint8_t channel;
			uint8_t start_time[8];
			uint8_t duration[2];
			uint8_t frame_info;
			uint8_t rcpi;
			uint8_t rsni;
			uint8_t bssid[6];
			uint8_t antena_id;
			uint8_t tsf[4];
			uint8_t frame[];
		} *elem;

		elem = (struct bcn_meas_element *) ppos;

		if (elem->tag_number != 0x27) {
			trace("|%s:%d| received beacon report with" \
				"unexpected data\n", __func__, __LINE__);
			return -1;
		}

		sprintf(ev, fmt,
			MAC2STR(resp->sta_macaddr),
			resp->num_element,
			i,
			elem->op_class,
			elem->channel,
			/*elem->frame_info,*/
			elem->rcpi,
			elem->rsni,
			MAC2STR(elem->bssid));

		dbg("%s: %s\n", __func__, ev);
		cntlr_notify_event(c, "map.controller", ev);

		/* Move to the next measurement report */
		ppos = ppos + elem->tag_length + 2;
		i++;
	}

	return ret;
}

int handle_sta_steer_btm_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_sta_steer_complete(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

static int cntlr_hld_event(struct controller *c, uint8_t proto, uint8_t *data,
			int data_len)
{
	const int len = data_len*2 + 128;
	char *str;
	int idx;

	str = calloc(len, sizeof(char));
	if (!str)
		return -1;

	idx = snprintf(str, len, "{\"protocol\":%d,\"data\":\"", proto);
	btostr(data, data_len, str + idx);
	idx += data_len*2;
	snprintf(str + idx, len - idx, "\"}");

	cntlr_notify_event(c, "map.controller.higher_layer_data", str);

	free(str);

	return 0;
}

int handle_hld_message(void *cntlr, struct cmdu_buff *rx_cmdu)
{
	struct controller *c = (struct controller *) cntlr;
	struct tlv *t;
	uint8_t proto;
	uint8_t *data;
	int data_len;
	int ret;

	trace("%s: --->\n", __func__);

	t = cmdu_peek_tlv(rx_cmdu, MAP_TLV_HIGHER_LAYER_DATA);
	if (!t) {
		dbg("%s: higher layer data TLV not found\n", __func__);
		return -1;
	}

	data_len = tlv_length(t) - 1;
	proto = t->data[0];
	data = t->data + 1;

	dbg("%s TLV received proto %u data_len %u!!\n", __func__, proto, data_len);

	ret = cntlr_hld_event(c, proto, data, data_len);
	if (ret == 0)
		cntlr_send_1905_acknowledge(c, rx_cmdu, NULL, 0);

	return ret;
}

int handle_backhaul_sta_steer_response(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_channel_scan_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	trace("parsing channel scan report of |" MACFMT "|\n", MAC2STR(cmdu->origin));
	int i, num = 256;
	int offset = 0;
	uint8_t time_len;
	uint16_t num_neightbor;
	uint8_t ssid_len;
	uint8_t bw_len;
	uint8_t *tv_data;
	struct tlv *tv_tsp[1][16];
	struct tlv *tv_scan[256];
	struct tlv_policy d_policy_tsp[] = {
		[0] = {
			.type = MAP_TLV_TIMESTAMP,
			.present = TLV_PRESENT_ONE
		}
	};

	struct tlv_policy d_policy_scan[] = {
		[0] = {
			.type = MAP_TLV_CHANNEL_SCAN_RES,
			.present = TLV_PRESENT_MORE
		}
	};

	cmdu_parse_tlvs(cmdu, tv_tsp, d_policy_tsp, 1);
	cmdu_parse_tlv_single(cmdu, tv_scan, d_policy_scan, &num);

	if (!tv_tsp[0][0]) {
		dbg("No TIMESTAMP_TLV received!\n");
		return -1;
	}

	if (!tv_scan[0]) {
		dbg("No RESULT_TLV received!\n");
		return -1;
	}
	if (tv_tsp[0][0]->type != MAP_TLV_TIMESTAMP) {
		dbg("Wrong received TLV type!\n");
		return -1;
	}

	trace("\nTLV type: MAP_TLV_TIMESTAMP\n");
	tv_data = (uint8_t *)tv_tsp[0][0]->data;
	struct tlv_timestamp *p = (struct tlv_timestamp *)tv_data;

	char timestamp[32] = {0};
	trace("\tlen: %d\n", p->len);
	strncpy(timestamp, (char *)p->timestamp, p->len);
	trace("\ttimestamp: %s\n", timestamp);
	trace("\n");

	for (i = 0; i < num; i++) {
		if (tv_scan[i]->type != MAP_TLV_CHANNEL_SCAN_RES) {
			dbg("Wrong received TLV type!\n");
			return -1;
		}
		trace("\nTLV type: MAP_TLV_CHANNEL_SCAN_RES\n");
		tv_data = (uint8_t *)tv_scan[i]->data;
		struct tlv_channel_scan_result *p1 = (struct tlv_channel_scan_result *)tv_data;

		trace("\tradio: " MACFMT "\n", MAC2STR(p1->radio));
		trace("\topclass: %d\n", p1->opclass);
		trace("\tchannel: %d\n", p1->channel);
		trace("\tstatus: 0x%02x\n", p1->status);

		offset = sizeof(*p1);
		if (p1->status == 0x00) {
			time_len = tv_data[offset++];
			trace("\tlen: %d\n", time_len - 1);
			trace("\ttimestamp: ");
			for (int i = 0; i < time_len; i++)
				trace("%c", tv_data[offset++]);
			trace("\n");
			// offset += time_len;

			trace("\tutilization: %d\n", tv_data[offset++]);
			trace("\tnoise: %d\n", tv_data[offset++]);
			num_neightbor = BUF_GET_BE16(tv_data[offset]);
			trace("\tnum_neighbor: %d\n", num_neightbor);
			offset += 2;
			for (int j = 0; j < num_neightbor; j++) {
				trace("\n\t\tbssid: " MACFMT "\n", MAC2STR(&tv_data[offset]));
				offset += 6;
				ssid_len = tv_data[offset++];
				trace("\t\tlen: %d\n", ssid_len);
				char ssidstr[33] = {0};
				strncpy(ssidstr, (char *)&tv_data[offset], ssid_len);
				trace("\t\tssid: %s\n", ssidstr);
				offset += ssid_len;
				trace("\t\trcpi: %d\n", (int)tv_data[offset++]);
				bw_len = tv_data[offset++];
				trace("\t\tlen: %d\n", bw_len);
				trace("\t\tbwstr: %d\n", atoi(&tv_data[offset]));
				offset += bw_len;
				trace("\t\tinfo: %d\n", tv_data[offset++]);
				trace("\t\tch_util: %d\n", tv_data[offset++]);
				trace("\t\tsta_count: %d\n", tv_data[offset++]);
				offset++; /* sta_count is 2 byte*/
			}
		}
		trace("\n");
	}

	return 0;
}

int handle_sta_disassoc_stats(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_assoc_status_notification(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_tunneled_message(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}

int handle_backhaul_sta_caps_report(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}


int handle_failed_connection_msg(void *cntlr, struct cmdu_buff *cmdu)
{
	trace("%s: --->\n", __func__);
	return 0;
}


//#define CMDU_TYPE_1905_START	0x0001
//#define CMDU_TYPE_1905_END	0x0009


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
	[0x18] = {
		.handle = handle_hld_message,
		.debug = debug_hld_message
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
		char *rxif, uint8_t *src, uint8_t *origin, uint8_t *tlvs, int len)
{
	struct controller *c = (struct controller *)module;
	const struct map_cmdu_calltable_t *f;
	struct cmdu_buff *cmdu = NULL;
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

	cmdu = cmdu_alloc_custom(cmdutype, &mid, rxif, src, tlvs, len);
	if (!cmdu) {
		dbg("%s: cmdu_alloc_custom() failed!\n", __func__);
		return -1;
	}
	memcpy(cmdu->origin, origin, 6);
	dbg("%s: cmdu_alloc_custom() succeeded! cmdu->cdata->hdr.mid %u\n", __func__, cmdu_get_mid(cmdu));

	if (f[idx].handle)
		ret = f[idx].handle(c, cmdu);

	if (f[idx].debug)
		ret = f[idx].debug(c, cmdu);

	//TODO: check ret

	cmdu_free(cmdu);
	return ret;
}
