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
//#include <wifi.h>
#include "utils.h"
#include "debug.h"
#include "config.h"
#include "cntlr.h"
#include "hlist.h"
#include "allsta.h"
#include "cntlr_ubus.h"

#include "map_module.h"

#include <map1905/map2.h>
#include <map1905/maputils.h>

enum {
	AP_POLICY_AGENT,
	//AP_POLICY_BSSID,
	__AP_POLICY_MAX,
};

static const struct blobmsg_policy ap_caps_policy_params[__AP_POLICY_MAX] = {
	[AP_POLICY_AGENT] = { .name = "agent", .type = BLOBMSG_TYPE_STRING }, // agent = ieee1905 AL macaddress of an agent, agent = "ff:ff:ff:ff:ff:ff" means all agents
	//[AP_POLICY_BSSID] = { .name = "bssid", .type = BLOBMSG_TYPE_STRING }
};


static void send_cmdu_cb(struct ubus_request *req,
				int type, struct blob_attr *msg)
{
	struct json_object *jobj = NULL;
	struct json_object *tmp;
	uint16_t *mid;
	char *str;

	if (!msg || !req->priv) {
		fprintf(stderr, "%s:Message recieved is NULL\n", __func__);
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
		fprintf(stdout, "%s:%d map-mid:%d\n", __func__, __LINE__, *mid);
	}

	json_object_put(jobj);
}

static int send_cmdu(struct controller *c,
					struct cmdu_cstruct *cmdu_data)
{
	char *tlv_data = NULL;
	uint16_t tlv_data_len = 1;
	uint16_t tlv_str_len = 0;
	int copy_index;
	struct blob_buf b = { 0 };
	char dst_addr[18] = { 0 };
	char tlv_str[512] = { 0 };
	uint8_t is_store_mid = 1;
	uint8_t *ss = NULL;
	uint16_t msgid = 0;
	uint16_t len;
	int ret = 0;
	size_t i;
	uint32_t id;
	struct ieee1905_cmdu_msg *cmsg = NULL;

	fprintf(stdout, "|%s:%d| Entry \n", __func__, __LINE__);

	memset(&b, 0, sizeof(struct blob_buf));
	blob_buf_init(&b, 0);

	blobmsg_add_u32(&b, "type", cmdu_data->message_type);
	blobmsg_add_string(&b, "egress", cmdu_data->intf_name);

	blobmsg_add_u32(&b, "mid", cmdu_data->message_id);

	hwaddr_ntoa(cmdu_data->origin, dst_addr);
	blobmsg_add_string(&b, "dst_macaddr", dst_addr);

	fprintf(stdout, "|%s:%d|cmdu:%s|dst:%s|\n", __func__, __LINE__,
			map_stringify_cmdu_type(cmdu_data->message_type), dst_addr);

	if (cmdu_data->num_tlvs > 0) {
		for (i = 0; i < cmdu_data->num_tlvs; i++) {
			len = 0;
			ss = map_put_tlv_cstruct(cmdu_data->tlvs[i], &len);
			if (ss) {
				btostr(ss, len, tlv_str);
				tlv_str_len = 2 * len;
				tlv_data_len += tlv_str_len;
				tlv_data = realloc(tlv_data, tlv_data_len * sizeof(char));
				if (!tlv_data) {
					fprintf(stderr, "%s:%d out of memory.!\n", __func__, __LINE__);
					free(ss);
					goto out;
				}

				copy_index = tlv_data_len - tlv_str_len - 1;
				memcpy(tlv_data + copy_index, tlv_str, tlv_str_len);
				memset(tlv_str, 0, sizeof(tlv_str));
				free(ss);
			}
		}

		tlv_data[tlv_data_len - 1] = '\0';
		blobmsg_add_string(&b, "data", tlv_data);
		if (tlv_data)
			free(tlv_data);
	}


	if (ubus_lookup_id(c->ubus_ctx, "map.1905", &id)) {
		fprintf(stderr, "[%s:%d] not present", __func__, __LINE__);
		goto out;
	}

	ret = ubus_invoke(c->ubus_ctx, id, "send",
				b.head, send_cmdu_cb,
				(void *)&msgid,
				1000);
	if (ret) {
		fprintf(stderr, "[%s:%d] ubus call failed for |map.1905 send|",
					__func__, __LINE__);
		goto out;
	}

	//TODO: improve /////////////////////////
//	if (is_store_mid) {
//		cmsg = &priv->cmsg;
//		for (i = 0; i < MAX_CMDU_MSG; i++) {
//			if (cmsg->msg_id[i] == -1) {
//				cmsg->msg_id[i] = msgid;
//				cmsg->msg_ts[i] = time(NULL);
//				break;
//			}
//		}
//	}
	/////////////////////////////////////////

out:
	blob_buf_free(&b);

	return ret;
}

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

