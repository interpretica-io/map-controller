/*
 * cntlr.c
 * wifi controller core
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>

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
#include <wifi.h>	// FIXME: should not be included

#include <timer_impl.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <map2.h>
#include <map_module.h>


#include "debug.h"
#include "utils.h"
#include "config.h"
#include "cntlr.h"
#include "comm.h"
#include "hlist.h"
#include "allsta.h"
#include "cntlr_ubus.h"
#include "cntlr_map.h"
#include "cntlr_cmdu_generator.h"

#define map_plugin	"ieee1905.map"


extern bool waitext;

static int update_fronthaul_bsslist(struct node *n, struct netif_fhbss *fh);
static void node_getbssinfo(void *cntlr, void *resp, int len, void *cookie);
static int enumerate_topology_indirect(struct controller *c);
static void mapclient_subscribe_for_cmdus(struct controller *c);

void stop_cntlr(struct controller *c)
{

	if (!c) {
		warn("%s: (cntlr = NULL)\n", __func__);
		exit(0);
	}

	stop_test_logging();
	ubus_unregister_event_handler(c->ubus_ctx, &c->ieee1905_evh);
	ubus_unregister_event_handler(c->ubus_ctx, &c->ubusx_ev);
	cntlr_remove_object(c);
	uloop_done();
	cntlr_config_clean(&c->cfg);
	comm_destroy(c->comm);
	ubus_free(c->ubus_ctx);
	free(c);
}

static void cntlr_terminate(struct controller *c)
{
	dbg("%s: called.\n", __func__);
	stop_cntlr(c);
	//exit_alloctrace();
	stop_logging();
	//unlink(pidfile);
	exit(0);
}


/* find node by macaddress */
static struct node *find_node_by_mac(struct controller *c,
		const unsigned char *mac)
{
	struct node *p;

	list_for_each_entry(p, &c->nodelist, list) {
		if (!memcmp(p->hwaddr, mac, 6))
			return p;
	}

	return NULL;
}

/* find node by ip address */
static struct node *find_node_by_ip(struct controller *c, const char *ip)
{
	struct node *p;
	struct in_addr ipn;

	if (ip && strlen(ip) && !inet_aton(ip, &ipn)) {
		warn("Invalid ipaddr: %s\n", ip);
		return NULL;
	}

	list_for_each_entry(p, &c->nodelist, list) {
		if (!memcmp(&p->ipaddr, &ipn, sizeof(struct in_addr)))
			return p;
	}

	return NULL;
}

/* find node by any of its fh-bssid */
struct node *get_node_by_bssid(struct controller *c, unsigned char *bssid)
{
	struct node *n;
	struct netif_fhbss *p;

	list_for_each_entry(n, &c->nodelist, list) {
		list_for_each_entry(p, &n->fronthaul_iflist, list) {
			if (memcmp(bssid, p->bssid, 6))
				continue;

			return n;
		}
	}

	return NULL;
}

static void cntlr_log_nodes(struct controller *c)
{
	struct node *n;
	int i = 0;

	list_for_each_entry(n, &c->nodelist, list) {
		cntlr_dbg("  %d |  & = %p ,  agent = %p,  prefix = '%s')\n",
						i++, n, n->uobj[4],
						inet_ntoa(n->ipaddr));
	}
}

static int forall_node_update_neighbors(struct controller *c)
{
	struct node *n, *p;

	if (c->num_nodes == 0)
		return 0;

	cntlr_dbg("num nodes = %d\n", c->num_nodes);

	/* For single node, there will be no neighbors. So, delete
	 * neighbors from it, if any.
	 * A broadcast neighbor address passed to CMD_DEL_NEIGHBOR
	 * command will delete all neighbors from a node.
	 */
	if (c->num_nodes == 1) {
		char nbrstr[12 + 1] = {0};
		unsigned char nbrmac[6] = "\xff\xff\xff\xff\xff\xff";

		n = list_first_entry(&c->nodelist, struct node, list);
		if (!n)
			return -1;

		btostr((unsigned char *)nbrmac, sizeof(nbrmac), nbrstr);
		cntlr_dbg("Sending DEL_NEIGHBOR Async to node (%p:%p)---->\n",
				n, n->uobj[4]);
		CMD(c->comm, c, (void *)(uintptr_t)n->uobj[4],
				CMD_DEL_NEIGHBOR,
				nbrstr, sizeof(nbrstr),
				NULL, NULL);
		return 0;
	}

	list_for_each_entry(n, &c->nodelist, list) {
		list_for_each_entry(p, &c->nodelist, list) {
			struct netif_fhbss *fh;

			if (n == p)
				continue;

			list_for_each_entry(fh, &p->fronthaul_iflist, list) {
				struct nbr nbr;
				char nbrstr[2*sizeof(struct nbr) + 1] = {0};

				memset(&nbr, 0, sizeof(nbr));
				memcpy(nbr.bssid, fh->bssid, 6);
				nbr.bssid_info = htonl(fh->bssid_info);
				nbr.channel = fh->channel;
				nbr.reg = fh->reg;
				nbr.phy = fh->phy;

				btostr((unsigned char *)&nbr, sizeof(nbr), nbrstr);
				cntlr_dbg("Sending ADD_NEIGHBOR to node " \
						" (%p:%p)---->\n",
						n, n->uobj[4]);
				CMD(c->comm, c, (void *)n->uobj[4],
						CMD_ADD_NEIGHBOR,
						&nbrstr, 2 * sizeof(nbr) + 1,
						NULL, NULL);
			}
		}
	}

	return 0;
}

static void forall_but_node_restrict_sta(struct controller *c, struct node *ex,
							uint8_t *sta)
{
#define sc_sz	(sizeof(struct cmd_assoc_control))
	unsigned char sccmd[sc_sz] = {0};
	struct cmd_assoc_control *asc = (struct cmd_assoc_control *)sccmd;
	char sccmd_str[2 * sc_sz + 1] = {0};
	struct node *n;

	asc->len = htonl(sizeof(asc));
	asc->enable = htonl(1);
	asc->duration = htonl(0);   /* use fh-iface's assoc_ctrl_time */
	asc->num = htonl(1);
	memcpy(asc->stas, sta, 6);
	btostr(sccmd, sc_sz, sccmd_str);

	list_for_each_entry(n, &c->nodelist, list) {
		if (n == ex)
			continue;

		cntlr_dbg("Send ASSOC_CONTROL to node (%p:%p)---->\n",
						n, n->uobj[4]);
		CMD(c->comm, c, (void *)n->uobj[4],
				CMD_ASSOC_CONTROL,
				&sccmd_str,
				sizeof(sccmd_str),
				NULL, NULL);
	}
}

static int cntlr_monitor_sta(struct controller *c, uint8_t *sta,
						struct node *sta_node)
{
	char sta_macstr[12 + 1] = {0};
	struct node *n;

	btostr((unsigned char *)sta, 6, sta_macstr);
	list_for_each_entry(n, &c->nodelist, list) {
		/* skip monitoring on sta's current node */
		if (n == sta_node)
			continue;

		if (list_empty(&n->fronthaul_iflist))
			continue;

		cntlr_dbg("Send MONITOR_STA to node (%p:%p)---->\n",
						n, n->uobj[4]);
		CMD(c->comm, c, (void *)n->uobj[4],
				CMD_MONITOR_STA,
				&sta_macstr, sizeof(sta_macstr),
				NULL, NULL);
	}

	return 0;
}

static void node_get_monitor_sta(void *cntlr, void *resp, int len, void *cookie)
{
	struct controller *c = (struct controller *)cntlr;
	/* struct node *n = (struct node *)cookie; */
	struct cmd_monitor_sta *info;
#define SZ sizeof(struct cmd_monitor_sta)
	unsigned char rbytes[SZ] = {0};
	struct active_sta *entry;
	int nbr_rssi = 0;

	cntlr_dbg("%s(): received: %s\n", __func__, (char *)resp);
	strtob(resp, len, rbytes);
	info = (struct cmd_monitor_sta *)rbytes;
	/* TODO: info->rssi[0..3] */
	nbr_rssi = (info->rssi[0] > 0) ? info->rssi[0] - 256 : info->rssi[0];
	info->seen = ntohl(info->seen);

	if (hwaddr_is_zero(info->addr) || nbr_rssi == 0) {
		cntlr_dbg("Invalid GET_MONITOR resp!!!\n");
		return;
	}

	entry = as_lookup(c->as_table, info->addr);
	if (!entry)
		return;

	cntlr_dbg("STA " MACFMT " old best nbr-rssi = %d  nbr-rssi = %d " \
			"seen = %d secs ago\n",
			MAC2STR(entry->hwaddr), entry->best_nbr_rssi,
			nbr_rssi, info->seen);

	if (entry->best_nbr_rssi < nbr_rssi &&
			(info->seen >= 0 && info->seen < 30)) {

		entry->best_nbr_rssi = nbr_rssi;
		memcpy(entry->best_nbr, info->bss, 6);
		cntlr_dbg("STA " MACFMT " better neighbor is " MACFMT \
				" with rssi %d\n",
				MAC2STR(info->addr),
				MAC2STR(entry->best_nbr),
				entry->best_nbr_rssi);
	}
}

