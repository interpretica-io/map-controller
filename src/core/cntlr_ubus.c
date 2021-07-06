/*
 * cntlr_ubus.c - provides map controller management object
 *
 * Copyright (C) 2019 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#include <stdio.h>
#include <netinet/in.h>
#include <arpa/inet.h>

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
#include <map22.h>
#include <map_module22.h>

#include "utils.h"
#include "debug.h"
#include "config.h"
#include "cntlr.h"
#include "hlist.h"
#include "allsta.h"
#include "cntlr_ubus.h"
#include "cntlr_tlv_generator.h"

//#include "map_module.h"
#include "cntlr_tlv_generator.h"
#include "cntlr_cmdu_generator.h"

#define MULTICAST_ADDR_STR "01:80:c2:00:00:13"

enum {
	AP_POLICY_AGENT,
	/* TODO: filter on cntlr side based on bssid */
	//AP_POLICY_BSSID,
	__AP_POLICY_MAX,
};

static const struct blobmsg_policy ap_caps_policy_params[__AP_POLICY_MAX] = {
	[AP_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	/* TODO: filter on cntlr side based on bssid */
	//[AP_POLICY_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING }
};


enum {
	STA_POLICY_AGENT,
	STA_POLICY_STA,
	STA_POLICY_BSSID,
	__STA_POLICY_MAX,
};

static const struct blobmsg_policy sta_caps_policy_params[__STA_POLICY_MAX] = {
	[STA_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[STA_POLICY_STA] = { .name = "sta", .type = BLOBMSG_TYPE_STRING },
	[STA_POLICY_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING }
};

enum {
	CHANNEL_PREF_POLICY_AGENT,
	__CHANNEL_PREF_POLICY_MAX,
};

static const struct blobmsg_policy channel_pref_policy_params[__CHANNEL_PREF_POLICY_MAX] = {
	[CHANNEL_PREF_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING }
};

enum {
	CHANNEL_SEL_POLICY_AGENT,
	CHANNEL_SEL_POLICY_RADIO_ID,
	CHANNEL_SEL_POLICY_CLASS_ID,
	CHANNEL_SEL_POLICY_CHANNEL,
	CHANNEL_SEL_POLICY_PREF,
	CHANNEL_SEL_POLICY_TRANSMIT_POWER,
	__CHANNEL_SEL_POLICY_MAX,
};

static const struct blobmsg_policy channel_select_policy_params[__CHANNEL_SEL_POLICY_MAX] = {
	[CHANNEL_SEL_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[CHANNEL_SEL_POLICY_RADIO_ID] = { .name = "radio_id", .type = BLOBMSG_TYPE_STRING },
	[CHANNEL_SEL_POLICY_CLASS_ID] = { .name = "class_id", .type = BLOBMSG_TYPE_INT32 },
	[CHANNEL_SEL_POLICY_CHANNEL] = { .name = "channel", .type = BLOBMSG_TYPE_ARRAY },
	[CHANNEL_SEL_POLICY_PREF] = { .name = "preference", .type = BLOBMSG_TYPE_INT32 },
	[CHANNEL_SEL_POLICY_TRANSMIT_POWER] = { .name = "transmit_power", .type = BLOBMSG_TYPE_INT32 }
};

enum {
	CFG_POLICY_AGENT,
	CFG_POLICY_RADIO,
	CFG_POLICY_BSSID,
	__CFG_POLICY_MAX,
};

static const struct blobmsg_policy config_policy_params[__CFG_POLICY_MAX] = {
	[CFG_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[CFG_POLICY_RADIO] = { .name = "radio", .type = BLOBMSG_TYPE_STRING },
	[CFG_POLICY_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING },
};

enum {
	RECFG_POLICY_AGENT,
	__RECFG_POLICY_MAX,
};

static const struct blobmsg_policy reconfig_policy_params[__RECFG_POLICY_MAX] = {
	[RECFG_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING }
};

enum {
	BK_STEER_POLICY_AGENT,
	BK_STEER_POLICY_BSSID,
	BK_STEER_POLICY_CHANNEL,
	BK_STEER_POLICY_OP_CLASS,
	BK_STEER_POLICY_STA_MAC,
	__BK_STEER_POLICY_MAX,
};

static const struct blobmsg_policy bk_steer_policy_params[__BK_STEER_POLICY_MAX] = {
	[BK_STEER_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[BK_STEER_POLICY_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING },
	[BK_STEER_POLICY_CHANNEL] = { .name = "channel", .type = BLOBMSG_TYPE_INT32 },
	[BK_STEER_POLICY_OP_CLASS] = { .name = "op_class", .type = BLOBMSG_TYPE_INT32 },
	[BK_STEER_POLICY_STA_MAC] = { .name = "bksta", .type = BLOBMSG_TYPE_STRING },
};

enum {
	AP_POLICY_CONFIG_AGENT,
	AP_POLICY_CONFIG_RADIOS,
	AP_POLICY_CONFIG_BSS,
	__AP_POLICY_CONFIG_MAX,
};

static const struct blobmsg_policy ap_policy_config_params[__AP_POLICY_CONFIG_MAX] = {
	[AP_POLICY_CONFIG_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[AP_POLICY_CONFIG_RADIOS] = { .name = "radiolist", .type = BLOBMSG_TYPE_ARRAY },
	[AP_POLICY_CONFIG_BSS] = { .name = "bsslist", .type = BLOBMSG_TYPE_ARRAY },
};

enum {
	STEERING_POLICY_AGENT,
	STEERING_POLICY_FROM_BSSID,
	STEERING_POLICY_STA,
	STEERING_POLICY_TARGET_BSSID,
	STEERING_POLICY_STEER_TIMEOUT,
	STEERING_POLICY_BTM_TIMEOUT,
	STEERING_POLICY_REQUEST_MODE,
#if profile2
	STEERING_POLICY_TARGET_BSSID_MULTIBAND,
	STEERING_POLICY_STA_MULTIBAND,
#endif
	__STEERING_POLICY_MAX,
};

static const struct blobmsg_policy client_steering_policy_params[__STEERING_POLICY_MAX] = {
	[STEERING_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[STEERING_POLICY_FROM_BSSID] = { .name = "src_bssid", .type = BLOBMSG_TYPE_STRING },
	[STEERING_POLICY_STA] = { .name = "sta", .type = BLOBMSG_TYPE_ARRAY},
	[STEERING_POLICY_TARGET_BSSID] = { .name = "target_bssid", .type = BLOBMSG_TYPE_ARRAY },
	[STEERING_POLICY_STEER_TIMEOUT] = { .name = "steer_timeout", .type = BLOBMSG_TYPE_INT32 },
	[STEERING_POLICY_BTM_TIMEOUT] = { .name = "btm_timeout", .type = BLOBMSG_TYPE_INT32 },
	[STEERING_POLICY_REQUEST_MODE] = { .name = "steer_req_mode", .type = BLOBMSG_TYPE_BOOL },
#if profile2
	[STEERING_POLICY_TARGET_BSSID_MULTIBAND] = { .name = "target_bssid_multiband", .type = BLOBMSG_TYPE_ARRAY },
	[STEERING_POLICY_STA_MULTIBAND] = { .name = "sta_multiband", .type = BLOBMSG_TYPE_ARRAY },
#endif
};

enum {
	CLIENT_POLICY_ASSOC_CONTROL_AGENT,
	CLIENT_POLICY_ASSOC_CONTROL_BSSID,
	CLIENT_POLICY_ASSOC_CONTROL_MODE,
	CLIENT_POLICY_ASSOC_CONTROL_VALID_TIME,
	CLIENT_POLICY_ASSOC_CONTROL_STALIST,
	__CLIENT_POLICY_ASSOC_CONTROL_MAX,
};

static const struct blobmsg_policy client_assoc_cntrl_policy_config_params[__CLIENT_POLICY_ASSOC_CONTROL_MAX] = {
	[CLIENT_POLICY_ASSOC_CONTROL_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[CLIENT_POLICY_ASSOC_CONTROL_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING },
	[CLIENT_POLICY_ASSOC_CONTROL_MODE] = { .name = "assoc_cntl_mode", .type = BLOBMSG_TYPE_INT32 },
	[CLIENT_POLICY_ASSOC_CONTROL_VALID_TIME] = { .name = "assoc_valid_timeout", .type = BLOBMSG_TYPE_INT32 },
	[CLIENT_POLICY_ASSOC_CONTROL_STALIST] = { .name = "stalist", .type = BLOBMSG_TYPE_ARRAY },
};

enum {
	AP_METRIC_QUERY_AGENT,
	AP_METRIC_QUERY_BSS,
	AP_METRIC_QUERY_RADIO,
	__AP_METRIC_QUERY_MAX,
};

static const struct blobmsg_policy ap_metric_query_params[__AP_METRIC_QUERY_MAX] = {
	[AP_METRIC_QUERY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[AP_METRIC_QUERY_BSS] = { .name = "bsslist", .type = BLOBMSG_TYPE_ARRAY },
	[AP_METRIC_QUERY_RADIO] = { .name = "radiolist", .type = BLOBMSG_TYPE_ARRAY },
};

enum {
	SCAN_POLICY_AGENT,
	SCAN_POLICY_RADIO,
	//SCAN_POLICY_OP_CLASS, //OP
	SCAN_POLICY_CHANNEL,
	__SCAN_POLICY_MAX,
};

static const struct blobmsg_policy scan_policy_params[__SCAN_POLICY_MAX] = {
	[SCAN_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[SCAN_POLICY_RADIO] = { .name = "radio", .type = BLOBMSG_TYPE_ARRAY },
	//[SCAN_POLICY_OP_CLASS] = { .name = "opclass", .type = BLOBMSG_TYPE_INT32 },  // OP
	[SCAN_POLICY_CHANNEL] = { .name = "channel", .type = BLOBMSG_TYPE_ARRAY }
};

enum {
	STA_METRIC_QUERY_AGENT,
	STA_METRIC_QUERY_STA,
	__STA_METRIC_QUERY_MAX,
};

static const struct blobmsg_policy sta_metric_query_params[__STA_METRIC_QUERY_MAX] = {
	[STA_METRIC_QUERY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[STA_METRIC_QUERY_STA] = { .name = "sta", .type = BLOBMSG_TYPE_STRING },
};

enum {
	BK_CAPS_POLICY_AGENT,
	__BK_CAPS_POLICY_MAX,
};

enum {
	BCN_METRICS_AGENT,
	BCN_METRICS_STA,
	BCN_METRICS_OPCLASS,
	BCN_METRICS_CHANNEL,
	BCN_METRICS_BSSID,
	BCN_METRICS_REPORTING_DETAIL,
	BCN_METRICS_SSID,
	BCN_METRICS_CHAN_REPORT,
	BCN_METRICS_ELEMENT_IDS,
	__BCN_METRICS_QUERY_MAX,
};

static const struct blobmsg_policy
		bcn_metrics_query_params[__BCN_METRICS_QUERY_MAX] = {
	[BCN_METRICS_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
	[BCN_METRICS_STA] = { .name = "sta", .type = BLOBMSG_TYPE_STRING },
	[BCN_METRICS_OPCLASS] = { .name = "opclass",
			.type = BLOBMSG_TYPE_INT32 },
	[BCN_METRICS_CHANNEL] = { .name = "channel",
			.type = BLOBMSG_TYPE_INT32 },
	[BCN_METRICS_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING },
	[BCN_METRICS_REPORTING_DETAIL] = { .name = "reporting_detail",
			.type = BLOBMSG_TYPE_INT32 },
	[BCN_METRICS_SSID] = { .name = "ssid", .type = BLOBMSG_TYPE_STRING },
	[BCN_METRICS_CHAN_REPORT] = { .name = "channel_report",
			.type = BLOBMSG_TYPE_ARRAY },
	[BCN_METRICS_ELEMENT_IDS] = { .name = "request_element",
			.type = BLOBMSG_TYPE_ARRAY },

};

static const struct blobmsg_policy bk_caps_policy_params[__BK_CAPS_POLICY_MAX] = {
	[BK_CAPS_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
};

enum {
	TOPOLOGY_QUERY_AGENT,
	__TOPOLOGY_QUERY_MAX,
};

static const struct blobmsg_policy topology_query_params[__TOPOLOGY_QUERY_MAX] = {
	[TOPOLOGY_QUERY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING },
};

static int cntlr_status(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct controller *c = container_of(obj, struct controller, obj);
	struct hlist_head *stalist = c->as_table;
	struct netif_fhbss *p;
	struct blob_buf bb;
	struct node *n;
	void *a, *b;
	int i;

	memset(&bb, 0, sizeof(bb));
	blob_buf_init(&bb, 0);

	blobmsg_add_u32(&bb, "num_nodes", c->num_nodes);
	a = blobmsg_open_array(&bb, "node");
	list_for_each_entry(n, &c->nodelist, list) {
		void *t, *tt;
		char hwaddrstr[18] = {0};
		char objstr[16] = {0};
		char mdidstr[16] = {0};

		hwaddr_ntoa(n->hwaddr, hwaddrstr);
		sprintf(objstr, "0x%08x", n->uobj[4]);
		sprintf(mdidstr, "0x%02x%02x", n->mobility_domain[0],
						n->mobility_domain[1]);
		t = blobmsg_open_table(&bb, "");
		blobmsg_add_string(&bb, "ipaddr", inet_ntoa(n->ipaddr));
		blobmsg_add_string(&bb, "addr", hwaddrstr);
		blobmsg_add_string(&bb, "agent", objstr);
		blobmsg_add_string(&bb, "mdid", mdidstr);

		b = blobmsg_open_array(&bb, "fronthaul");
		list_for_each_entry(p, &n->fronthaul_iflist, list) {
			char bssidstr[18] = {0};

			hwaddr_ntoa(p->bssid, bssidstr);
			tt = blobmsg_open_table(&bb, "");
			blobmsg_add_string(&bb, "iface", p->ifname);
			blobmsg_add_string(&bb, "bssid", bssidstr);
			blobmsg_add_u32(&bb, "channel", p->channel);
			blobmsg_add_u32(&bb, "reg", p->reg);
			blobmsg_add_u32(&bb, "phy", p->phy);
			blobmsg_close_table(&bb, tt);
		}
		blobmsg_close_array(&bb, b);
		blobmsg_close_table(&bb, t);
	}
	blobmsg_close_array(&bb, a);

	a = blobmsg_open_array(&bb, "stations");
	for (i = 0; i < AS_HASHSIZE; i++) {
		struct active_sta *as;
		void *ttt;

		if (hlist_empty(&stalist[i]))
			continue;

		hlist_for_each_entry(as, &stalist[i], hlist) {
			char stastr[18] = {0};
			char bssstr[18] = {0};
			char old_bssstr[18] = {0};
			char nbrstr[18] = {0};

			hwaddr_ntoa(as->hwaddr, stastr);
			hwaddr_ntoa(as->bssid, bssstr);
			hwaddr_ntoa(as->old_bssid, old_bssstr);
			hwaddr_ntoa(as->best_nbr, nbrstr);

			ttt = blobmsg_open_table(&bb, "");
			blobmsg_add_string(&bb, "addr", stastr);
			blobmsg_add_string(&bb, "ap", bssstr);
			blobmsg_add_string(&bb, "prev_ap", old_bssstr);
			blobmsg_add_string(&bb, "best_neighbor_ap", nbrstr);
			blobmsg_close_table(&bb, ttt);
		}
	}
	blobmsg_close_array(&bb, a);

	ubus_send_reply(ctx, req, bb.head);
	blob_buf_free(&bb);

	return UBUS_STATUS_OK;
}

int cntlr_ap_caps(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__AP_POLICY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	uint8_t hwaddr[6] = {0};
//	struct cmdu_cstruct *cmdu;
//
//	blobmsg_parse(ap_caps_policy_params, __AP_POLICY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	if (tb[AP_POLICY_AGENT]) {
//		char agent[18] = {0};
//
//		strncpy(agent, blobmsg_data(tb[AP_POLICY_AGENT]),
//				sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, hwaddr))
//			return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//
//	cmdu = cntlr_gen_ap_capability_query(c, hwaddr, NULL);
//	if (!cmdu)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	send_cmdu(c, cmdu);
//	map_free_cmdu(cmdu);
//
//	return 0;
}

static int cntlr_channel_pref(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__CHANNEL_PREF_POLICY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	char agent[18] = {0};
//	struct cmdu_cstruct *cmdu_data;
//
//	cmdu_data = (struct cmdu_cstruct *)calloc(1,
//			sizeof(struct cmdu_cstruct));
//	if (!cmdu_data) {
//		fprintf(stderr, "failed to malloc cmdu\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	blobmsg_parse(channel_pref_policy_params, __CHANNEL_PREF_POLICY_MAX, tb,
//		blob_data(msg), blob_len(msg));
//
//
//	if (tb[CHANNEL_PREF_POLICY_AGENT]) {
//		strncpy(agent, blobmsg_data(tb[CHANNEL_PREF_POLICY_AGENT]),
//			sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, cmdu_data->origin))
//			return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	// TODO: ff:ff:ff:ff:ff:ff = send to all agents
//
//	cmdu_data->message_type = CMDU_CHANNEL_PREFERENCE_QUERY;
//	cmdu_data->message_id = 2;
//
//	cmdu_data->num_tlvs = 0;
//
//	send_cmdu(c, cmdu_data);
//
//	return 0;
}

static int cntlr_channel_select(struct ubus_context *ctx, struct ubus_object *obj,
		struct ubus_request_data *req, const char *method,
		struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__CHANNEL_SEL_POLICY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	struct tlv_channel_pref *p = NULL;
//	struct tlv_tx_power_limit *p1 = NULL;
//	uint32_t count = 0, tlv_index = 0, k = 0, j = 0;
//	char agent[18] = {0};
//	char radio_id[18] = {0};
//	uint32_t radio_present = 0;
//	uint32_t class_id = -1;
//	uint32_t channel_nr = 0, pref = -1, transmit_power = -1;
//	uint32_t channel[20];
//	struct cmdu_cstruct *cmdu_data;
//	struct blob_attr *cur;
//	int rem, l = 0;
//
//	cmdu_data = (struct cmdu_cstruct *)calloc(1,
//		sizeof(struct cmdu_cstruct));
//
//	if (!cmdu_data) {
//		fprintf(stderr, "failed to malloc cmdu\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	blobmsg_parse(channel_select_policy_params, __CHANNEL_SEL_POLICY_MAX,
//			tb, blob_data(msg), blob_len(msg));
//
//	if (tb[CHANNEL_SEL_POLICY_AGENT]) {
//		strncpy(agent, blobmsg_data(tb[CHANNEL_SEL_POLICY_AGENT]),
//			sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, cmdu_data->origin))
//			goto fail_cmdu;
//	}
//
//	// TODO: ff:ff:ff:ff:ff:ff = send to all agents
//	if (tb[CHANNEL_SEL_POLICY_RADIO_ID]) {
//		strncpy(radio_id, blobmsg_data(tb[CHANNEL_SEL_POLICY_RADIO_ID]),
//			sizeof(radio_id) - 1);
//		radio_present = 1;
//	}
//
//	if (tb[CHANNEL_SEL_POLICY_CLASS_ID])
//		class_id = (int) blobmsg_get_u32(tb[CHANNEL_SEL_POLICY_CLASS_ID]);
//
//	if (tb[CHANNEL_SEL_POLICY_CHANNEL]) {
//		channel_nr = blobmsg_check_array(tb[CHANNEL_SEL_POLICY_CHANNEL],
//				BLOBMSG_TYPE_INT32);
//		l = 0;
//		blobmsg_for_each_attr(cur, tb[CHANNEL_SEL_POLICY_CHANNEL], rem)
//			channel[l++] = blobmsg_get_u32(cur);
//	}
//
//	if (tb[CHANNEL_SEL_POLICY_PREF])
//		pref = (int) blobmsg_get_u32(tb[CHANNEL_SEL_POLICY_PREF]);
//
//	if (tb[CHANNEL_SEL_POLICY_TRANSMIT_POWER])
//		transmit_power = (int) blobmsg_get_u32
//			(tb[CHANNEL_SEL_POLICY_TRANSMIT_POWER]);
//
//	cmdu_data->message_type = CMDU_CHANNEL_SELECTION_REQ;
//
//	if (radio_present == 1 && class_id != -1 && pref != -1) {
//		p = calloc(1, sizeof(struct tlv_channel_pref));
//		if (!p) {
//			fprintf(stderr, "failed to malloc cmdu\n");
//			goto fail_cmdu;
//		}
//
//		p->tlv_type = MAP_TLV_CHANNEL_PREFERENCE;
//
//		hwaddr_aton(radio_id, p->radio_id);
//		p->ch_preference_op_class_nr = 1;
//
//		if (p->ch_preference_op_class_nr > 0)
//			p->op_class = calloc(p->ch_preference_op_class_nr,
//				sizeof(*p->op_class));
//
//		if (!p->op_class) {
//			fprintf(stderr, "|%s:%d| out of memory!\n", __func__, __LINE__);
//			p->ch_preference_op_class_nr = 0;
//			goto fail_p;
//		}
//
//		for (j = 0; j < p->ch_preference_op_class_nr; j++) {
//			p->op_class[j].op_class = (uint8_t)class_id;
//			p->op_class[j].channel_list = NULL;
//			if (channel_nr != 0)
//				p->op_class[j].channel_nr = channel_nr;
//
//			if (p->op_class[j].channel_nr > 0) {
//
//				p->op_class[j].channel_list =
//						calloc(p->op_class[j].channel_nr,
//						sizeof(uint8_t));
//
//				if (!p->op_class[j].channel_list) {
//					fprintf(stderr, "|%s:%d| out of memory!\n",
//							__func__, __LINE__);
//					p->op_class[j].channel_nr = 0;
//					goto fail_p;
//				}
//				for (k = 0; k < p->op_class[j].channel_nr; k++)
//					p->op_class[j].channel_list[k] = (uint8_t) channel[k];
//			}
//			p->op_class[j].preference = (uint8_t) pref;
//			p->op_class[j].preference_reason = 0x00;
//		}
//		count++;
//	}
//
//	if (radio_present == 1 && transmit_power != -1) {
//		p1 = calloc(1, sizeof(struct tlv_tx_power_limit));
//		if (!p1) {
//			fprintf(stderr, "failed to malloc cmdu\n");
//			goto fail_p;
//		}
//
//		p1->tlv_type = MAP_TLV_TRANSMIT_POWER_LIMIT;
//		hwaddr_aton(radio_id, p1->radio_id);
//		p1->tx_power_limit = (uint8_t)transmit_power;
//		count++;
//	}
//
//	cmdu_data->num_tlvs = count;
//	if (count)
//		cmdu_data->tlvs = (uint8_t **)calloc(cmdu_data->num_tlvs,
//				sizeof(uint8_t *));
//	if (cmdu_data->tlvs && p != NULL)
//		cmdu_data->tlvs[tlv_index++] = (uint8_t *)p;
//
//	if (cmdu_data->tlvs && p1 != NULL)
//		cmdu_data->tlvs[tlv_index++] = (uint8_t *)p1;
//
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//	return 0;
//fail_p:
//	map_free_tlv_cstruct((uint8_t *) p);
//fail_cmdu:
//	map_free_cmdu(cmdu_data);
//	return UBUS_STATUS_UNKNOWN_ERROR;
}

static int cntlr_client_steering(struct ubus_context *ctx, struct ubus_object *obj,
		struct ubus_request_data *req, const char *method,
		struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__STEERING_POLICY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	char agent[18] = {0};
//	char bss_id[18] = {0};
//	char sta_id[30][18] = {0};
//	char sta_multi_id[30][18] = {0};
//	char target_bbsid[30][18] = {0};
//	char target_bbsid_multi[30][18] = {0};
//	char to_id[18] = {0};
//	struct cmdu_cstruct *cmdu_data;
//	uint32_t timeout = 0;
//	struct tlv_steer_Req *p = NULL;
//	struct tlv_profile2_steer_req *p1 = NULL;
//	uint32_t sta_nr = 0, bssid_nr = 0, sta_multi_nr = 0, bssid_multi_nr = 0;
//	uint32_t request_mode = 0, request_mode_present = -1, tlv_index = 0;
//	uint32_t sta_present = -1, sta_multi_present = -1, bssid_present = -1;
//	uint32_t target_bssid_present = -1, target_bssid_multi_present = -1;
//	struct blob_attr *cur;
//	int rem, l = 0, j = 0, count = 0;
//	uint32_t steer_timeout = 0, btm_timeout = 0;
//
//	cmdu_data = (struct cmdu_cstruct *)calloc(1,
//			sizeof(struct cmdu_cstruct));
//
//	if (!cmdu_data) {
//		fprintf(stderr, "failed to malloc cmdu\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	blobmsg_parse(client_steering_policy_params, __STEERING_POLICY_MAX, tb,
//		blob_data(msg), blob_len(msg));
//
//	if (tb[STEERING_POLICY_AGENT]) {
//		strncpy(agent, blobmsg_data(tb[STEERING_POLICY_AGENT]),
//			sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, cmdu_data->origin))
//			goto fail_cmdu;
//	}
//	// TODO: ff:ff:ff:ff:ff:ff = send to all agents
//
//	if (tb[STEERING_POLICY_FROM_BSSID]) {
//		strncpy(bss_id, blobmsg_data(tb[STEERING_POLICY_FROM_BSSID]),
//			sizeof(bss_id) - 1);
//		bssid_present = 1;
//	}
//
//	if (tb[STEERING_POLICY_STA]) {
//		sta_present = 1;
//		sta_nr = blobmsg_check_array(tb[STEERING_POLICY_STA],
//				BLOBMSG_TYPE_STRING);
//		l = 0;
//		blobmsg_for_each_attr(cur, tb[STEERING_POLICY_STA], rem)
//			strncpy(sta_id[l++], blobmsg_get_string(cur), 18);
//	}
//
//	if (tb[STEERING_POLICY_TARGET_BSSID]) {
//		target_bssid_present = 1;
//		bssid_nr = blobmsg_check_array(tb[STEERING_POLICY_TARGET_BSSID],
//				BLOBMSG_TYPE_STRING);
//		l = 0;
//		blobmsg_for_each_attr(cur, tb[STEERING_POLICY_TARGET_BSSID], rem)
//			strncpy(target_bbsid[l++], blobmsg_get_string(cur), 18);
//	}
//
//	if (tb[STEERING_POLICY_STEER_TIMEOUT])
//		steer_timeout = (int) blobmsg_get_u32(
//				tb[STEERING_POLICY_STEER_TIMEOUT]);
//
//	if (tb[STEERING_POLICY_REQUEST_MODE]) {
//		request_mode = blobmsg_get_bool(tb[STEERING_POLICY_REQUEST_MODE]);
//		request_mode_present = 1;
//	}
//
//	if (tb[STEERING_POLICY_BTM_TIMEOUT])
//		btm_timeout = (int) blobmsg_get_u32(tb[STEERING_POLICY_BTM_TIMEOUT]);
//
//#if PROFILE2
//
//	if (tb[STEERING_POLICY_TARGET_BSSID_MULTIBAND]) {
//		target_bssid_multi_present = 1;
//		bssid_multi_nr = blobmsg_check_array(
//					tb[STEERING_POLICY_TARGET_BSSID_MULTIBAND],
//					BLOBMSG_TYPE_INT32);
//		l = 0;
//		blobmsg_for_each_attr(cur,
//			tb[STEERING_POLICY_TARGET_BSSID_MULTIBAND], rem)
//			strncpy(target_bbsid_multi[l++],
//			blobmsg_get_string(cur), 18);
//	}
//
//	if (tb[STEERING_POLICY_STA_MULTIBAND]) {
//		sta_multi_present = 1;
//		sta_multi_nr = blobmsg_check_array(tb[STEERING_POLICY_STA_MULTIBAND],
//				BLOBMSG_TYPE_INT32);
//		l = 0;
//		blobmsg_for_each_attr(cur, tb[STEERING_POLICY_STA_MULTIBAND], rem)
//			strncpy(sta__multi_id[l++], blobmsg_get_string(cur), 18);
//	}
//
//#endif
//
//	cmdu_data->message_type = CMDU_CLIENT_STEERING_REQUEST;
//
//	if (bssid_present == 1 && request_mode_present == 1) {
//		trace("values  are requestmode %d timeout %d sta_cnt %d bssid_nr %d\n",
//			request_mode, timeout, sta_nr,
//			bssid_nr);
//
//		/* Client Steering Request TLV */
//		p = cntlr_gen_client_steering_req(bss_id, steer_timeout,
//			sta_nr, sta_id, bssid_nr,
//			target_bbsid, request_mode);
//		if (!p)
//			goto fail_cmdu;
//
//		count++;
//	}
//
//#if PROFILE2
//
//	//Here we need to add tlv for 17.2.57
//	if (bssid_present == 1 && request_mode_present != 1 &&
//		(target_bssid_multi_present != -1 ||
//					sta_multi_present != -1)) {
//
//		/* Client Steering Request TLV 17.2.57 */
//		p1 = cntlr_gen_client_steering_req_pr2(bss_id, steer_timeout,
//			sta_multi_nr, sta_multi_id, bssid_multi_nr,
//			target_bbsid_multi, request_mode);
//		if (!p1)
//			goto fail_cmdu;
//
//		count++;
//	}
//
//#endif
//	cmdu_data->num_tlvs = count;
//	//strcpy(cmdu_data->intf_name,"lo");
//
//#ifndef PROFILE2
//	//Here we need to check that in profile 1 atleast 1 tlv
//	//should be there to send the CMDU
//	if (cmdu_data->num_tlvs == 0) {
//		fprintf(stderr, "|%s:%d| No TLvs\n", __func__, __LINE__);
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//#endif
//	cmdu_data->tlvs = (uint8_t **)calloc(cmdu_data->num_tlvs,
//				sizeof(uint8_t *));
//	if (cmdu_data->tlvs && p != NULL)
//		cmdu_data->tlvs[tlv_index++] = (uint8_t *)p;
//	if (cmdu_data->tlvs && p1 != NULL)
//		cmdu_data->tlvs[tlv_index++] = (uint8_t *)p1;
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//	return 0;
//
//fail_cmdu:
//	map_free_cmdu(cmdu_data);
//	return UBUS_STATUS_UNKNOWN_ERROR;
}

static int client_assoc_cntlr(struct ubus_context *ctx, struct ubus_object *obj,
		struct ubus_request_data *req, const char *method,
		struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__CLIENT_POLICY_ASSOC_CONTROL_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	char agent[18] = {0};
//	char bss_id[18] = {0};
//	struct cmdu_cstruct *cmdu_data;
//	uint32_t assoc_cntl_mode = 0, assoc_timeout = 0, sta_nr = 0;
//	uint32_t bssid_present = -1, sta_present = -1;
//	uint32_t  assoc_timeout_present = -1, tlv_index = 0;
//	char sta_id[30][18] = {0};
//	struct tlv_client_assoc_control_req *p = NULL;
//	uint32_t count = 0, j = 0, l = 0;
//	struct blob_attr *cur;
//	int rem = 0;
//
//	cmdu_data = (struct cmdu_cstruct *)calloc(1,
//			sizeof(struct cmdu_cstruct));
//	if (!cmdu_data) {
//		fprintf(stderr, "failed to malloc cmdu\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	blobmsg_parse(client_assoc_cntrl_policy_config_params,
//			__CLIENT_POLICY_ASSOC_CONTROL_MAX, tb,
//	blob_data(msg), blob_len(msg));
//
//	if (tb[CLIENT_POLICY_ASSOC_CONTROL_AGENT]) {
//		strncpy(agent, blobmsg_data(tb[CLIENT_POLICY_ASSOC_CONTROL_AGENT]),
//			sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, cmdu_data->origin))
//			return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//	// TODO: ff:ff:ff:ff:ff:ff = send to all agents
//
//	if (tb[CLIENT_POLICY_ASSOC_CONTROL_BSSID]) {
//		strncpy(bss_id, blobmsg_data(tb[CLIENT_POLICY_ASSOC_CONTROL_BSSID]),
//			sizeof(bss_id) - 1);
//		bssid_present = 1;
//	}
//
//	if (tb[CLIENT_POLICY_ASSOC_CONTROL_MODE])
//		assoc_cntl_mode = (int) blobmsg_get_u32(
//					tb[CLIENT_POLICY_ASSOC_CONTROL_MODE]);
//
//	if (tb[CLIENT_POLICY_ASSOC_CONTROL_VALID_TIME]) {
//		assoc_timeout_present = 1;
//		assoc_timeout = (int) blobmsg_get_u32(
//				tb[CLIENT_POLICY_ASSOC_CONTROL_VALID_TIME]);
//	}
//
//	if (tb[CLIENT_POLICY_ASSOC_CONTROL_STALIST]) {
//		sta_present = 1;
//		sta_nr = blobmsg_check_array(tb[CLIENT_POLICY_ASSOC_CONTROL_STALIST],
//				BLOBMSG_TYPE_STRING);
//		l = 0;
//		blobmsg_for_each_attr(cur, tb[CLIENT_POLICY_ASSOC_CONTROL_STALIST], rem)
//			strncpy(sta_id[l++], blobmsg_get_string(cur), 18);
//	}
//
//	cmdu_data->message_type = CMDU_CLIENT_ASSOC_CONTROL_REQUEST;
//
//	if (bssid_present == 1 && sta_present == 1 && assoc_timeout_present == 1
//		&& assoc_cntl_mode >= 0) {
//
//		trace("values  are assoc_mode %d assoc_timeout %d sta_cnt %d\n",
//			assoc_cntl_mode, assoc_timeout, sta_nr);
//		/* Client ASSOC CONTROL TLV REQUEST 17.2.31 */
//		p = cntlr_gen_assoc_control_req(bss_id, assoc_cntl_mode,
//			assoc_timeout, sta_nr, sta_id);
//		if (!p)
//			goto fail_cmdu;
//		count++;
//	}
//
//	cmdu_data->num_tlvs = count;
//
//	/*This CMDU has one or more TLVs*/
//	if (cmdu_data->num_tlvs == 0) {
//		fprintf(stderr, "|%s:%d| No TLvs\n", __func__, __LINE__);
//		goto fail_cmdu;
//	}
//
//	cmdu_data->tlvs = (uint8_t **)calloc(cmdu_data->num_tlvs,
//				sizeof(uint8_t *));
//	if (cmdu_data->tlvs && p != NULL)
//		cmdu_data->tlvs[tlv_index++] = (uint8_t *)p;
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//	return 0;
//fail_p:
//	if (p != NULL)
//		map_free_tlv_cstruct((uint8_t *) p);
//fail_cmdu:
//	map_free_cmdu(cmdu_data);
//	return UBUS_STATUS_UNKNOWN_ERROR;
}

static int cntlr_ap_metric_query(struct ubus_context *ctx,
		struct ubus_object *obj, struct ubus_request_data *req,
		const char *method, struct blob_attr *msg)
{
	return 0;
//	int rem, index;
//	int num_bss = 0, num_radio = 0;
//	uint8_t agent_mac[6] = {0};
//	uint8_t *bsslist = NULL;
//	uint8_t *radiolist = NULL;
//	char agent[18] = {0};
//	struct cmdu_cstruct *cmdu;
//	struct blob_attr *attr = NULL;
//	struct blob_attr *tb[__AP_METRIC_QUERY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//
//	blobmsg_parse(ap_metric_query_params, __AP_METRIC_QUERY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	if (!tb[AP_METRIC_QUERY_AGENT] || !tb[AP_METRIC_QUERY_BSS]) {
//		fprintf(stderr, "Agent policy config: provide Agent and BSS " \
//				"address in format 11:22:33...\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	strncpy(agent, blobmsg_data(tb[AP_METRIC_QUERY_AGENT]),
//			sizeof(agent) - 1);
//	if (!hwaddr_aton(agent, agent_mac))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	/* fetch bsslist */
//	blobmsg_for_each_attr(attr, tb[AP_METRIC_QUERY_BSS], rem) {
//		uint8_t bssid[6] = {0};
//		char bss[18] = {0};
//
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_STRING)
//			continue;
//
//		strncpy(bss, blobmsg_data(attr), sizeof(bss) - 1);
//		if (!hwaddr_aton(bss, bssid)) {
//			fprintf(stderr, "AP metric query: provide bss " \
//					"address in format 11:22:33...\n");
//
//			if (bsslist)
//				free(bsslist);
//
//			return UBUS_STATUS_UNKNOWN_ERROR;
//		}
//
//		num_bss++;
//		bsslist = (uint8_t *)realloc(bsslist,
//				6 * num_bss * sizeof(uint8_t));
//		if (!bsslist)
//			return UBUS_STATUS_UNKNOWN_ERROR;
//
//		index = (num_bss - 1) * 6;
//		memcpy(bsslist + index, bssid, 6);
//	}
//
//	if (num_bss == 0)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	/* fetch radio id's */
//	blobmsg_for_each_attr(attr, tb[AP_METRIC_QUERY_RADIO], rem) {
//		uint8_t radioid[6] = {0};
//		char radio[18] = {0};
//
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_STRING)
//			continue;
//
//		memset(radio, 0, sizeof(radio));
//		strncpy(radio, blobmsg_data(attr), sizeof(radio)-1);
//		if (!hwaddr_aton(radio, radioid)) {
//			fprintf(stderr, "Agent policy config: provide radio " \
//					"address in format 11:22:33...\n");
//			goto fail_parsing;
//		}
//
//		num_radio++;
//		radiolist = (uint8_t *)realloc(radiolist,
//				6 * num_radio * sizeof(uint8_t));
//		if (!radiolist)
//			goto fail_parsing;
//
//		index = (num_radio - 1) * 6;
//		memcpy(radiolist + index, radioid, 6);
//	}
//
//	cmdu = cntlr_gen_ap_metrics_query(c, agent_mac, NULL, num_bss,
//			bsslist, num_radio, radiolist);
//	if (!cmdu)
//		goto fail_parsing;
//
//	send_cmdu(c, cmdu);
//	map_free_cmdu(cmdu);
//	if (radiolist)
//		free(radiolist);
//
//	free(bsslist);
//
//	return UBUS_STATUS_OK;
//
//fail_parsing:
//	if (radiolist)
//		free(radiolist);
//
//	free(bsslist);
//
//	return UBUS_STATUS_UNKNOWN_ERROR;
}

static int cntlr_sta_caps(struct ubus_context *ctx, struct ubus_object *obj,
		struct ubus_request_data *req, const char *method,
		struct blob_attr *msg)
{
	return 0;
//	struct blob_attr *tb[__STA_POLICY_MAX];
//	uint8_t hw_bssid[6] = {0}, hw_sta[6] = {0}, hw_agent[6] = {0};
//	struct controller *c = container_of(obj, struct controller, obj);
//	char sta[18] = {0}, bssid[18] = {0};
//	struct cmdu_cstruct *cmdu;
//
//	blobmsg_parse(sta_caps_policy_params, __STA_POLICY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	if (!tb[STA_POLICY_STA] || !tb[STA_POLICY_BSSID]) {
//		fprintf(stderr, "STA Capability Query: must provide STA and "\
//				"BSSID\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	strncpy(sta, blobmsg_data(tb[STA_POLICY_STA]), sizeof(sta) - 1);
//	strncpy(bssid, blobmsg_data(tb[STA_POLICY_BSSID]), sizeof(bssid) - 1);
//
//	if (tb[AP_POLICY_AGENT]) {
//		char agent[18] = {0};
//
//		strncpy(agent, blobmsg_data(tb[AP_POLICY_AGENT]),
//				sizeof(agent) - 1);
//		if (!hwaddr_aton(agent, hw_agent))
//			return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//
//	if (!hwaddr_aton(sta, hw_sta))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	if (!hwaddr_aton(bssid, hw_bssid))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	cmdu = cntlr_gen_client_capability_query(c, hw_agent, NULL, hw_sta,
//			hw_bssid);
//	if (!cmdu)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	send_cmdu(c, cmdu);
//	map_free_cmdu(cmdu);
//	return 0;
}

static int cntlr_teardown_ap(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	return 0;
}

static int cntlr_reconfig_ap(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct controller *c = container_of(obj, struct controller, obj);
	struct blob_attr *tb[__RECFG_POLICY_MAX];
	char almac[18] = {0};
	char agent[18] = {0};
	uint8_t hwaddr[6] = {0}, alhwaddr[6] = {0};
	struct cmdu_cstruct *cmdu;
	int i, tlv_index = 0;

	blobmsg_parse(reconfig_policy_params, __RECFG_POLICY_MAX, tb,
			blob_data(msg), blob_len(msg));

	if (!tb[RECFG_POLICY_AGENT]) {
		fprintf(stderr, "Provide ALMAC address in format 11:22:33...\n");
		return UBUS_STATUS_INVALID_ARGUMENT;
	}


	strncpy(agent, blobmsg_data(tb[RECFG_POLICY_AGENT]),
			sizeof(agent) - 1);
	if (!hwaddr_aton(agent, hwaddr))
		return UBUS_STATUS_UNKNOWN_ERROR;


	cmdu = cntlr_gen_ap_autoconfig_renew(c, hwaddr);
	if (!cmdu)
		return UBUS_STATUS_UNKNOWN_ERROR;

	send_cmdu(c, cmdu);
	cmdu_free(cmdu);
	return UBUS_STATUS_OK;
}

static struct netif_radio *cntlr_radio_to_bssid(struct controller *c, const char *radio)
{
	struct netif_radio *r;

	list_for_each_entry(r, &c->radiolist, list) {
		if (!strncmp(r->name, radio, 16))
			return r;
	}

	return NULL;
}

#if 0
static int cntlr_config_ap(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct controller *c = container_of(obj, struct controller, obj);
	struct blob_attr *tb[__CFG_POLICY_MAX];
	char agent[18] = {0};
	uint8_t hwaddr[6] = {0};
	struct cmdu_cstruct *cmdu;
	struct agent_policy *a, *found = NULL;
	struct tlv_ap_radio_identifier *p = NULL;
	struct tlv_default_8021q_settings *p1;
	struct tlv_traffic_sep_policy *p2;
	int i, tlv_index = 0;

	blobmsg_parse(config_policy_params, __CFG_POLICY_MAX, tb,
			blob_data(msg), blob_len(msg));

	if (!tb[CFG_POLICY_AGENT] ||
			(!tb[CFG_POLICY_RADIO] && !tb[CFG_POLICY_BSSID])) {
		fprintf(stderr, "STA Capability Query: provide BSSID " \
				"address in format 11:22:33...\n");
		return UBUS_STATUS_INVALID_ARGUMENT;
	}

	strncpy(agent, blobmsg_data(tb[CFG_POLICY_AGENT]), sizeof(agent) - 1);
	if (!hwaddr_aton(agent, hwaddr))
		return UBUS_STATUS_UNKNOWN_ERROR;

	list_for_each_entry(a, &c->cfg.policylist, list) {
		if (!memcmp(hwaddr, a->agent_id, sizeof(hwaddr))) {
			found = a;
			break;
		}
	}

	if (!found)
		return UBUS_STATUS_UNKNOWN_ERROR;

	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return UBUS_STATUS_UNKNOWN_ERROR;
	}

	memcpy(cmdu->origin, hwaddr, sizeof(hwaddr));
	cmdu->message_type = CMDU_TYPE_AP_AUTOCONFIGURATION_WSC;
	cmdu->message_id = 1;

	if (tb[CFG_POLICY_BSSID]) {
		char bssid[18] = {0};
		uint8_t hwaddr[6] = {0};

		strncpy(bssid, blobmsg_data(tb[CFG_POLICY_BSSID]),
				sizeof(bssid) - 1);
		if (!hwaddr_aton(bssid, hwaddr)) {
			free(cmdu);
			return UBUS_STATUS_UNKNOWN_ERROR;
		}
		p = cntlr_gen_ap_radio_identifier(c, cmdu, hwaddr);
	} else if (tb[CFG_POLICY_RADIO]) {
		char radio[18] = {0};
		struct netif_radio *r;

		strncpy(radio, blobmsg_data(tb[CFG_POLICY_RADIO]),
				sizeof(radio) - 1);
		r = cntlr_radio_to_bssid(c, radio);
		if (!r) {
			free(cmdu);
			return UBUS_STATUS_UNKNOWN_ERROR;
		}

		p = cntlr_gen_ap_radio_identifier(c, cmdu, r->hwaddr);
	}
	/*
	else { // TODO: all radios
		struct netif_radio *r;

		list_for_each_entry(r, &c->radiolist, list) {
			int i;

			cntlr_gen_config_ap_tlv(c, cmdu, r->hwaddr);
			send_cmdu(c, cmdu);

			for (i = 0; i < cmdu->num_tlvs; i++)
				free(cmdu->tlvs[i]);
			free(cmdu->tlvs);
			cmdu->num_tlvs = 0;
		}
	}
	*/
	if (!p)
		goto fail_cmdu;

	cmdu->num_tlvs++;

	p1 = (struct tlv_default_8021q_settings *) calloc(1, sizeof(*p1));
	if (!p1)
		goto fail_p;

	cmdu->num_tlvs++;
	p1->tlv_type = MAP_TLV_DEFAULT_8021Q_SETTINGS;
	p1->primary_vid = a->pvid;
	p1->pcp = a->pcp_default;

	p2 = (struct tlv_traffic_sep_policy *) calloc(1, sizeof(*p2));
	if (!p2)
		goto fail_p1;

	cmdu->num_tlvs++;
	p2->tlv_type = MAP_TLV_TRAFFIC_SEPARATION_POLICY;
	p2->nbr_ssid = c->cfg.num_fh;
	p2->data = calloc(p2->nbr_ssid, sizeof(*(p2->data)));
	if (!p2->data)
		goto fail_p2;

	for (i = 0; i < p2->nbr_ssid; i++) {
		int len;

		len = strlen((char *)c->cfg.fh[i].ssid);

		p2->data[i].ssid_len = len;
		p2->data[i].vid = c->cfg.fh[i].vlanid;
		p2->data[i].ssid = calloc(1, len + 1);
		if (!p2->data[i].ssid)
			continue;

		strncpy(p2->data[i].ssid, (char *)c->cfg.fh[i].ssid, len);
	}

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs)
		goto fail_p2_data;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

	// TODO: ff:ff:ff:ff:ff:ff = send to all agents

	send_cmdu(c, cmdu);
	map_free_cmdu(cmdu);
	return 0;

fail_p2_data:
	free(p2->data);
fail_p2:
	free(p2);
fail_p1:
	free(p1);
fail_p:
	free(p);
fail_cmdu:
	free(cmdu);
	return UBUS_STATUS_UNKNOWN_ERROR;
}
#endif

static int cntlr_bk_steer(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct blob_attr *tb[__BK_STEER_POLICY_MAX];
	struct controller *c = container_of(obj, struct controller, obj);
	char agent_str[18] = {0}, bssid_str[18] = {0}, bkhaul_str[18] = {0};
	uint8_t agent[6] = {0}, target_bssid[6] = {0}, bkhaul[6] = {0};
	struct cmdu_cstruct *cmdu;
	uint8_t op_class = 0, channel = 0;

	blobmsg_parse(bk_steer_policy_params, __BK_STEER_POLICY_MAX, tb,
			blob_data(msg), blob_len(msg));

	if (!tb[BK_STEER_POLICY_BSSID] || !tb[BK_STEER_POLICY_STA_MAC]) {
		trace("BSSID and MAC required\n");
		return UBUS_STATUS_INVALID_ARGUMENT;
	}

	strncpy(bssid_str, blobmsg_data(tb[BK_STEER_POLICY_BSSID]),
			sizeof(bssid_str) - 1);
	strncpy(bkhaul_str, blobmsg_data(tb[BK_STEER_POLICY_STA_MAC]),
			sizeof(bkhaul_str) - 1);

	if (!hwaddr_aton(bssid_str, target_bssid) || !hwaddr_aton(bkhaul_str, bkhaul)) {
		trace("MAC must be in format 11:22:33...\n");
		return UBUS_STATUS_INVALID_ARGUMENT;
	}


	if (tb[BK_STEER_POLICY_AGENT]) {
		strncpy(agent_str, blobmsg_data(tb[BK_STEER_POLICY_AGENT]),
				sizeof(agent_str) - 1);
		trace("Received agent %s\n", agent_str);
		if (!hwaddr_aton(agent_str, agent))
			return UBUS_STATUS_INVALID_ARGUMENT;
	}

	if (tb[BK_STEER_POLICY_CHANNEL])
		channel = blobmsg_get_u8(tb[BK_STEER_POLICY_CHANNEL]);
	if (tb[BK_STEER_POLICY_OP_CLASS])
		op_class = blobmsg_get_u8(tb[BK_STEER_POLICY_OP_CLASS]);

	cmdu = cntlr_gen_backhaul_steer_request(c, agent, bkhaul, target_bssid,
							op_class, channel);
	if (!cmdu)
		return UBUS_STATUS_UNKNOWN_ERROR;

	send_cmdu(c, cmdu);
	cmdu_free(cmdu);

	return 0;
}

static int cntlr_ap_policy_config(struct ubus_context *ctx, struct ubus_object *obj,
				struct ubus_request_data *req, const char *method,
				struct blob_attr *msg)
{
	return 0;
//	char agent[18] = {0};
//	char radio[18] = {0};
//	char bss[18] = {0};
//	uint8_t hwaddr[6] = {0};
//	struct cmdu_cstruct *cmdu_data;
//	struct agent_policy *a, *found = NULL;
//	struct blob_attr *attr = NULL;
//	uint8_t *radiolist = NULL;
//	uint8_t *bsslist = NULL;
//	int rem, num_radio = 0, num_bss = 0;
//	struct blob_attr *tb[__AP_POLICY_CONFIG_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//
//	blobmsg_parse(ap_policy_config_params, __AP_POLICY_CONFIG_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	if (!tb[AP_POLICY_CONFIG_AGENT] || !tb[AP_POLICY_CONFIG_RADIOS]) {
//		fprintf(stderr, "Agent policy config: provide Agent or Radio " \
//				"address in format 11:22:33...\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	strncpy(agent, blobmsg_data(tb[AP_POLICY_CONFIG_AGENT]), sizeof(agent) - 1);
//	if (!hwaddr_aton(agent, hwaddr))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	list_for_each_entry(a, &c->cfg.policylist, list) {
//		if (!memcmp(hwaddr, a->agent_id, sizeof(hwaddr))) {
//			found = a;
//			break;
//		}
//	}
//
//	if (!found)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	/* fetch radio id's */
//	blobmsg_for_each_attr(attr, tb[AP_POLICY_CONFIG_RADIOS], rem) {
//		uint8_t bssid[6] = {0};
//
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_STRING)
//			continue;
//
//		memset(radio, 0, sizeof(radio));
//		strncpy(radio, blobmsg_data(attr), sizeof(radio)-1);
//		if (!hwaddr_aton(radio, bssid)) {
//			fprintf(stderr, "Agent policy config: provide radio " \
//					"address in format 11:22:33...\n");
//			if (radiolist)
//				free(radiolist);
//
//			return UBUS_STATUS_UNKNOWN_ERROR;
//		}
//
//		num_radio++;
//		radiolist = (uint8_t *)realloc(radiolist, 6 * num_radio * sizeof(uint8_t));
//		if (!radiolist)
//			return UBUS_STATUS_UNKNOWN_ERROR;
//
//		memcpy(&radiolist[(num_radio-1)*6], bssid, 6);
//	}
//
//	if (num_radio == 0)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	/* fetch BSS list */
//	blobmsg_for_each_attr(attr, tb[AP_POLICY_CONFIG_BSS], rem) {
//		uint8_t bssid[6] = {0};
//
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_STRING)
//			continue;
//
//		memset(bss, 0, sizeof(bss));
//		strncpy(bss, blobmsg_data(attr), sizeof(bss)-1);
//		if (!hwaddr_aton(bss, bssid)) {
//			fprintf(stderr, "Agent policy config: provide bssid " \
//					"address in format 11:22:33...\n");
//			goto fail_parsing;
//		}
//
//		num_bss++;
//		bsslist = (uint8_t *)realloc(bsslist, 6 * num_bss * sizeof(uint8_t));
//		if (!bsslist)
//			goto fail_parsing;
//
//		memcpy(&bsslist[(num_bss-1)*6], bssid, 6);
//	}
//
//	cmdu_data = cntlr_gen_policy_config_req(c, NULL, found, num_radio,
//			radiolist, num_bss, bsslist);
//	if (!cmdu_data)
//		goto fail_parsing;
//
//	// TODO: ff:ff:ff:ff:ff:ff = send to all agents
//
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//
//	if (bsslist)
//		free(bsslist);
//
//	free(radiolist);
//
//	return UBUS_STATUS_OK;
//
//fail_parsing:
//	if (bsslist)
//		free(bsslist);
//
//	free(radiolist);
//
//	return UBUS_STATUS_UNKNOWN_ERROR;
}

static int cntlr_scan(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	trace("|%s:%d| Parsing the message\n", __func__, __LINE__);
	return 0;
//	struct blob_attr *tb[__SCAN_POLICY_MAX]; // array of blob_attr // blob_attr = id, value // tb[id] = value
//	struct tlv_ch_scan_req *p;  //struct def in map2.h
//	struct controller *c = container_of(obj, struct controller, obj);
//	char agent[18] = {0};
//	char (*radio)[18] = {0};
//	// uint32_t op_class;
//	uint8_t **channel; // array of channels per radio
//	int *num_ch_to_scan; // array of number of channels per radio
//	int num_radios; // number of radios
//	struct cmdu_cstruct *cmdu_data;
//
//	// parce the msg from the ubus method "scan" given by the user
//	// based on the policy parameters
//	blobmsg_parse(scan_policy_params, __SCAN_POLICY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	// are the ubus method parameter empty?
//	if (!tb[SCAN_POLICY_AGENT]) {
//		dbg("Must provide agent mac address\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	if (!tb[SCAN_POLICY_RADIO]) {
//		dbg("Must provide radio mac address\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	// if (!tb[SCAN_POLICY_OP_CLASS]){ //OP
//	// 	dbg("Must provide operating class\n");
//	// 	return UBUS_STATUS_INVALID_ARGUMENT;
//	// }
//
//	if (!tb[SCAN_POLICY_CHANNEL]) {
//		dbg("Must provide channel\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//	// If not, write them to the string "agent"
//	strncpy(agent, blobmsg_data(tb[SCAN_POLICY_AGENT]), sizeof(agent) - 1);
//	int rem = 0, rem1 = 0;
//	int i = 0, j = 0;
//	struct blob_attr *attr, *cur;
//
//	int num_ch_arrays = blobmsg_check_array(tb[SCAN_POLICY_CHANNEL], BLOBMSG_TYPE_ARRAY);
//
//	num_radios = blobmsg_check_array(tb[SCAN_POLICY_RADIO], BLOBMSG_TYPE_STRING);
//	if (num_radios != num_ch_arrays) {
//		dbg("Number of channel arrays has to be the same as number of radios\n");
//		return -1;
//	}
//	// Allocate the arrays for channel and radio
//	num_ch_to_scan = calloc(num_radios, sizeof(uint8_t));
//	if (!num_ch_to_scan) {
//		dbg("Out of memory!\n");
//		return -1;
//	}
//	channel = (uint8_t **)calloc(num_radios, sizeof(uint8_t *));
//	if (!channel) {
//		dbg("Out of memory for channels!\n");
//		return -1;
//	}
//	radio = calloc(num_radios, 18*sizeof(char));
//	if (!radio) {
//		dbg("Out of memory for radios!\n");
//		return -1;
//	}
//	// Radio
//	blobmsg_for_each_attr(attr, tb[SCAN_POLICY_RADIO], rem) {
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_STRING) {
//			dbg("|%s:%d| Radios have to be string.\n", __func__, __LINE__);
//			continue;
//		}
//		strncpy(radio[i], blobmsg_data(attr), 17);
//		i++;
//	}
//	i = 0;
//	// Array of channels (attr - current array)
//	blobmsg_for_each_attr(attr, tb[SCAN_POLICY_CHANNEL], rem) {
//		if (blobmsg_type(attr) != BLOBMSG_TYPE_ARRAY) {
//			dbg("|%s:%d| Channels have to be grouped into arrays.\n", __func__, __LINE__);
//			continue;
//		}
//		num_ch_to_scan[i] = blobmsg_check_array(attr, BLOBMSG_TYPE_INT32);
//		channel[i] = calloc(num_ch_to_scan[i], sizeof(uint8_t));
//		if (!channel[i]) {
//			dbg("Out of memory!\n");
//			return -1;
//		}
//		trace("|%s:%d| Radio: %s | Scan request for channels:", __func__, __LINE__, radio[i]);
//		// Channels (cur - current channel)
//		blobmsg_for_each_attr(cur, attr, rem1) {
//			channel[i][j] = (uint8_t)blobmsg_get_u32(cur);
//			trace(" %d", channel[i][j]);
//			j++;
//		}
//		if (j == 0) // all_ch_scan
//			trace(" all");
//		trace("\n");
//		i++; j = 0;
//	}
//	// Allocate the cmdu_data structure
//	cmdu_data = (struct cmdu_cstruct *)calloc(1,
//			sizeof(struct cmdu_cstruct));
//	// is it successfully allocated?
//	if (!cmdu_data) {
//		dbg("failed to malloc cmdu\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//	// this parameter is neccessary for send_cmdu as it gives the origin
//	if (!hwaddr_aton(agent, cmdu_data->origin)) {
//		dbg("failed to hwaddr cmdu origin\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//	// If yes, start creating the cdmu_data
//	// that will be used to call the method "send" of "map.1905"
//	// cmdu_data = {type, egress, mid, macaddr, num_tlvs, tlvs[]}
//	cmdu_data->message_type = CMDU_CHANNEL_SCAN_REQUEST;
//	// cmdu_data->message_id = 1;
//	// 17.1.33: One Channel Scan Request TLV (17.2.39)
//	cmdu_data->num_tlvs = 1;
//	// Allocate the TLV of the cmdu_data
//	p = (struct tlv_ch_scan_req *)calloc(1, sizeof(struct tlv_ch_scan_req)); // from map2.h (963 line)
//	if (!p) {
//		dbg("failed to malloc tlv\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//	// Define the TLV
//	p->tlv_type = MAP_TLV_CHANNEL_SCAN_REQ; // from map2.h (134 line)
//	p->fresh_scan = 1; // 0000 0000 Bit7=0
//	p->nbr_radios = num_radios;
//	if (p->nbr_radios > 0)
//		p->radio_data = calloc(p->nbr_radios, sizeof(*p->radio_data));
//	if (!p->radio_data) {
//		free(p);
//		dbg("failed to malloc radio data\n");
//		return UBUS_STATUS_UNKNOWN_ERROR;
//	}
//	for (int i = 0; i < p->nbr_radios; i++) {
//		//(ubus call wifi.ap.wl0 status -> bssid)
//		if (!hwaddr_aton(radio[i], p->radio_data[i].radio_id)) {
//			dbg("failed to hwaddr radio_id\n");
//			return UBUS_STATUS_UNKNOWN_ERROR;
//		}
//		p->radio_data[i].nbr_op_class = 1; //num_ch_to_scan; // TODO
//		if (p->radio_data[i].nbr_op_class > 0) {
//			p->radio_data[i].op_class_data = calloc(p->radio_data[i].nbr_op_class, sizeof(*p->radio_data[i].op_class_data));
//		}
//		if (p->radio_data[i].op_class_data) {
//			for (int j = 0; j < p->radio_data[i].nbr_op_class; j++) { /* j is already defined */
//				p->radio_data[i].op_class_data[j].nbr_ch = num_ch_to_scan[i];
//				// if (p->radio_data[i].op_class_data[j].nbr_ch==0) {all ch}
//				// channel list
//				p->radio_data[i].op_class_data[j].ch = channel[i];
//			}
//		}
//	}
//	cmdu_data->tlvs = (uint8_t **)calloc(cmdu_data->num_tlvs, sizeof(uint8_t *));
//	if (cmdu_data->tlvs)
//		cmdu_data->tlvs[0] = (uint8_t *)p;
//	strncpy(cmdu_data->intf_name, c->cfg.al_bridge, 15);
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//	return 0;
}

static int cntlr_sta_metric_query(struct ubus_context *ctx,
		struct ubus_object *obj, struct ubus_request_data *req,
		const char *method, struct blob_attr *msg)
{
	return 0;
//	struct cmdu_cstruct *cmdu;
//	char mac_str[18];
//	uint8_t agent_mac[6] = { 0 };
//	uint8_t sta[6] = { 0 };
//	struct blob_attr *tb[__STA_METRIC_QUERY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//
//	blobmsg_parse(sta_metric_query_params, __STA_METRIC_QUERY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	if (!tb[STA_METRIC_QUERY_AGENT] || !tb[STA_METRIC_QUERY_STA]) {
//		fprintf(stderr, "STA link metric query: provide Agent and STA " \
//				"address in format 11:22:33...\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	memset(mac_str, 0, sizeof(mac_str));
//	strncpy(mac_str, blobmsg_data(tb[STA_METRIC_QUERY_AGENT]),
//			sizeof(mac_str) - 1);
//	if (!hwaddr_aton(mac_str, agent_mac))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	memset(mac_str, 0, sizeof(mac_str));
//	strncpy(mac_str, blobmsg_data(tb[STA_METRIC_QUERY_STA]),
//			sizeof(mac_str) - 1);
//	if (!hwaddr_aton(mac_str, sta))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	cmdu = cntlr_gen_sta_metric_query(c, agent_mac, NULL, sta);
//	if (!cmdu)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	send_cmdu(c, cmdu);
//	map_free_cmdu(cmdu);
//
//	return UBUS_STATUS_OK;
}

int cntlr_bcn_metrics_query(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct controller *c = container_of(obj, struct controller, obj);
	struct blob_attr *tb[__BCN_METRICS_QUERY_MAX];
	char agent[18] = {0};
	char sta[18] = {0};
	char bssid[18] = {0};
	uint8_t agent_mac[6] = {0};
	uint8_t sta_mac[6] = {0};
	uint8_t bssid_mac[6] = {0};
	uint8_t opclass = 0;
	uint8_t channel = 0;
	uint8_t reporting_detail = 0;
	char ssid[33] = {0};
	uint8_t num_report = 0;
	struct sta_channel_report *reports = NULL;
	uint8_t num_element = 0;
	uint8_t *element = NULL;
	int ret = UBUS_STATUS_OK;
	struct cmdu_buff *cmdu = NULL;

	trace("%s:--->\n", __func__);

	blobmsg_parse(bcn_metrics_query_params, __BCN_METRICS_QUERY_MAX, tb,
			blob_data(msg), blob_len(msg));

	if (!tb[BCN_METRICS_AGENT]
			|| !tb[BCN_METRICS_STA]
			|| !tb[BCN_METRICS_BSSID]) {
		fprintf(stderr, "Beacon metrics query:" \
				" provide agent, STA and bssid" \
				" in format 11:22:33...\n");
		return UBUS_STATUS_INVALID_ARGUMENT;
	}

	strncpy(agent, blobmsg_data(tb[BCN_METRICS_AGENT]),
			sizeof(agent) - 1);
	strncpy(sta, blobmsg_data(tb[BCN_METRICS_STA]),
			sizeof(sta) - 1);
	strncpy(bssid, blobmsg_data(tb[BCN_METRICS_BSSID]),
			sizeof(bssid) - 1);

	if (!hwaddr_aton(agent, agent_mac)
			|| !hwaddr_aton(sta, sta_mac)
			|| !hwaddr_aton(bssid, bssid_mac))
		return UBUS_STATUS_UNKNOWN_ERROR;

	if (tb[BCN_METRICS_OPCLASS])
		opclass = (int) blobmsg_get_u32(
				tb[BCN_METRICS_OPCLASS]);

	if (tb[BCN_METRICS_CHANNEL])
		channel = (int) blobmsg_get_u32(
				tb[BCN_METRICS_CHANNEL]);

	if (tb[BCN_METRICS_REPORTING_DETAIL])
		reporting_detail = (int) blobmsg_get_u32(
				tb[BCN_METRICS_REPORTING_DETAIL]);

	if (tb[BCN_METRICS_SSID])
		strncpy(ssid, blobmsg_data(tb[BCN_METRICS_SSID]),
				sizeof(ssid) - 1);

	/* Example ubus call:
	 * ubus call map.controller bcn_metrics_query '{"agent":
	 * "44:d4:37:42:47:b9", "sta":"44:d4:37:4d:84:83",
	 * "bssid":"44:d4:37:42:47:bf", "ssid":"MAP-$BASEMAC-5GHz",
	 * "channel_report":[{"opclass":81,"channels": [1, 6, 13]},
	 * {"opclass":82, "channels": [1, 6, 13]}],
	 * "reporting_detail":1, "request_element": [7, 33]}'
	 */

	if (tb[BCN_METRICS_CHAN_REPORT]) {
		struct blob_attr *cur;
		static const struct blobmsg_policy supp_attrs[2] = {
				[0] = { .name = "opclass",
						.type = BLOBMSG_TYPE_INT32 },
				[1] = { .name = "channels",
						.type = BLOBMSG_TYPE_ARRAY },
		};
		int rem, i = 0;

		num_report = blobmsg_check_array(tb[BCN_METRICS_CHAN_REPORT],
				BLOBMSG_TYPE_TABLE);

		reports = calloc(num_report, sizeof(struct sta_channel_report));
		if (!reports) {
			ret = -ENOMEM;
			goto out;
		}

		blobmsg_for_each_attr(cur, tb[BCN_METRICS_CHAN_REPORT], rem) {
			int remm, j = 0;
			struct blob_attr *data[2], *attr;

			blobmsg_parse(supp_attrs, 2, data, blobmsg_data(cur),
					blobmsg_data_len(cur));

			if (!data[0] || !data[1])
				continue;

			reports[i].opclass = (uint8_t) blobmsg_get_u32(data[0]);
			reports[i].num_channel = blobmsg_check_array(
					data[1], BLOBMSG_TYPE_INT32);

			// Iterate through all channels of the opclass
			blobmsg_for_each_attr(attr, data[1], remm) {
				if (blobmsg_type(attr) != BLOBMSG_TYPE_INT32)
					continue;

				/* Channel List */
				reports[i].channel[j++]
					= (uint8_t) blobmsg_get_u32(attr);
			}

			if (reports[i].num_channel != j) {
				dbg("%s(): invalid channel!\n", __func__);
				ret = UBUS_STATUS_INVALID_ARGUMENT;
				goto out;
			}

			i++;
		}

		if (num_report != i) {
			dbg("%s(): invalid report!\n", __func__);
			ret = UBUS_STATUS_INVALID_ARGUMENT;
			goto out;
		}
	}

	/* TODO: consider overriding reporting_detail */
	if (tb[BCN_METRICS_ELEMENT_IDS] && reporting_detail == 1) {
		struct blob_attr *attr_id;
		int rem_id, k = 0;

		num_element = blobmsg_check_array(
				tb[BCN_METRICS_ELEMENT_IDS],
				BLOBMSG_TYPE_INT32);

		element = calloc(num_element, sizeof(uint8_t));

		blobmsg_for_each_attr(attr_id,
				tb[BCN_METRICS_ELEMENT_IDS], rem_id) {
			if (blobmsg_type(attr_id) != BLOBMSG_TYPE_INT32)
				continue;
			element[k] = (uint8_t) blobmsg_get_u32(attr_id);
			k++;
		}

		if (k != num_element) {
			dbg("%s(): invalid element ID!\n", __func__);
			ret = UBUS_STATUS_INVALID_ARGUMENT;
			goto out;
		}
	}

	cmdu = cntlr_gen_beacon_metrics_query(c, agent_mac,
				sta_mac, opclass, channel, bssid_mac,
				reporting_detail, ssid, num_report, reports,
				num_element, element);

	if (!cmdu) {
		ret = UBUS_STATUS_UNKNOWN_ERROR;
		goto out;
	}

	send_cmdu(c, cmdu);
	cmdu_free(cmdu);

out:
	if (element)
		free(element);
	if (reports)
		free(reports);

	return ret;
}

static int cntlr_bk_caps(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	return 0;
//	trace("%s:--->\n", __func__);
//	struct blob_attr *tb[__BK_CAPS_POLICY_MAX];
//	struct controller *c = container_of(obj, struct controller, obj);
//	char agent[18] = { 0 };
//	uint8_t agent_mac[6] = { 0 };
//	struct cmdu_cstruct *cmdu_data;
//
//	blobmsg_parse(bk_caps_policy_params, __BK_CAPS_POLICY_MAX, tb,
//			blob_data(msg), blob_len(msg));
//
//	// are the ubus method parameter empty?
//	if (!tb[BK_CAPS_POLICY_AGENT]) {
//		dbg("Must provide agent mac address\n");
//		return UBUS_STATUS_INVALID_ARGUMENT;
//	}
//
//	memset(agent, 0, sizeof(agent));
//	strncpy(agent, blobmsg_data(tb[STA_METRIC_QUERY_AGENT]),
//			sizeof(agent) - 1);
//	if (!hwaddr_aton(agent, agent_mac))
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	cmdu_data = cntlr_gen_bk_caps_query(c, agent_mac, NULL);
//	if (!cmdu_data)
//		return UBUS_STATUS_UNKNOWN_ERROR;
//
//	send_cmdu(c, cmdu_data);
//	map_free_cmdu(cmdu_data);
//
//	return UBUS_STATUS_OK;
}

static int cntlr_topology_query(struct ubus_context *ctx, struct ubus_object *obj,
				struct ubus_request_data *req, const char *method,
				struct blob_attr *msg)
{
	trace("%s:--->\n", __func__);
	struct blob_attr *tb[__TOPOLOGY_QUERY_MAX];
	struct controller *c = container_of(obj, struct controller, obj);
	char agent[18] = { 0 };
	uint8_t agent_mac[6] = { 0 };
	struct cmdu_buff *cmdu_data;

	blobmsg_parse(topology_query_params, __TOPOLOGY_QUERY_MAX, tb,
			blob_data(msg), blob_len(msg));

	if (tb[TOPOLOGY_QUERY_AGENT]) {
		strncpy(agent, blobmsg_data(tb[TOPOLOGY_QUERY_AGENT]),
			sizeof(agent) - 1);
	} else {
		strncpy(agent, MULTICAST_ADDR_STR, sizeof(agent) - 1);
	}
	if (!hwaddr_aton(agent, agent_mac))
		return UBUS_STATUS_UNKNOWN_ERROR;

	cmdu_data = cntlr_gen_topology_query(c, agent_mac);
	if (!cmdu_data)
		return UBUS_STATUS_UNKNOWN_ERROR;

	send_cmdu(c, cmdu_data);
	cmdu_free(cmdu_data);

	return UBUS_STATUS_OK;
}

void cntlr_notify_event(struct controller *c, void *ev_type, void *ev_data)
{
	struct blob_buf b;

	memset(&b, 0, sizeof(struct blob_buf));
	blob_buf_init(&b, 0);
	if (ev_data)
		blobmsg_add_json_from_string(&b, (char *)ev_data);

	ubus_send_event(c->ubus_ctx, (char *)ev_type, b.head);
	blob_buf_free(&b);
}

int cntlr_publish_object(struct controller *c, const char *objname)
{
	struct ubus_object *obj;
	struct ubus_object_type *obj_type;
	struct ubus_method *obj_methods;
	struct ubus_method m[15] = {
		UBUS_METHOD_NOARG("status", cntlr_status),
		UBUS_METHOD("ap_caps", cntlr_ap_caps,
				ap_caps_policy_params),
		UBUS_METHOD("sta_caps", cntlr_sta_caps,
				sta_caps_policy_params),
		UBUS_METHOD("channels", cntlr_channel_pref,
				channel_pref_policy_params),
		UBUS_METHOD("bk_steer", cntlr_bk_steer, bk_steer_policy_params),
		UBUS_METHOD("agent_policy", cntlr_ap_policy_config,
				ap_policy_config_params),
		UBUS_METHOD("channel", cntlr_channel_select,
				channel_select_policy_params),
		UBUS_METHOD("reconfig_ap", cntlr_reconfig_ap,
				reconfig_policy_params),
		UBUS_METHOD("client_steering", cntlr_client_steering,
				client_steering_policy_params),
		UBUS_METHOD("client_assoc_cntlr", client_assoc_cntlr,
				client_assoc_cntrl_policy_config_params),
		UBUS_METHOD("ap_metric_query", cntlr_ap_metric_query,
				ap_metric_query_params),
		UBUS_METHOD("scan", cntlr_scan, scan_policy_params),
		UBUS_METHOD("sta_metric_query", cntlr_sta_metric_query,
				sta_metric_query_params),
		UBUS_METHOD("bcn_metrics_query", cntlr_bcn_metrics_query,
				bcn_metrics_query_params),
		UBUS_METHOD("bk_caps", cntlr_bk_caps,
				bk_caps_policy_params),
		UBUS_METHOD("topology_query", cntlr_topology_query,
			    topology_query_params),
		/*
		UBUS_METHOD("teardown_ap", cntlr_teardown_ap,
				config_policy_params),
		UBUS_METHOD("config_ap", cntlr_config_ap, config_policy_params),
		*/
	};
	int num_methods = ARRAY_SIZE(m);
	int ret;

	obj = &c->obj;
	memset(obj, 0, sizeof(*obj));

	obj_type = calloc(1, sizeof(struct ubus_object_type));
	if (!obj_type)
		return -1;

	obj_methods = calloc(num_methods, sizeof(struct ubus_method));
	if (!obj_methods) {
		free(obj_type);
		return -1;
	}

	obj->name = objname;
	memcpy(obj_methods, m, num_methods * sizeof(struct ubus_method));
	obj->methods = obj_methods;
	obj->n_methods = num_methods;

	obj_type->name = obj->name;
	obj_type->n_methods = obj->n_methods;
	obj_type->methods = obj->methods;
	obj->type = obj_type;

	ret = ubus_add_object(c->ubus_ctx, obj);
	if (ret) {
		err("Failed to add '%s' err = %s\n",
				objname, ubus_strerror(ret));
		free(obj_methods);
		free(obj_type);
		return ret;
	}

	info("Published '%s' object\n", objname);

	return 0;
}

void cntlr_remove_object(struct controller *c)
{
	if (c->ubus_ctx && c->obj.id != OBJECT_INVALID) {
		ubus_remove_object(c->ubus_ctx, &c->obj);
		free(c->obj.type);
		free((void *)c->obj.methods);
	}
}