static int cntlr_req_cap(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct cmdu_cstruct *cmdu_data;
	uint32_t total_bss = 0;
	uint32_t k = 0;
	uint32_t i, j;

	cmdu_data = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu_data) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return -1;
	}

	cmdu_data->message_type = CMDU_CLIENT_CAPABILITY_QUERY;
	cmdu_data->message_id = 1;

	fprintf(stderr, "map.1905 egress interface:|%s|\n", cmdu_data->intf_name);

	send_cmdu(NULL, cmdu_data);

	return 0;
}

static int cntlr_ap_caps(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct blob_attr *tb[__AP_POLICY_MAX];
	struct controller *c = container_of(obj, struct controller, obj);
	char mac[18] = {0};
	struct cmdu_cstruct *cmdu_data;
	uint32_t total_bss = 0;
	uint32_t k = 0;
	uint32_t i, j;

	cmdu_data = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu_data) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return UBUS_STATUS_UNKNOWN_ERROR;
	}

	blobmsg_parse(ap_caps_policy_params, __AP_POLICY_MAX, tb, blob_data(msg), blob_len(msg));


	if (tb[AP_POLICY_AGENT]) {
		strncpy(mac, blobmsg_data(tb[AP_POLICY_AGENT]), sizeof(mac) - 1);
		printf("mac = %s\n", mac);
		if (!hwaddr_aton(mac, cmdu_data->origin))
			return UBUS_STATUS_UNKNOWN_ERROR;
	}

	// TODO: ff:ff:ff:ff:ff:ff = send to all agents

	cmdu_data->message_type = CMDU_AP_CAPABILITY_QUERY;
	cmdu_data->message_id = 1;

	cmdu_data->num_tlvs = 0;

	send_cmdu(c, cmdu_data);

	return 0;
}

int cntlr_publish_object(struct controller *c, const char *objname)
{
	struct ubus_object *obj;
	struct ubus_object_type *obj_type;
	struct ubus_method *obj_methods;
	struct ubus_method m[3] = {
		UBUS_METHOD_NOARG("status", cntlr_status),
		UBUS_METHOD_NOARG("req_cap", cntlr_req_cap),
		UBUS_METHOD("ap_caps", cntlr_ap_caps, ap_caps_policy_params),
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
		err("Failed to add '%s' err = %s\n", objname, ubus_strerror(ret));
		free(obj_methods);
		free(obj_type);
		return ret;
	}

	info("Published '%s' object\n", objname);

	return 0;
}

void cntlr_remove_object(struct controller *c)
{
	if (c->ubus_ctx && c->obj.id != OBJECT_INVALID)
		ubus_remove_object(c->ubus_ctx, &c->obj);
}

int cntlr_register_module(struct controller *c)
{
#define cntlr_sign		"f6dfa346957f45cb8d82dc6b77e2df61"
	uint8_t cntlr_sig[16];
	char data[2 * sizeof(struct map_module) + 1] = {0};
	int ret;
	uint32_t map_id;
	struct blob_buf bb = {};
	struct map_module m = {
		.role = MAP_ROLE_CONTROLLER,
		.profile = MAP_PROFILE_2,
	};
	const char *map_plugin = "map.1905";
	struct ubus_context *ctx = c->ubus_ctx;

	strtob(cntlr_sign, strlen(cntlr_sign) / 2, cntlr_sig);
	memcpy(&m.sign, cntlr_sig, 16);

	/* register with map.1905 plugin */
	ret = ubus_lookup_id(ctx, map_plugin, &map_id);
	if (ret) {
		/* TODO: if map plugin is not installed, wait for it to appear.
		 * Retry after some time.
		 */
		dbg("plugin '%s' lookup failed. %s\n", map_plugin,
						ubus_strerror(ret));
		return -1;
	}

	blob_buf_init(&bb, 0);
	blobmsg_add_u32(&bb, "module", c->obj.id);
	btostr((unsigned char *)&m, sizeof(struct map_module), data);
	blobmsg_add_string(&bb, "data", data);
	ret = ubus_invoke(ctx, map_id, "register", bb.head, NULL, 0, 3000);
	if (ret) {
		warn("Failed to 'register' with %s (err = %s)\n",
				map_plugin, ubus_strerror(ret));
	}

	blob_buf_free(&bb);

#if 0	// testing notify event
	blob_buf_init(&bb, 0);
	blobmsg_add_u32(&bb, "module", c->obj.id);
	blobmsg_add_string(&bb, "data", "Hello World");
	ret = ubus_notify(ctx, &c->obj, "1905-NOTIFICATION", bb.head, -1);
	if (ret)
		warn("Failed to notify 1905-NOTIFICATION\n");

	blob_buf_free(&bb);

	// testing send
	blob_buf_init(&bb, 0);
	blobmsg_add_u32(&bb, "type", 0x800a);
	blobmsg_add_string(&bb, "data", "aabbccddeeff00112233445566778899");
	ret = ubus_invoke(ctx, map_id, "send", bb.head, NULL, 0, 1000);
	if (ret)
		warn("map.1905 plugin 'send' ret (%s)\n", ubus_strerror(ret));

	blob_buf_free(&bb);
#endif

	return 0;
}