static int cntlr_handle_sta_rssi_low(struct controller *c, struct node *sta_n,
					uint8_t *sta, int lowrssi)
{
	struct node *n;
	char sta_macstr[12 + 1] = {0};
	struct active_sta *s_entry;

	if (hwaddr_is_zero(sta))
		return 0;

	s_entry = as_lookup(c->as_table, sta);
	if (!s_entry)
		return -1;

	/* reset lowrssi and best_nbr */
	s_entry->lowrssi = lowrssi;
	s_entry->best_nbr_rssi = -127;
	memset(s_entry->best_nbr, 0, 6);

	/* get this sta's monitored data from other nodes,
	 * if any available.
	 */
	btostr((unsigned char *)sta, 6, sta_macstr);
	list_for_each_entry(n, &c->nodelist, list) {
		if (n == sta_n)
			continue;   /* skip sta's currently assoc'd node */

		cntlr_dbg("Send GET_MONITOR_STA to node (%p:%p)---->\n",
						n, n->uobj[4]);
		CMD(c->comm, c, (void *)n->uobj[4],
				CMD_GET_MONITOR_STA,
				&sta_macstr, sizeof(sta_macstr),
				node_get_monitor_sta, n);
	}

	cntlr_dbg("%s: After doing get monitor sta .......\n", __func__);
	if (hwaddr_is_zero(s_entry->best_nbr))
		return 0;

#define lowrssi_thresh	-65
#define diffrssi	9

	if (lowrssi < lowrssi_thresh &&
		(s_entry->best_nbr_rssi != -127 &&
		 s_entry->best_nbr_rssi - lowrssi >= diffrssi)) {

		/* found a better neighbor for this lowrssi sta */
#define ss_sz	(sizeof(struct cmd_steer_sta) + 6)
		unsigned char sscmd[ss_sz] = {0};
		struct cmd_steer_sta *ss = (struct cmd_steer_sta *)sscmd;
		char sscmd_str[2 * ss_sz + 1] = {0};
		struct node *best_nbr_node;


		/* 1. assoc_control STA on all nodes but the best_nbr node */
		best_nbr_node = get_node_by_bssid(c, s_entry->best_nbr);
		if (best_nbr_node)
			forall_but_node_restrict_sta(c, best_nbr_node, sta);


		/* 2. send steer mandate */
		memcpy(ss->sta, sta, 6);
		ss->num = htonl(1);
		memcpy(ss->nbrs, s_entry->best_nbr, 6);
		btostr(sscmd, ss_sz, sscmd_str);

		cntlr_dbg("CMD_STEER in agent with best nbr +++++++++++>\n");
		cntlr_dbg("Send STEER to node (%p:%p)---->\n",
						sta_n, sta_n->uobj[4]);
		CMD(c->comm, c, (void *)sta_n->uobj[4],
				CMD_STEER, &sscmd_str, sizeof(sscmd_str),
				NULL, NULL);
	}

	return 0;
}

static bool endpoint_hwaddr(struct controller *c, unsigned char *sta)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		if (!memcmp(n->hwaddr, sta, 6))
			return false;
	}

	return true;
}

static void cntlr_handle_assoclist_resp(void *cntlr,
					void *resp,
					int len,
					void *cookie)
{
	struct controller *c = (struct controller *)cntlr;
	struct netif_fhbss *p, *fh = (struct netif_fhbss *)cookie;
	unsigned char rbytes[sizeof(struct cmd_get_assoclist)] = {0};
	unsigned char *bssid = fh->bssid;
	struct cmd_get_assoclist *info;
	bool found = false;
	int i, num_sta;
	struct node *n;

	/* cntlr_dbg("%s(): received: %s\n", __func__, (char *)resp); */
	strtob(resp, len, rbytes);
	info = (struct cmd_get_assoclist *)rbytes;
	num_sta = ntohl(info->num);

	/* TODO: include node pointer in netif_fhbss, so that
	 * we don't have to parse for node from fh.
	 */
	list_for_each_entry(n, &c->nodelist, list) {
		list_for_each_entry(p, &n->fronthaul_iflist, list) {
			if (p == fh) {
				found = true;
				break;
			}
		}
	}

	if (!found)
		n = NULL;

	for (i = 0; i < num_sta; i++) {
		unsigned char *macaddr = &info->sta[6 * i];

		if (!endpoint_hwaddr(c, macaddr))
			continue;

		as_insert(c->as_table, macaddr, bssid);

		if (n) {
			cntlr_dbg("Start Monitoring for STA " MACFMT " ....\n",
						MAC2STR(macaddr));
			cntlr_monitor_sta(c, macaddr, n);
		}
	}
}

/* XXX: now doing for only the first fh-iface of a node */
static void forall_node_get_assoclist(struct controller *c)
{
	struct node *n;
	int ret;

	list_for_each_entry(n, &c->nodelist, list) {
		struct netif_fhbss *p;
		struct cmd_get_assoclist req;
		char reqbuf[2 * sizeof(struct cmd_get_assoclist) + 1] = {0};

		if (list_empty(&n->fronthaul_iflist))
			continue;

		p = list_first_entry(&n->fronthaul_iflist,
				struct netif_fhbss, list);
		if (!p)
			continue;

		memset(&req, 0, sizeof(req));
		strncpy(req.ifname, p->ifname, 16);
		btostr((unsigned char *)&req, sizeof(req), reqbuf);

		ret = CMD(c->comm, c, (void *)n->uobj[4],
				CMD_GET_ASSOCLIST,
				reqbuf, sizeof(reqbuf),
				cntlr_handle_assoclist_resp,
				p);

		if (ret)
			cntlr_dbg("Failed to get assoclist (ret = %d)\n", ret);
	}
}

int invoke_disconnect_sta(struct node *n, struct netif_fhbss *p,
		unsigned char *hwaddr)
{
	struct cmd_disconnect_sta ds = {0};
	char s[2*sizeof(struct cmd_disconnect_sta) + 1] = {0};
	int ret;

	memcpy(ds.hwaddr, hwaddr, sizeof(ds.hwaddr));
	strncpy(ds.iface, p->ifname, 16);

	btostr((unsigned char *)&ds, sizeof(struct cmd_disconnect_sta), s);

	ret = CMD(n->cntlr->comm, n->cntlr, (void *)n->uobj[4],
			CMD_DISCONNECT_STA, s, sizeof(s), NULL, NULL);
	return ret;
}

int invoke_disconnect_sta_by_bssid(struct controller *c, unsigned char *bssid,
						unsigned char *hwaddr)
{
	int ret = 0;
	struct node *n;
	struct netif_fhbss *p;

	n = get_node_by_bssid(c, bssid);
	if (!n)
		return -1;

	list_for_each_entry(p, &n->fronthaul_iflist, list) {
		if (memcmp(bssid, p->bssid, 6))
			continue;

		invoke_disconnect_sta(n, p, hwaddr);

		break;
	}

	return ret;
}


static void disconnect_repeated_macs(struct controller *c, struct node *n,
							unsigned char *sta)
{
	struct active_sta *as;
	int hidx = as_hash(sta);

	hlist_for_each_entry(as, &c->as_table[hidx], hlist) {
		if (as->hwaddr[3] ^ sta[3] ||
				as->hwaddr[4] ^ sta[4] ||
				as->hwaddr[5] ^ sta[5])
			continue;

		if (as->hwaddr[1] != n->mobility_domain[0] ||
				as->hwaddr[2] != n->mobility_domain[1])
			continue;

		if (!match_oui0((unsigned char *)n->oui0, as->hwaddr, n->ouis))
			continue;

		if (memcmp(sta, as->hwaddr, 6) == 0)
			continue;

		dbg("Disconnecting redundant repeated client " MACFMT "\n",
				MAC2STR(as->hwaddr));

		invoke_disconnect_sta_by_bssid(c, as->bssid, as->hwaddr);
		invoke_disconnect_sta_by_bssid(c, as->old_bssid, as->hwaddr);
	}
}

static int parse_sta_event(struct controller *c, const char *evtype,
						struct blob_attr *msg)
{
	struct netif_fhbss *p;
	char macaddr[18] = {0}, action[64] = {0}, vif[16] = {0};
	unsigned char sta_macaddr[6], bssid[6] = {0};
	bool found = false;
	struct active_sta *as;
	uint32_t lowrssi = 0;
	int rv;
	enum {
		MACADDR,
		ACTION,
		VIF,
		LOWRSSI,
		__POLICY_MAX
	};
	const struct blobmsg_policy sta_policy[__POLICY_MAX] = {
		[MACADDR] = {.name = "macaddr", .type = BLOBMSG_TYPE_STRING},
		[ACTION] = {.name = "action", .type = BLOBMSG_TYPE_STRING},
		[VIF] = {.name = "vif", .type = BLOBMSG_TYPE_STRING},
		[LOWRSSI] = {.name = "lowrssi", .type = BLOBMSG_TYPE_INT32},
	};
	struct blob_attr *tb[__POLICY_MAX];

	char sta_node[128] = {0};
	char *sta_p;
	struct in_addr ipn;
	struct node *n;

	sta_p = strstr(evtype, "wifi.sta");
	snprintf(sta_node, sta_p - evtype, "%s", evtype);
	if (strlen(sta_node) && !inet_aton(sta_node, &ipn)) {
		warn("Invalid 'wifi.sta' prefix: %s\n", sta_node);
		return -1;
	}

	if (strlen(sta_node))
		n = find_node_by_ip(c, sta_node);
	else
		n = find_node_by_ip(c, "127.0.0.1");

	rv = blobmsg_parse(sta_policy, __POLICY_MAX, tb,
			blobmsg_data(msg), blobmsg_len(msg));
	if (rv < 0) {
		cntlr_dbg("Error parsing wifi.sta events!\n");
		goto fail;
	}

	if (!tb[MACADDR] || !tb[VIF] || !tb[ACTION])
		goto fail;

	strncpy(macaddr, blobmsg_get_string(tb[MACADDR]), 17);
	if (hwaddr_aton(macaddr, sta_macaddr) == NULL)
		goto fail;

	strncpy(vif, blobmsg_get_string(tb[VIF]), 15);

