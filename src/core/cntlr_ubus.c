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

int cntlr_publish_object(struct controller *c, const char *objname)
{
	struct ubus_object *obj;
	struct ubus_object_type *obj_type;
	struct ubus_method *obj_methods;
	struct ubus_method m[2] = {
		UBUS_METHOD_NOARG("status", cntlr_status),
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
