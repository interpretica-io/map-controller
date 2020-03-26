/*
 * cntlr_ubus.c - provides cntlr's object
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
#include <wifi.h>
#include "utils.h"
#include "debug.h"
#include "config.h"
#include "cntlr.h"
#include "hlist.h"
#include "allsta.h"
#include "cntlr_ubus.h"


static struct controller *this_cntlr;

static int cntlr_status(struct ubus_context *ctx, struct ubus_object *obj,
		struct ubus_request_data *req, const char *method,
		struct blob_attr *msg)
{
	struct controller *c = this_cntlr;
	struct hlist_head *stalist = c->as_table;
	struct node *n;
	struct netif_fhbss *p;
	struct blob_buf bb;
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

struct ubus_method wificntlr_methods[] = {
	UBUS_METHOD_NOARG("status", cntlr_status),
};

struct ubus_object_type wificntlr_type =
	UBUS_OBJECT_TYPE("wifi.cntlr", wificntlr_methods);

struct ubus_object wificntlr_object = {
	.name = "wifi.cntlr",
	.type = &wificntlr_type,
	.methods = wificntlr_methods,
	.n_methods = ARRAY_SIZE(wificntlr_methods),
};

void cntlr_publish_object(struct controller *c)
{
	struct ubus_context *ctx = c->ubus_ctx;
	int ret;

	this_cntlr = c;
	ret = ubus_add_object(ctx, &wificntlr_object);
	if (ret)
		err("Failed to add 'wifi.cntlr' ubus object: %s\n",
				ubus_strerror(ret));
}

void cntlr_remove_object(struct controller *c)
{
	struct ubus_context *ctx = c->ubus_ctx;

	if (ctx && wificntlr_object.id)
		ubus_remove_object(ctx, &wificntlr_object);

	this_cntlr = NULL;
}