	if (tb[LOWRSSI]) {
		lowrssi = blobmsg_get_u32(tb[LOWRSSI]);
		if (lowrssi != 0) {
			cntlr_dbg("Received wifi.sta 'lowrssi' (%d) event " \
					"+++++++++++++>\n", lowrssi);
			return cntlr_handle_sta_rssi_low(c, n, sta_macaddr, lowrssi);
		}
	}

	strncpy(action, blobmsg_get_string(tb[ACTION]), 63);

	/* At this instant when the associated STA is checked to see if it is
	 * backhaul wifi-iface of a node, the nodelist does not include this
	 * STA.
	 * We check again for pure STA from wifi.agent objects' appear/disappear
	 * event handler.
	 */
	if (!endpoint_hwaddr(c, sta_macaddr)) {
		cntlr_dbg("STA %s is NOT a pure STA!\n", macaddr);
		goto fail;
	}

	/* TODO: wifi.sta events should contain bssid too */
	list_for_each_entry(p, &n->fronthaul_iflist, list) {
		if (strncmp(p->ifname, vif, 16) != 0)
			continue;

		memcpy(bssid, p->bssid, 6);
		found = true;
		break;
	}

	if (!found)
		goto fail;

	if (strncmp(action, "disassociated", strlen("disassociated") + 1) == 0) {
		as = as_lookup(c->as_table, sta_macaddr);

		/* if disassociate event came from most recently recorded bssid,
		 * we must have missed the disassociate event from previous one
		 */
		if (as && memcmp(as->bssid, bssid, 6) == 0)
			invoke_disconnect_sta_by_bssid(n->cntlr,
							as->old_bssid,
							as->hwaddr);

		as_clean_entry(c->as_table, sta_macaddr, bssid);
	} else if (strncmp(action, "associated", strlen("associated") + 1) == 0) {
		as = as_lookup(c->as_table, sta_macaddr);
		if (as) {
			if (memcmp(as->bssid, bssid, 6) != 0) {
				struct node *prev_ap;
				char hwaddrstr[12 + 1] = {0};

				/* if entry already exists, it must not have
				 * receieved dissassoc event;
				 * issue disconnect_sta to previous bssid.
				 */
				invoke_disconnect_sta_by_bssid(n->cntlr,
								as->bssid,
								as->hwaddr);

				/* flush from arp table of previous bssid */
				prev_ap = get_node_by_bssid(c, as->bssid);
				if (!prev_ap)
					return -1;

				btostr(as->hwaddr, sizeof(as->hwaddr),
						hwaddrstr);
				CMD(prev_ap->cntlr->comm, prev_ap->cntlr,
					(void *)prev_ap->uobj[4],
					CMD_FLUSH_ARP,
					hwaddrstr, sizeof(hwaddrstr),
					NULL, NULL);
			}
		}

		/* disconnect redundant repeated addresses if real mac is seen
		 * locally, or a repeated mac is seen
		 */
		/* TODO TODO: check this logic.. again */
		if ((sta_macaddr[1] != n->mobility_domain[0] ||
			sta_macaddr[2] != n->mobility_domain[1]) ||
			(sta_macaddr[1] == n->mobility_domain[0] &&
			 sta_macaddr[2] == n->mobility_domain[1] &&
			match_oui0(n->oui0, sta_macaddr, n->ouis))) {

			disconnect_repeated_macs(c, n, sta_macaddr);
		}

		as = as_insert(c->as_table, sta_macaddr, bssid);

		/* instruct agents to start monitoring this sta */
		cntlr_dbg("Start Monitoring for STA " MACFMT " ....\n",
				MAC2STR(sta_macaddr));
		cntlr_monitor_sta(c, sta_macaddr, n);
	}

	as_print(c->as_table);
	return 0;
fail:
	return -1;
}

static void node_event_handler(struct ubus_context *ctx,
					struct ubus_event_handler *ev,
					const char *type,
					struct blob_attr *msg)
{
	struct node *n = container_of(ev, struct node, evh);
	char *str;

	str = blobmsg_format_json(msg, true);
	if (!str)
		return;

	cntlr_dbg("[ &node = %p ] Received event = '%s': %s\n", n, type, str);
	if (strstr(type, "wifi.sta"))
		parse_sta_event(n->cntlr, type, msg);

	/* handle other events as needed */

	free(str);
}

static void system_info_resp_handler(struct ubus_request *req, int type,
						struct blob_attr *msg)
{
	struct node *n = (struct node *)req->priv;
	struct json_object *json_msg;
	char *json_str;

	loud("Response from peer: 0x%x\n", req->peer);
	json_str = blobmsg_format_json(msg, true);
	if (!json_str)
		return;

	json_msg = json_tokener_parse(json_str);
	if (!json_msg)
		goto out_str;

	if (!json_object_is_type(json_msg, json_type_object))
		goto out_json;

	if (n->uobj[0] == req->peer) {
		/* handle resp for system info */
		json_object_object_foreach(json_msg, key, val) {
			if (!strncmp(key, "system", 6)) {
				struct json_object *uptime_obj;

				json_object_object_get_ex(val, "uptime", &uptime_obj);
				if (!uptime_obj &&
					!json_object_is_type(uptime_obj,
							json_type_int)) {
					continue;
				}
				/* TODO - in node data struct */
				/* sys.attr.uptime = json_object_get_int(uptime_obj); */
			} else if (!strncmp(key, "memoryKB", 8)) {
				struct json_object *mtotal_obj, *mfree_obj;
				int mtotal = 0, mfree = 0;

				json_object_object_get_ex(val, "total", &mtotal_obj);
				json_object_object_get_ex(val, "free", &mfree_obj);
				mtotal = json_object_get_int(mtotal_obj);
				mfree = json_object_get_int(mfree_obj);
				/* sys.attr.memfree = mfree * 100 / mtotal; */
			}
		}
	} else if (n->uobj[1] == req->peer) {
		/* handle resp for system load */
		json_object_object_foreach(json_msg, key, val) {
			if (!strncmp(key, "load", 4)) {
				struct json_object *l1_obj, *l5_obj, *l15_obj;

				json_object_object_get_ex(val, "min_1", &l1_obj);
				json_object_object_get_ex(val, "min_5", &l5_obj);
				json_object_object_get_ex(val, "min_15", &l15_obj);
				/* sys.attr.avgcpu_1 = json_object_get_int(l1_obj); */
				/* sys.attr.avgcpu_5 = json_object_get_int(l5_obj); */
				/* sys.attr.avgcpu_15 = json_object_get_int(l15_obj); */
			}
		}
	}

out_json:
	json_object_put(json_msg);
out_str:
	free(json_str);

}

static int get_node_system_info(struct controller *c, struct node *n)
{
	struct blob_buf bb = {};
	int ret;

	blob_buf_init(&bb, 0);
	loud("Request to peer: 0x%x\n", n->uobj[0]);
	ret = ubus_invoke(c->ubus_ctx, n->uobj[0], "info", bb.head,
			system_info_resp_handler, n, 2 * 1000);
	if (ret)
		cntlr_dbg("Failed to get node's sys data1 (ret = %d)\n", ret);
	blob_buf_free(&bb);

	blob_buf_init(&bb, 0);
	loud("Request to peer: 0x%x\n", n->uobj[1]);
	ret = ubus_invoke(c->ubus_ctx, n->uobj[1], "load", bb.head,
			system_info_resp_handler, n, 2 * 1000);
	if (ret)
		cntlr_dbg("Failed to get node's sys data2 (ret = %d)\n", ret);
	blob_buf_free(&bb);

	return ret;
}

static void node_getoui(void *cntlr, void *resp, int len, void *cookie)
{
	unsigned char rbytes[sizeof(struct cmd_get_oui)] = {0};
	struct node *n = (struct node *)cookie;
	struct cmd_get_oui *oui;
	int i;

	strtob(resp, len, rbytes);
	oui = (struct cmd_get_oui *) rbytes;
	memcpy(n->oui0, oui->oui0, sizeof(n->oui0));
	n->ouis = oui->ouis;

	if (n->ouis)
		dbg("Received %d different oui0s\n", n->ouis);
	for (i = 0; i < n->ouis; i++)
		dbg("oui0[%d] = %d\n", i, n->oui0[i]);
}

static void node_getmobid(void *cntlr, void *resp, int len, void *cookie)
{
	struct node *n = (struct node *)cookie;

	strtob(resp, len, n->mobility_domain);
	dbg("Received mobility domain = %02x%02x\n",
			n->mobility_domain[0], n->mobility_domain[1]);
}

static int get_node_oui(struct controller *c, struct in_addr *ipn)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		if (memcmp(ipn, &n->ipaddr, sizeof(struct in_addr)))
			continue;

		CMD(c->comm, c, (void *)n->uobj[4], CMD_GET_OUI, NULL, 0,
				node_getoui, n);
	}

	return 0;
}

static int get_node_mobid(struct controller *c, struct in_addr *ipn)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		if (memcmp(ipn, &n->ipaddr, sizeof(struct in_addr)))
			continue;

		CMD(c->comm, c, (void *)n->uobj[4], CMD_GET_MOBID, NULL, 0,
				node_getmobid, n);
	}

	return 0;
}

static void forall_node_get_repeater_hwmasks(struct controller *c)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		CMD_ASYNC(c->comm, c, (void *)n->uobj[4], CMD_GET_MOBID, NULL,
				0, node_getmobid, n);

		CMD_ASYNC(c->comm, c, (void *)n->uobj[4], CMD_GET_OUI, NULL, 0,
				node_getoui, n);
	}
}

static void forall_node_get_fhinfo(struct controller *c)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		cntlr_dbg("CMD GET_BSSINFO to agent @ (%p) " MACFMT "\n",
				(void *)n->uobj[4], MAC2STR(n->hwaddr));

		CMD_ASYNC(c->comm, c, (void *)n->uobj[4], CMD_GET_BSS_INFO,
					NULL, 0, node_getbssinfo, n);
	}
}


#if 0
static void refresh_node_info(struct uloop_timeout *t)
{
	struct node *n = container_of(t, struct node, refresh_timer);
	struct controller *c = n->cntlr;

	/* get_node_system_info(c, n); */

	/* get_node_wifi_info(c, n); */

	CMD(c->comm, c, (void *)n->uobj[4], CMD_GET_BSS_INFO, NULL, 0,
						node_getbssinfo, n);

	uloop_timeout_set(&n->refresh_timer, NODE_STATS_INTERVAL);
}
#endif

static int update_node(struct controller *c, struct node *n)
{
	char *uobj[] = {
		"router.system", /* info */
		"router.graph",  /* load */
		"router.network", /* clients */
		"wifix", /* radios, status, assoclist, stas, list_neighbor */
		"wifi.agent", /* cmd, ... */
		NULL };
	int j;
	const char *ipstr;

	ipstr = inet_ntoa(n->ipaddr);
	/* update refs to node's (ubus-x) objects */
	for (j = 0; j < MAX_UOBJECTS && uobj[j]; j++) {
		char uobjpath[128] = {0};
		int ret;

		snprintf(uobjpath, 128, "%s%s%s", ipstr,
					strlen(ipstr) ? "/" : "", uobj[j]);
		ret = ubus_lookup_id(c->ubus_ctx, uobjpath, &n->uobj[j]);
		if (ret != UBUS_STATUS_OK) {
			n->uobj[j] = OBJECT_INVALID;
			cntlr_dbg("object '%s' not present!\n", uobjpath);
			continue;
		}
	}
	return 0;
}

static struct node *alloc_node_init(struct controller *c, char *ipstr)
{
	struct node *n;
	char *uobj[] = {
		"router.system", /* info */
		"router.graph",  /* load */
		"router.network", /* clients */
		"wifix", /* radios, status, assoclist, stas, list_neighbor */
		"wifi.agent", /* cmd, ... */
		NULL };
	char *evmask[] = { "wifi*", "client*", NULL };
	char ev[128] = {0};
	int j;


	n = calloc(1, sizeof(struct node));
	if (!n) {
		warn("OOM: node malloc failed!\n");
		return NULL;
	}
	n->cntlr = c;
	/* n->refresh_timer.cb = refresh_node_info; */
	INIT_LIST_HEAD(&n->stalist);
	INIT_LIST_HEAD(&n->fronthaul_iflist);
	n->depth = -1;
	if (ipstr && strlen(ipstr))
		inet_pton(AF_INET, ipstr, &n->ipaddr);
	else
		inet_pton(AF_INET, "127.0.0.1", &n->ipaddr);

	n->scan_supported = true;
	/* get refs to node (ubus-x) objects we are interested in */
	for (j = 0; j < MAX_UOBJECTS && uobj[j]; j++) {
		char uobjpath[128] = {0};
		int ret;

		snprintf(uobjpath, 128, "%s%s%s", ipstr,
					strlen(ipstr) ? "/" : "", uobj[j]);
		ret = ubus_lookup_id(c->ubus_ctx, uobjpath, &n->uobj[j]);
		if (ret != UBUS_STATUS_OK) {
			n->uobj[j] = OBJECT_INVALID;
			cntlr_dbg("object '%s' not present!\n", uobjpath);
			continue;
		}
		cntlr_info("uobj[%d] = @%x\n", j, n->uobj[j]);
	}

	/* setup per node's event handler */
	n->evh.cb = node_event_handler;
	for (j = 0; evmask[j]; j++) {
		snprintf(ev, 128, "%s%s%s", ipstr,
				strlen(ipstr) ? "/" : "", evmask[j]);
		ubus_register_event_handler(c->ubus_ctx, &n->evh, ev);
	}

#if 0	/* disable per node refresh timer, as done from periodic cntlr */
	uloop_timeout_set(&n->refresh_timer, 3000);
#endif
	return n;
}

void free_watchnode_cleanup(struct controller *c, struct watchnode *wn)
{
	uloop_timeout_cancel(&wn->scan_timer);
	uloop_timeout_cancel(&wn->scanres_timer);
	list_del(&wn->list);
	free(wn);
}

void free_node_cleanup(struct controller *c, struct node *n)
{
#if 0
	uloop_timeout_cancel(&n->refresh_timer);
#endif

	ubus_unregister_event_handler(c->ubus_ctx, &n->evh);
	list_flush(&n->fronthaul_iflist, struct netif_fhbss, list);
	free(n);
}

static int topology_add_node(struct controller *c, char *prefix)
{
	struct node *n;
	struct in_addr ipn;

	if (!prefix) {
		cntlr_dbg("%s: prefix = NULL!\n", __func__);
		return -1;
	}

	if (strlen(prefix) && !inet_aton(prefix, &ipn)) {
		cntlr_dbg("Invalid prefix: %s\n", prefix);
		return -1;
	}

	if (strlen(prefix))
		n = find_node_by_ip(c, prefix);
	else
		n = find_node_by_ip(c, "127.0.0.1");

	if (n) {
		/* This node is already in our list.
		 * If the comm path to it is still
		 * alive, then we can discard add.
		 */
		/* TODO: check if uobj[4] is valid? */
		return 0;
	}

	info("Alloc new node ### for ipaddr '%s'\n",
				strlen(prefix) ? prefix : "127.0.0.1");
	n = alloc_node_init(c, prefix);
	if (!n)
		return -1;

	if (strlen(prefix)) {
		struct active_sta *as;

		hwaddr_from_ip(c->cfg.al_bridge, prefix, n->hwaddr);
		info("%s: " MACFMT "\n", __func__, MAC2STR(n->hwaddr));

		/* TODO
		 * if (node_uplink_wifi(c, n->hwaddr))
		 *	n->ul_type = UL_WIFI;
		 */

		/* Remove this backhaul iface macaddr from active STA list */
		as = as_lookup(c->as_table, n->hwaddr);
		if (as)
			as_clean_entry(c->as_table, n->hwaddr, as->bssid);
	} else
		info("%s: (local) " MACFMT "\n", __func__, MAC2STR(n->hwaddr));

	list_add(&n->list, &c->nodelist);
	c->num_nodes++;

	return 0;
}

static int cntlr_cmd_set_channel(struct controller *c,
					void *agent,
					uint32_t ch,
					uint32_t bw)
{
#define sz  (sizeof(struct cmd_param) + 4 + 4)
	unsigned char chbuf[sz] = {0};
	char chbufstr[2 * sz + 1] = {0};
	struct cmd_param_channel {
		struct cmd_param p;
		uint32_t ch;
		uint32_t bw;
	} *pch = (struct cmd_param_channel *)chbuf;

	sprintf(pch->p.type, "%s", "channel");
	pch->p.len = htonl(8);   /* channel, bw */
	pch->ch = htonl(ch);
	pch->bw = htonl(bw);
	btostr(chbuf, sz, chbufstr);
	dbg("cmd_set_param: %s\n", chbufstr);
	CMD(c->comm, c, agent, CMD_SET_PARAM,
			chbufstr, sizeof(chbufstr), NULL, NULL);

	return 0;
}

static void cntlr_radar_exit(struct uloop_timeout *t)
{
	/*TODO: before change channel due to radar, save old chandef.
	 * Restore that chandef upon exit from radar nop.
	 */

#if 0 /* Not setting chandef to auto due to reason above */
	struct controller *c = container_of(t, struct controller, radar_timer);
	struct node *n;


	list_for_each_entry(n, &c->nodelist, list) {
		if (list_empty(&n->fronthaul_iflist))
			continue;

		cntlr_dbg("Sending SET_CHANNEL to node (%p:%p)---->\n",
						n, n->uobj[4]);
		/* auto channel */
		cntlr_cmd_set_channel(c, (void *)n->uobj[4], 0, 80);
	}
#endif
}

static int cntlr_handle_radar_alert(struct controller *c, struct watchnode *wn)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		/* skip watchnode as CMD for it will fail */
		if (!memcmp(n->hwaddr, wn->hwaddr, 6))	/* TODO: verify this */
			continue;

		if (list_empty(&n->fronthaul_iflist))
			continue;

		cntlr_dbg("Sending SET_CHANNEL to node (%p:%p)---->\n",
						n, n->uobj[4]);
		/* switch to a fixed non-dfs channel */
		cntlr_cmd_set_channel(c, (void *)n->uobj[4], 36, 80);
	}

	uloop_timeout_set(&c->radar_timer, 3600 * 1000);
	return 0;
}

static void watchlist_scanres_node_dump(void *cntlr, void *resp, int len,
								void *cookie)
{
	struct controller *c = (struct controller *)cntlr;
	struct watchnode *wn = (struct watchnode *)cookie;
	unsigned char rbytes[sizeof(struct wifi_bss_detail)] = {0};
	struct wifi_bss_detail *bx;
	unsigned char radar_ie[9] = "\xdd\x0b\x00\x22\x07\xdd\x06\xaa\x04";
	int ret;

	/* cntlr_dbg("%s(): received: %s\n", __func__, (char *)resp); */
	strtob(resp, len, rbytes);
	bx = (struct wifi_bss_detail *)rbytes;
	bx->ielen = ntohl(bx->ielen);
	if (!memmem(bx->ie, bx->ielen, radar_ie, sizeof(radar_ie))) {
		cntlr_dbg("radar ie not present\n");
		if (++wn->scan_retry > WATCHNODE_SCAN_RETRY_MAX) {
			free_watchnode_cleanup(c, wn);
			return;
		}

		uloop_timeout_set(&wn->scan_timer, 30 * 1000);
		return;
	}

	info("Node " MACFMT " has detected radar\n", MAC2STR(wn->hwaddr));
	ret = cntlr_handle_radar_alert(c, wn);
	if (!ret)
		free_watchnode_cleanup(c, wn);
}

static void watchlist_scanres_node(struct uloop_timeout *t)
{
	struct watchnode *wn = container_of(t, struct watchnode, scanres_timer);
	struct controller *c = wn->cntlr;
	char bssidstr[12 + 1] = {0};
	struct node *n;
	int ret = 0;

	btostr(wn->fh_bssid, sizeof(wn->fh_bssid), bssidstr);

	list_for_each_entry(n, &c->nodelist, list) {
		/* skip watchnode as CMD for it will fail */
		if (!memcmp(n->hwaddr, wn->hwaddr, 6))	/* TODO: verify this */
			continue;

		if (list_empty(&n->fronthaul_iflist))
			continue;

		cntlr_dbg("Sending GET_SCANRES to node (%p:%p)---->\n",
				n, n->uobj[4]);

		ret = CMD(c->comm, c, (void *)n->uobj[4],
				CMD_GET_SCANRES,
				bssidstr, sizeof(bssidstr),
				watchlist_scanres_node_dump,
				wn);
	}

	if (ret && ++wn->scan_retry < WATCHNODE_SCAN_RETRY_MAX) {
		cntlr_dbg("Will retry-%d watchnode scan\n", wn->scan_retry);
		uloop_timeout_set(&wn->scan_timer, 20 * 1000);
	}
}

static void watchlist_scan_node(struct uloop_timeout *t)
{
	struct watchnode *wn = container_of(t, struct watchnode, scan_timer);
	struct controller *c = wn->cntlr;
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		struct scan_param sp;
		char spbuf[2*sizeof(struct scan_param) + 1] = {0};

		/* skip watchnode as CMD for it will fail */
		if (!memcmp(n->hwaddr, wn->hwaddr, 6))
			continue;

		if (list_empty(&n->fronthaul_iflist))
			continue;

		memset(&sp, 0, sizeof(sp));
		strncpy(sp.ssid, wn->fh_ssid, 33);
		btostr((unsigned char *)&sp, sizeof(sp), spbuf);
		cntlr_dbg("Sending SCAN to node (%p:%p)---->\n",
						n, n->uobj[4]);
		CMD(c->comm, c, (void *)n->uobj[4],
				CMD_SCAN,
				spbuf,
				sizeof(spbuf),
				NULL, NULL);

	}

	uloop_timeout_set(&wn->scanres_timer, 10 * 1000);
}

static int watchlist_del_node(struct controller *c, char *prefix)
{
	struct watchnode *wn, *tmp;
	struct in_addr ipn;

	if (!prefix)
		return -1;

	if (strlen(prefix)) {
		if (!inet_aton(prefix, &ipn)) {
			warn("Invalid node prefix: '%s'\n", prefix);
			return -1;
		}
	} else {
		ipn.s_addr = htonl(INADDR_LOOPBACK);
	}

	list_for_each_entry_safe(wn, tmp, &c->watchlist, list) {
		cntlr_dbg("Watchlist: %u     Find: %u\n",
					wn->ipaddr.s_addr, ipn.s_addr);
		if (!memcmp(&wn->ipaddr, &ipn, sizeof(struct in_addr))) {
			info("deleting node '%s' from watchlist\n",
					strlen(prefix) ? prefix : "local");
			free_watchnode_cleanup(c, wn);
			return 0;
		}
	}

	return -1;
}

static struct watchnode *alloc_watchnode_init(struct controller *c,
					unsigned char *hwaddr, char *ipstr)
{
	struct watchnode *wn;

	wn = calloc(1, sizeof(struct watchnode));
	if (!wn) {
		warn("OOM: watchnode calloc failed!\n");
		return NULL;
	}

	wn->cntlr = c;
	memcpy(wn->hwaddr, hwaddr, 6);
	if (ipstr && strlen(ipstr))
		inet_aton(ipstr, &wn->ipaddr);
	else
		wn->ipaddr.s_addr = htonl(INADDR_LOOPBACK);

	wn->scan_timer.cb = watchlist_scan_node;
	wn->scanres_timer.cb = watchlist_scanres_node;
	gettimeofday(&wn->tv, NULL);
	uloop_timeout_set(&wn->scan_timer, 15 * 1000);

	return wn;
}

static int watchlist_add_node(struct controller *c, char *prefix)
{
	struct node *n;
	struct watchnode *wn, *p;
	struct in_addr ipn;
	struct netif_fhbss *nf;

	if (!prefix) {
		cntlr_dbg("%s: prefix = NULL\n", __func__);
		return -1;
	}

	if (strlen(prefix) && !inet_aton(prefix, &ipn)) {
		warn("Invalid node prefix: %s\n", prefix);
		return -1;
	}

	if (strlen(prefix))
		n = find_node_by_ip(c, prefix);
	else
		n = find_node_by_ip(c, "127.0.0.1");

	if (!n) {
		/* wtf! */
		cntlr_dbg("node '%s' not found. watchlist add failed!\n",
					prefix);
		return -1;
	}

	nf = list_first_entry(&n->fronthaul_iflist, struct netif_fhbss, list);
	if (!nf) {
		cntlr_dbg("fhbss for node " MACFMT " not present\n",
				prefix);
		return 0;
	}

	/* if node not aready in watchlist, create new */
	list_for_each_entry(p, &c->watchlist, list) {
		if (!memcmp(&p->ipaddr, &n->ipaddr, sizeof(struct in_addr))) {
			cntlr_dbg("Alert! '%s' already in watchlist\n", prefix);
			return 0;
		}
	}

	info("Alloc new watchnode for prefix '%s'\n", prefix);
	wn = alloc_watchnode_init(c, n->hwaddr, prefix);
	if (!wn)
		return -1;

	memcpy(wn->fh_bssid, nf->bssid, 6);
	strncpy(wn->fh_ssid, nf->ssid, 33);

	cntlr_dbg("Add node (prefix '%s') to watchlist\n", prefix);
	list_add(&wn->list, &c->watchlist);
	return 0;
}

static int topology_del_node(struct controller *c, const char *prefix)
{
	struct node *n, *tmp;
	struct in_addr ipn;

	if (!prefix)
		return -1;

	if (strlen(prefix)) {
		if (!inet_aton(prefix, &ipn)) {
			warn("Invalid node prefix: '%s'\n", prefix);
			return -1;
		}
	} else {
		ipn.s_addr = htonl(INADDR_LOOPBACK);
	}

	list_for_each_entry_safe(n, tmp, &c->nodelist, list) {
		info("List: %u     Find: %u\n", n->ipaddr.s_addr, ipn.s_addr);
		if (!memcmp(&n->ipaddr, &ipn, sizeof(struct in_addr))) {
			list_del(&n->list);
			c->num_nodes--;
			free_node_cleanup(c, n);
			return 0;
		}
	}

	info("Node '%s' not found in nodelist!\n", prefix);
	return -1;
}

static void build_topology_tree(struct ubus_request *req, int utype,
		struct blob_attr *msg)
{
	struct controller *c = (struct controller *)req->priv;
	struct json_object *json_msg;
	struct json_object *nodes_array;
	char *json_str;
	int i = 0, len = 0;

	json_str = blobmsg_format_json(msg, true);
	if (!json_str)
		return;

	json_msg = json_tokener_parse(json_str);
	if (!json_msg)
		goto out_str;

	if (!json_object_is_type(json_msg, json_type_object))
		goto out_json;

	json_object_object_get_ex(json_msg, "nodes", &nodes_array);
	len = json_object_array_length(nodes_array);
	c->num_nodes = len;

	for (i = 0; i < len; i++) {
		struct node *n;
		struct json_object *n_obj, *n_obj_hwaddr, *n_obj_ipaddr;
		struct json_object *n_obj_ul, *n_obj_depth, *n_obj_type;
		const char *hwstr, *ipstr, *ul_str, *type;
#if 0
		char *uobj[] = {
			"router.system", /* info */
			"router.graph",  /* load */
			"router.network", /* clients */
			"wifix", /* radios, status, assoclist, stas, list_neighbor */
			NULL };
		char *evmask[] = { "wifi*", "client*", NULL };
		char ev[128] = {0};

		n = calloc(1, sizeof(struct node));
		if (!n) {
			err("malloc failed!\n");
			goto out_json;
		}
		n->cntlr = c;
		n->refresh_timer.cb = refresh_node_info;
		INIT_LIST_HEAD(&n->stalist);
		n->depth = -1;
#endif
		n_obj = json_object_array_get_idx(nodes_array, i);
		json_object_object_get_ex(n_obj, "mac", &n_obj_hwaddr);
		json_object_object_get_ex(n_obj, "ip", &n_obj_ipaddr);
		json_object_object_get_ex(n_obj, "depth", &n_obj_depth);
		json_object_object_get_ex(n_obj, "connection_type", &n_obj_ul);
		json_object_object_get_ex(n_obj, "node_type", &n_obj_type);

		hwstr = json_object_get_string(n_obj_hwaddr);
		ipstr = json_object_get_string(n_obj_ipaddr);
		ul_str = json_object_get_string(n_obj_ul);
		type = json_object_get_string(n_obj_type);

		if (!type)
			continue;

		if (strncmp(type, "extender", strlen("extender") + 1)
			&& strncmp(type, "repeater", strlen("repeater") + 1))
			continue;

		n = alloc_node_init(c, (char *)ipstr);
		if (!n) {
			warn("Failed to add node in topology!");
			continue;
		}

		n->depth = json_object_get_int(n_obj_depth);
		hwaddr_aton(hwstr, n->hwaddr);
		/* inet_aton(ipstr, &n->ipaddr); */

		if (ul_str && !strncasecmp(ul_str, "ethernet",
				strlen("ethernet") + 1))
			n->ul_type = NETIF_LINK_ETH;
		else if (ul_str && !strncasecmp(ul_str, "wireless",
				strlen("wireless") + 1))
			n->ul_type = NETIF_LINK_WIFI;

		info("%s: Network Node: " MACFMT " ip = %s\n",
				__func__, MAC2STR(n->hwaddr), ipstr);

#if 0
		/* get refs to node objects we are interested in */
		for (j = 0; uobj[j] && j < MAX_UOBJECTS; j++) {
			char uobjpath[128] = {0};

			snprintf(uobjpath, 128, "%s/%s", ipstr, uobj[j]);
			ubus_lookup_id(c->ubus_ctx, uobjpath, &n->uobj[j]);
			if (n->uobj[j] == 0) {
				n->uobj[j] = OBJECT_INVALID;
				err("object '%s' not present!\n", uobjpath);
				continue;
			}
		}
		n->evh.cb = node_event_handler;
		for (j = 0; evmask[j]; j++) {
			snprintf(ev, 128, "%s/%s", ipstr, evmask[j]);
			ubus_register_event_handler(c->ubus_ctx, &n->evh, ev);
		}
#endif
		list_add(&n->list, &c->nodelist);
		/* trigger time-spaced per-node stats collection */
		/* uloop_timeout_set(&n->refresh_timer, (4 + i++) * 1000); */
	}

out_json:
	json_object_put(json_msg);
out_str:
	free(json_str);
}

static int update_fronthaul_bsslist(struct node *n, struct netif_fhbss *fh)
{
	struct netif_fhbss *p, *new;

	list_for_each_entry(p, &n->fronthaul_iflist, list) {
		if (!memcmp(p->bssid, fh->bssid, 6)) {
			cntlr_dbg("Update fronthaul BSS " MACFMT \
					" for node %s\n", MAC2STR(p->bssid),
					inet_ntoa(n->ipaddr));
			if (!p->ssid[0])
				strncpy(p->ssid, fh->ssid, 33);
			p->bssid_info = fh->bssid_info;
			p->reg = fh->reg;
			p->channel = fh->channel;
			p->phy = fh->phy;
			timestamp_update(&p->tsp);
			return 0;
		}
	}

	/* add new fhbss entry for node */
	new = malloc(sizeof(struct netif_fhbss));
	if (!new) {
		warn("OOM: fhbss entry malloc failed!\n");
		return -1;
	}
	memset(new, 0, sizeof(struct netif_fhbss));
	strncpy(new->ifname, fh->ifname, 16);
	strncpy(new->ssid, fh->ssid, 33);
	memcpy(new->bssid, fh->bssid, 6);
	new->reg = fh->reg;
	new->channel = fh->channel;
	new->phy = fh->phy;
	timestamp_update(&fh->tsp);
	list_add(&new->list, &n->fronthaul_iflist);

	cntlr_dbg("%s: Add fronthaul BSS " MACFMT " for node\n", __func__,
						MAC2STR(new->bssid));
	return 0;
}

static void node_getbssinfo(void *cntlr, void *resp, int len, void *cookie)
{
	/* struct controller *c = (struct controller *)cntlr; */
	struct node *n = (struct node *)cookie;
	struct cmd_get_bss_info *info;
	/* struct node *q; */
	int i;
#define BSSINFO_SZ	sizeof(struct cmd_get_bss_info)
	unsigned char rbytes[BSSINFO_SZ] = {0};

	/* cntlr_dbg("%s(): received: %s\n", __func__, (char *)resp); */
	strtob(resp, len, rbytes);
	info = (struct cmd_get_bss_info *)rbytes;
	info->channel = ntohl(info->channel);
	info->num_bss = ntohl(info->num_bss);

	loud("GET_BSSINFO from %s  >>> num_bss = %d channel = %d bss-ifname =" \
			" %s\n", inet_ntoa(n->ipaddr), info->num_bss,
			info->channel, info->bss[0].ifname);

	if (info->num_bss > MAX_BSSNUM) {
		dbg("GET_BSSINFO num_bss = %d > %d !\n",
				info->num_bss, MAX_BSSNUM);
		return;
	}

	for (i = 0; i < info->num_bss; i++) {
		struct netif_fhbss fh;

		if (hwaddr_is_zero(info->bss[i].bssid)) {
			loud("GET_BSSINFO ret macaddr zero; don't update yet\n");
			continue;
		}
		cntlr_dbg("[%d] Agent  = %s\n", i, inet_ntoa(n->ipaddr));
		cntlr_dbg("[%d] ifname = %s\n", i, info->bss[i].ifname);
		cntlr_dbg("[%d] bssid  = " MACFMT "\n", i,
				MAC2STR(info->bss[i].bssid));
		cntlr_dbg("[%d] ssid   = %s\n", i, info->bss[i].ssid);
		cntlr_dbg("[%d] channel= %d\n", i, info->channel);

		memset(&fh, 0, sizeof(struct netif_fhbss));
		strncpy(fh.ifname, info->bss[i].ifname, 16);
		strncpy(fh.ssid, info->bss[i].ssid, 33);
		memcpy(fh.bssid, info->bss[i].bssid, 6);
		fh.bssid_info = ntohl(info->bss[i].bssid_info);
		fh.channel = info->channel;
		fh.reg = info->bss[i].reg;
		fh.phy = info->bss[i].phy;
		/* fh->capacity = ; */

		update_fronthaul_bsslist(n, &fh);
	}
}

/* #ifndef NODE_STEER_EXCLUDE */
static void forall_node_exclude_steering(struct controller *c)
{
	char macstr[256] = {0}; /* 17 x 15 + '\0' */
	struct node *n;
	int i = 0;

	list_for_each_entry(n, &c->nodelist, list) {
		char tmp[18] = {0};

		if (hwaddr_is_zero(n->hwaddr))
			continue;

		hwaddr_ntoa(n->hwaddr, tmp);
		memcpy(&macstr[i*17], tmp, 17);
		if (++i > 14)
			break;
	}

	if (i == 0)
		return;

	list_for_each_entry(n, &c->nodelist, list) {
		if (hwaddr_is_zero(n->hwaddr))
			cntlr_dbg("Cntlr: CMD_STEER_EXCLUDE to agent @[local]" \
					" --->>\n");
		else
			cntlr_dbg("Cntlr: CMD_STEER_EXCLUDE to agent " \
					" @["MACFMT"] --->>\n",
					MAC2STR(n->hwaddr));

		CMD(c->comm, c, (void *)n->uobj[4], CMD_STEER_EXCLUDE,
				macstr, i*17, NULL, NULL);
	}
}
/* #endif */

static void forall_node_trigger_scan(struct controller *c)
{
	struct node *n;

	list_for_each_entry(n, &c->nodelist, list) {
		if (n->scan_supported) {
			CMD(c->comm, c, (void *)n->uobj[4],
					CMD_SCAN, NULL, 0, NULL, NULL);
		}
	}
}

static void perform_tasks_topology_init(struct controller *c)
{
	//forall_node_exclude_steering(c);
	forall_node_get_fhinfo(c);
	forall_node_get_repeater_hwmasks(c);
	forall_node_get_assoclist(c);

#if 0	/* Testing - Assoc control */
{
	struct cmd_assoc_control asc;
	unsigned char sta[6] = "\xd8\x32\xe3\x4d\x35\xd2";

	list_for_each_entry(n, &c->nodelist, list) {
		cntlr_dbg("Cntlr: Sending CMD_ASSOC_CONTROL to '" MACFMT \
				"' --->>\n", MAC2STR(n->hwaddr));
		memset(&asc, 0, sizeof(asc));
		asc.len = sizeof(asc);
		asc.enable = 1;
		asc.duration = 300;
		asc.num = 1;
		memcpy(asc.stas, sta, 6);
		CMD(c->comm, c, (void *)n->uobj[4], CMD_ASSOC_CONTROL,
				&asc,
				sizeof(asc),
				NULL);
	}
}
#endif
}

static void perform_tasks_topology_change(struct controller *c)
{
	forall_node_exclude_steering(c);
	forall_node_trigger_scan(c);
	forall_node_get_fhinfo(c);
}

static void cntlr_ubusx_event_handler(struct ubus_context *ctx,
				      struct ubus_event_handler *ev,
				      const char *type,
				      struct blob_attr *msg)
{
	struct controller *c = container_of(ev, struct controller, ubusx_ev);
	const struct blobmsg_policy policy = { "path", BLOBMSG_TYPE_STRING };
	bool add = false, del = false;
	/* bool wifi_sta = false; */
	struct blob_attr *attr;
	char node[128] = {0};
	const char *path;
	char *p;

	add = !strcmp(type, "ubus.object.add");
	del = !strcmp(type, "ubus.object.remove");
	/* wifi_sta = strstr(type, "wifi.sta") != NULL; */

	if (!add && !del) {
#if 0	/* 'wifi.sta' events handled through per-node handler */
		if (wifi_sta) {
			parse_sta_event(c, type, msg);
			return;
		}
#endif
		cntlr_dbg("Unhandled event: '%s'\n", type);
		return;
	}

	blobmsg_parse(&policy, 1, &attr, blob_data(msg), blob_len(msg));
	if (!attr)
		return;

	path = blobmsg_data(attr);

	if (add) {
		if (!strncmp(path, map_plugin, strlen(map_plugin))) {
			/* TODO: how to handle failure? */
			mapclient_subscribe_for_cmdus(c);
		}
	}
}

static void cntlr_ieee1905_cmdu_event_handler(void *cntlr,
		struct blob_attr *msg)
{
	static const struct blobmsg_policy cmdu_attrs[6] = {
		[0] = { .name = "type", .type = BLOBMSG_TYPE_INT16 },
		[1] = { .name = "mid", .type = BLOBMSG_TYPE_INT16 },
		[2] = { .name = "ifname", .type = BLOBMSG_TYPE_STRING },
		[3] = { .name = "source", .type = BLOBMSG_TYPE_STRING },
		[4] = { .name = "origin", .type = BLOBMSG_TYPE_STRING },
		[5] = { .name = "cmdu", .type = BLOBMSG_TYPE_STRING },
	};
	struct controller *c = (struct controller *)cntlr;
	char in_ifname[16] = {0};
	struct blob_attr *tb[6];
	char src[18] = { 0 }, src_origin[18] = { 0 };
	uint8_t *tlv = NULL;
	char *tlvstr = NULL;
	uint16_t type;
	uint8_t srcmac[6], origin[6];
	uint16_t mid = 0;
	int len = 0;
	sigset_t waiting_mask;

	sigpending(&waiting_mask);
	if (sigismember(&waiting_mask, SIGINT) ||
			sigismember(&waiting_mask, SIGTERM))
		return;

	blobmsg_parse(cmdu_attrs, 6, tb, blob_data(msg), blob_len(msg));

	if (!tb[0] || !tb[1])
		return;

	if (tb[0]) {
		type = (uint16_t)blobmsg_get_u16(tb[0]);
		if (type < 0 || !is_cmdu_for_us(c, type))
			return;
	}

	if (tb[1])
		mid = (uint16_t)blobmsg_get_u16(tb[1]);


	if (tb[2])
		strncpy(in_ifname, blobmsg_data(tb[2]), 15);

	if (tb[3]) {
		strncpy(src, blobmsg_data(tb[3]), 17);
		hwaddr_aton(src, srcmac);
	}

	if (tb[4]) {
		strncpy(src_origin, blobmsg_data(tb[4]), 17);
		hwaddr_aton(src_origin, origin);
	}


	if (tb[5]) {
		len = blobmsg_data_len(tb[5]) - 16;

		tlvstr = calloc(1, len + 1);

		if (!tlvstr)
			return;

		strncpy(tlvstr, (blobmsg_data(tb[5]) + 16), len);
		len = (len - 1) / 2;
		tlv = calloc(1, len);
		if (!tlv) {
			free(tlvstr);
			return;
		}

		strtob(tlvstr, len, tlv);
		free(tlvstr);
	}
	cntlr_handle_map_event(c, type, mid, in_ifname, srcmac, origin, tlv, len);

	if (tlv)
		free(tlv);
}

static int cntlr_register_events(struct controller *c)
{
#if 0
	if (c->topology != OBJECT_INVALID) {
		cntlr_dbg("Setting up event handler for 'topology' events\n");
		ubus_register_event_handler(c->ubus_ctx, &c->ubus_ev,
				"topology.*");
	}
#endif
	cntlr_dbg("Setting up bus event handlers...\n");

	c->ubusx_ev.cb = cntlr_ubusx_event_handler;
	ubus_register_event_handler(c->ubus_ctx, &c->ubusx_ev,
			"ubus.object.add");
	ubus_register_event_handler(c->ubus_ctx, &c->ubusx_ev,
			"ubus.object.remove");

	return 0;
}

static int ubus_call_object(struct controller *c, uint32_t obj,
		const char *method,
		void (*response_cb)(struct ubus_request *, int, struct blob_attr *),
		void *priv)
{
	struct blob_buf bb = {};
	int ret;

	blob_buf_init(&bb, 0);
	ret = ubus_invoke(c->ubus_ctx, obj, method, bb.head,
				response_cb, priv, 2 * 1000);
	if (ret) {
		err("Failed to get '%s' (ret = %d)\n", method, ret);
		blob_buf_free(&bb);
		return -1;
	}

	blob_buf_free(&bb);
	return 0;
}

static uint32_t ubus_get_object(struct ubus_context *ctx, const char *name)
{
	uint32_t id;
	int status;

	status = ubus_lookup_id(ctx, name, &id);
	if (status != UBUS_STATUS_OK) {
		err("object '%s' not present!\n", name);
		return -1;
	}

	return id;
}

/* This function will also be called from topology change event */
static int get_topology(struct controller *c)
{
	struct blob_buf bb = {};
	int ret;

	blob_buf_init(&bb, 0);
	ret = ubus_invoke(c->ubus_ctx, c->topology, "tree", bb.head,
			build_topology_tree, c, 2 * 1000);
	if (ret) {
		cntlr_dbg("Failed to get topology tree (ret = %d)\n", ret);
		blob_buf_free(&bb);
		return -1;
	}

	blob_buf_free(&bb);
	return 0;
}

static void uobjx_lookup(struct ubus_context *ctx,
				struct ubus_object_data *obj, void *priv)
{
	struct controller *c = priv;
	const char *token = "wifi.agent";
	char *p;

	p = strstr(obj->path, token);
	if (p != NULL) {
		char node[128] = {0};

		snprintf(node, p - obj->path, "%s", obj->path);
		topology_add_node(c, node);
	}
}

static int enumerate_topology_indirect(struct controller *c)
{
	const char *prefix = NULL;

	ubus_lookup(c->ubus_ctx, prefix, uobjx_lookup, c);

	return 0;
}

static uint32_t ubus_get_topology_object(struct ubus_context *ctx)
{
	uint32_t id;
	int status;

	status = ubus_lookup_id(ctx, "topology", &id);
	if (status != UBUS_STATUS_OK) {
		warn("object 'topology' not present!\n");
		return OBJECT_INVALID;
	}

	return id;
}

static void cntlr_signal_periodic_run(struct uloop_timeout *t)
{
	struct controller *c = container_of(t, struct controller, signal_handler);
	sigset_t waiting_mask;

	sigpending(&waiting_mask);

	if (sigismember(&waiting_mask, SIGINT)) {
		dbg("|%s:%d| Received SIGINT, terminating\n", __func__, __LINE__);
		signal(SIGINT, SIG_IGN);
		cntlr_terminate(c);
	}

	if (sigismember(&waiting_mask, SIGTERM)) {
		dbg("|%s:%d| Received SIGSTP, terminating\n", __func__, __LINE__);
		signal(SIGTERM, SIG_IGN);
		cntlr_terminate(c);
	}

	if (sigismember(&waiting_mask, SIGHUP)) {
		uint8_t diff;

		dbg("|%s:%d| Received SIGHUP, reload config\n", __func__, __LINE__);

		signal(SIGHUP, SIG_IGN);

		diff = cntlr_config_reload(&c->cfg);
		if (diff & CONFIG_DIFF_CREDENTIALS || diff & CONFIG_DIFF_VLAN) {
			struct cmdu_buff *cmdu;
			uint8_t origin[6] = {0x01, 0x80, 0xc2, 0x00, 0x00, 0x13};

			trace("Config changed, triggering renew!\n");
			cmdu = cntlr_gen_ap_autoconfig_renew(c, origin);
			if (cmdu) {
				send_cmdu(c, cmdu);
				cmdu_free(cmdu);
			}
		} else if (diff & (CONFIG_DIFF_AGENT_POLICY | CONFIG_DIFF_AGENT_POLICY_CNT)) {
			struct agent_policy *p;
			struct cmdu_buff *cmdu;
			int num_radio = 1;
			int num_bk = 1;

			/* TODO/CLEANUP:
			 * as of now, no information is being stored about
			 * the specific agent's radios & BSS,
			 * Also few information i.e. exclude stalist,
			 * rcpi/util threshold is sent along with
			 * 17.2.11 & 17.2.12 tlv.
			 * So for now, dummy radio id & bss id is being used for this purpose.
			 * ((later on radio id & bss id info for specific agent
			 * will be stored using in Topology Response CMDU.))
			 */
			uint8_t radio_id[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
			uint8_t bk_id[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

			trace("agent policy config changed\n");

			/* send the policy config cmdu to the marked agent */
			list_for_each_entry(p, &c->cfg.policylist, list) {
				if ((diff & CONFIG_DIFF_AGENT_POLICY) && !p->is_policy_diff)
					continue;

				cmdu = cntlr_gen_policy_config_req(c, p, num_radio,
						radio_id, num_bk, bk_id);
				if (cmdu) {
					send_cmdu(c, cmdu);
					cmdu_free(cmdu);
				}

				/* reset is_policy_diff to false; */
				p->is_policy_diff = false;
			}
		}
	}

	uloop_timeout_set(&c->signal_handler, 1 * 1000);
}


static void cntlr_periodic_run(struct uloop_timeout *t)
{
	struct controller *c = container_of(t, struct controller, heartbeat);

	enumerate_topology_indirect(c);

	cntlr_log_nodes(c);

	forall_node_get_fhinfo(c);   /* replaced from per-node refresh bss */

	/* TODO: update only when a node is added or removed */
	forall_node_update_neighbors(c);

	uloop_timeout_set(&c->heartbeat, 10 * 1000);
}

static void cntlr_start(struct uloop_timeout *t)
{
	struct controller *c = container_of(t, struct controller, start_timer);

	if (c->state == CNTLR_INIT) {
		c->state = CNTLR_START;
		cntlr_publish_object(c, "map.controller");
	}
}

static void cntlr_discovery(struct uloop_timeout *t) /* make into periodic uloop */
{
	struct controller *c = container_of(t, struct controller, discovery_timer);
	struct cmdu_buff *cmdu;

	cmdu = cntlr_gen_ap_autoconfig_search(c, 0x02, 0x00);
	if (!cmdu)
		return;

	c->mid_2g = send_cmdu(c, cmdu);
	cmdu_free(cmdu);

	cmdu = cntlr_gen_ap_autoconfig_search(c, 0x02, 0x01);
	if (!cmdu)
		return;

	c->mid_5g = send_cmdu(c, cmdu);
	cmdu_free(cmdu);

	uloop_timeout_set(t, 180 * 1000);
}

static void parse_almac(struct ubus_request *req, int type,
		struct blob_attr *msg)
{
	struct controller *c = (struct controller *)req->priv;
	struct blob_attr *tb[1];
	static const struct blobmsg_policy ieee_attrs[1] = {
		[0] = { .name = "ieee1905id", .type = BLOBMSG_TYPE_STRING },
	};

	blobmsg_parse(ieee_attrs, 1, tb, blob_data(msg), blob_len(msg));

	if (tb[0]) {
		char *mac;

		mac = blobmsg_get_string(tb[0]);
		hwaddr_aton(mac, c->almac);
		dbg("almac = " MACFMT "\n", MAC2STR(c->almac));
	}
}

static void mapclient_sub_remove_cb(struct ubus_context *ctx,
				    struct ubus_subscriber *sub,
				    uint32_t obj)
{
	struct controller *c = container_of(sub, struct controller, sub);

	trace("Object 0x%x no longer present\n", obj);
	c->subscribed = false;
}

static int mapclient_sub_cb(struct ubus_context *ctx, struct ubus_object *obj,
			    struct ubus_request_data *req, const char *type,
			    struct blob_attr *msg)
{
	struct ubus_subscriber *s = container_of(obj, struct ubus_subscriber, obj);
	struct controller *c = container_of(s, struct controller, sub);
	char *str;

	str = blobmsg_format_json(msg, true);
	trace("Received notification '%s': %s\n", type, str);

	cntlr_ieee1905_cmdu_event_handler(c, msg);

	free(str);
	return 0;
}

static int mapclient_subscribe(struct controller *a, uint32_t oid)
{
	int ret;

	/* register mapclient as a subscriber with ubus */
	a->sub.cb = mapclient_sub_cb;
	a->sub.remove_cb = mapclient_sub_remove_cb;

	ret = ubus_register_subscriber(a->ubus_ctx, &a->sub);
	if (ret) {
		trace("Failed to register sub: %s\n", ubus_strerror(ret));
		return -1;
	}


	/* now subscribe to events from map plugin over passed oid */
	ret = ubus_subscribe(a->ubus_ctx, &a->sub, oid);
	if (ret) {
		trace("Failed to subscribe: %s\n", ubus_strerror(ret));
		return -1;
	}

	a->subscribed = true;
	return 0;
}

static void register_cb(struct ubus_request *req, int type, struct blob_attr *msg)
{
	struct controller *priv = (struct controller *)req->priv;
	const struct blobmsg_policy pol[1] = {
		[0] = { .name = "oid", .type = BLOBMSG_TYPE_INT32 },
	};
	struct blob_attr *tb[1];


	blobmsg_parse(pol, 1, tb, blob_data(msg), blob_len(msg));

	if (tb[0]) {
		uint32_t oid = blobmsg_get_u32(tb[0]);

		trace("Response ID: %u\n", oid);
		mapclient_subscribe(priv, oid);
	}
}

static void mapclient_subscribe_for_cmdus(struct controller *c)
{
	char data[2 * sizeof(struct map_module) + 1] = {0};
	int ret;
	uint32_t map_id;
	struct blob_buf bb = {};
	struct map_module m = {
		.id = 0x22222222,
		.process_cmdu_funcname = "mapclient_process_cmdu",
	};

	map_prepare_cmdu_mask(m.cmdu_mask,
			CMDU_TYPE_TOPOLOGY_DISCOVERY,
			CMDU_TYPE_TOPOLOGY_NOTIFICATION,
			CMDU_TYPE_TOPOLOGY_QUERY,
			CMDU_TYPE_TOPOLOGY_RESPONSE,
			CMDU_TYPE_VENDOR_SPECIFIC,
			CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH,
			CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE,
			CMDU_TYPE_AP_AUTOCONFIGURATION_WSC,
			CMDU_1905_ACK,
			CMDU_BEACON_METRICS_RESPONSE,
			CMDU_AP_METRICS_RESPONSE,
			CMDU_ASSOC_STA_LINK_METRICS_RESPONSE,
			CMDU_CHANNEL_SCAN_REQUEST,
			CMDU_CHANNEL_SCAN_REPORT,
			CMDU_CLIENT_DISASSOCIATION_STATS,
			CMDU_ASSOCIATION_STATUS_NOTIFICATION,
			CMDU_BACKHAUL_STA_CAPABILITY_QUERY,
			CMDU_BACKHAUL_STA_CAPABILITY_REPORT,
			CMDU_CHANNEL_PREFERENCE_REPORT,
			CMDU_CLIENT_STEERING_BTM_REPORT,
			CMDU_STEERING_COMPLETED,
			CMDU_CHANNEL_SELECTION_RESPONSE,
			CMDU_OPERATING_CHANNEL_REPORT,
			CMDU_AP_CAPABILITY_QUERY,
			CMDU_AP_CAPABILITY_REPORT,
			CMDU_CLIENT_CAPABILITY_REPORT,
			CMDU_HIGHER_LAYER_DATA,
			-1);

	trace("<----------------------------------- %s\n", __func__);

	for (;;) {
		int ret;

		ret = ubus_lookup_id(c->ubus_ctx, map_plugin, &map_id);
		if (!ret)
			break;

		trace("%s not up yet, sleeping for 2s!\n", map_plugin);
		sleep(2);
	}

	c->map_oid = map_id;

	/* register as client to the map module */
	blob_buf_init(&bb, 0);
	blobmsg_add_string(&bb, "module", "mapcontroller");
	btostr((unsigned char *)&m, sizeof(struct map_module), data);
	blobmsg_add_string(&bb, "data", data);
	ret = ubus_invoke(c->ubus_ctx, c->map_oid, "register", bb.head, register_cb,
			  c, 1000);
	if (ret) {
		trace("Failed to 'register' with %s (err = %s)\n",
			map_plugin, ubus_strerror(ret));
	}

	blob_buf_free(&bb);

	return;
}

int start_controller(void)
{
	struct controller *c;
	struct ubus_context *ctx;
	uint32_t ieee1905_obj;
	/* struct ubus_event_handler *ev; */
	sigset_t base_mask;

	sigemptyset(&base_mask);
	sigaddset(&base_mask, SIGINT);
	sigaddset(&base_mask, SIGTERM);
	sigaddset(&base_mask, SIGHUP);

	sigprocmask(SIG_SETMASK, &base_mask, NULL);
	set_sighandler(SIGPIPE, SIG_IGN);

	c = calloc(1, sizeof(struct controller));
	if (!c)
		return -1;

	cntlr_dbg("Starting wifi_cntlr... (&cntlr = %p)\n", c);

	uloop_init();
	if (comm_create(&c->comm) != 0) {
		err("Failed to create comm interface\n");
		free(c);
		return -1;
	}
#if 1	// TODO: remove once event_loop is implemented
	ctx = ubus_connect(ubus_socket);
	if (!ctx) {
		err("Failed to connect to ubus\n");
		free(c);
		return -1;
	}
	c->ubus_ctx = ctx;
#endif
	c->topology = OBJECT_INVALID;
	INIT_LIST_HEAD(&c->nodelist);
	INIT_LIST_HEAD(&c->watchlist);
	as_init_table(&c->as_table);
	ubus_add_uloop(ctx);

	for (;;) {
		int ret;

		ret = ubus_lookup_id(c->ubus_ctx, "ieee1905", &ieee1905_obj);
		if (!ret)
			break;

		trace("%s not up yet, sleeping for 2s!\n", map_plugin);
		sleep(2);
	}

	ubus_call_object(c, ieee1905_obj, "info", parse_almac, c);

	cntlr_config_defaults(c, &c->cfg);
	cntlr_config_reload(&c->cfg);

	if (!c->cfg.enabled)
		goto out_exit;

	c->topology = ubus_get_topology_object(c->ubus_ctx);
	info("topology object: %d\n", c->topology);
	if (c->topology != OBJECT_INVALID) {
		get_topology(c);
	} else {
		warn("topologyd may not be running!\n");

#ifdef CONFIG_USE_UBUSX
		/* S-tree of the topology is not available. However, from the
		 * available ubus(x) router/wifi objects, we should be able to
		 * build an unordered list of the nodes in the network.
		 */
		enumerate_topology_indirect(c);
#else
		goto out_exit;
#endif
	}

	perform_tasks_topology_init(c);
	cntlr_register_events(c);

	c->state = CNTLR_INIT;
	c->discovery_timer.cb = cntlr_discovery;
	c->start_timer.cb = cntlr_start;
	c->heartbeat.cb = cntlr_periodic_run;
	c->radar_timer.cb = cntlr_radar_exit;
	c->signal_handler.cb = cntlr_signal_periodic_run;

	uloop_timeout_set(&c->heartbeat, 5 * 1000);
	uloop_timeout_set(&c->discovery_timer, 0);
	uloop_timeout_set(&c->start_timer, waitext ? 5 * 1000 : 0);
	uloop_timeout_set(&c->signal_handler, 5 * 1000);
#if 0
	cntlr_publish_object(c, "map.controller");
#endif

	mapclient_subscribe_for_cmdus(c);


	uloop_run();
out_exit:
	/* ubus_unregister_event_handler(ctx, ev); */
	/* cntlr_remove_object(ctx); */
	uloop_done();
	cntlr_terminate(c);

	return 0;
}
