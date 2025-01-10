/*
 * Copyright (C) 2025 IOPSYS Software Solutions AB. All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <net/if_arp.h>
#include <pthread.h>
#include <inttypes.h>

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

#include <cmdu.h>
#include <i1905_wsc.h>
#ifdef CONTROLLER_SYNC_DYNAMIC_CNTLR_CONFIG
#include <cntlrsync.h>
#endif
#include <1905_tlvs.h>
#include <easymesh.h>
#include <map_module.h>

#include <wifidefs.h>
#include "wifi_dataelements.h"

#include "timer.h"
#if (EASYMESH_VERSION > 2)
#ifdef USE_LIBDPP
#include <dpp_api.h>
#endif
#include "dpp.h"
#endif

#include "utils/utils.h"
#include "utils/debug.h"
#include "utils/liblist.h"
#include "backhaul_topology.h"
#include "config.h"
#include "sta.h"
#include "steer.h"
#include "cntlr.h"
#include "steer.h"
#include "scan.h"
#include "cntlr_ubus.h"

#include "cntlr_map_debug.h"
#include "cntlr_cmdu.h"
#include "cntlr_tlv.h"
#include "wifi_opclass.h"
#include "cntlr_map.h"


void cntlr_scan_caps_opclass_dump(struct wifi_radio_scan_capabilities *scan_caps)
{
	int i, j;

	dbg(">>> scan caps: opclass num: %d\n", scan_caps->opclass.num_opclass);
	for (i = 0; i < scan_caps->opclass.num_opclass; i++) {
		dbg("opclass: %u\n", scan_caps->opclass.opclass[i].id);
		for (j = 0; j < scan_caps->opclass.opclass[i].num_channel; j++) {
			dbg("\tchan %u\n", scan_caps->opclass.opclass[i].channel[j].channel);
		}
	}
	dbg("<<<\n");
}

/* Issue initial channel scan based upon received scan capabilities */
void cntlr_initial_channel_scan_from_caps(struct controller *c, struct node *n,
		uint8_t (*macs)[6], int num_radio)
{
	trace("%s: --->\n", __func__);

	struct scan_req_data srd = {};
	struct netif_radio *r = NULL;
	int i;

	for (i = 0; i < num_radio; i++) {
		r = cntlr_find_radio_in_node(c, n, macs[i]);
		if (!r)
			/* no such radio - try next */
			continue;

		/* TODO: improve by scanning when newest tsp gets old enough */

		/* There're no scan results - mark for initial channel scan */
		if (list_empty(&r->radio_el->scanlist)) {
			int j;

			if (r->radio_el->scan_caps.boot_only)
				srd.is_fresh_scan = false;
			else
				srd.is_fresh_scan = true;

			/* TODO: utilize scan_caps's impact */

			memcpy(&srd.radios[srd.num_radio].radio_mac,
					r->radio_el->macaddr,
					6);

			/* limitation of bottom layers - only one opclass can be scanned */
			if (r->radio_el->scan_caps.opclass.num_opclass > 1)
				warn("%s: only first opclass from the caps will get scanned\n", __func__);
			srd.radios[srd.num_radio].num_opclass = 1;
			srd.radios[srd.num_radio].opclasses[0].classid =
				r->radio_el->scan_caps.opclass.opclass[0].id;

			srd.radios[srd.num_radio].opclasses[0].num_channel =
				r->radio_el->scan_caps.opclass.opclass[0].num_channel;

			for (j = 0; j < r->radio_el->scan_caps.opclass.opclass[0].num_channel; j++) {
				srd.radios[srd.num_radio].opclasses[0].channels[j] =
					r->radio_el->scan_caps.opclass.opclass[0].channel[j].channel;
			}

			srd.num_radio++;
		}
	}
	/* Issue channel scan for all radios at once */
	cntlr_send_channel_scan_request(c, n->almacaddr, &srd);
}

/* Check Channel Scan Capabilities TLV */
int cntlr_parse_radio_scan_caps(struct controller *c, struct node *n,
		struct tlv *t)
{
	struct tlv_channel_scan_capability *tlv;
	uint8_t *tv_data;
	int i, j, k, offset = 0;
	uint8_t radio_id[MAX_NUM_RADIO][6] = {};
	int num_radio = 0;

	tlv = (struct tlv_channel_scan_capability *)t->data;
	tv_data = (uint8_t *)tlv;

	offset += sizeof(*tlv); /* num_radio */

	for (i = 0; i < tlv->num_radio; i++) {
		struct netif_radio *nr;
		struct wifi_radio_scan_capabilities caps;
		struct channel_scan_capability_radio *csr =
			(struct channel_scan_capability_radio *)&tv_data[offset];

		caps.boot_only = !!(csr->cap & SCAN_CAP_ON_BOOT_ONLY);
		caps.impact = !!(csr->cap & SCAN_CAP_IMPACT);
		caps.interval = csr->min_scan_interval;

		caps.opclass.num_opclass = csr->num_opclass;

		offset += sizeof(*csr); /* radio, cap, min_scan_interval, num_opclass */

		for (j = 0; j < csr->num_opclass; j++) {
			struct channel_scan_capability_opclass *opc =
				(struct channel_scan_capability_opclass *)&tv_data[offset];

			caps.opclass.opclass[j].id = opc->classid;
			caps.opclass.opclass[j].num_channel = opc->num_channel;

			offset += sizeof(*opc); /* classid & num_channel */

			for (k = 0; k < opc->num_channel; k++) {
				caps.opclass.opclass[j].channel[k].channel = opc->channel[k];
			}

			offset += opc->num_channel;
		}

		/* scan capabilities debug dump */
		cntlr_scan_caps_opclass_dump(&caps);

		nr = cntlr_find_radio_in_node(c, n, csr->radio);
		if (!nr)
			/* no such radio - try next */
			continue;

		/* updt caps: no pointers - let the compiler optimize */
		nr->radio_el->scan_caps = caps;


		/* put addr into an array of radio MACs to be scanned */
		if (c->cfg.initial_channel_scan)
			memcpy(&radio_id[num_radio],
					nr->radio_el->macaddr,
					6);

		num_radio++;
	}

	/* issue a channel scan on reported radios */
	if (c->cfg.initial_channel_scan)
		cntlr_initial_channel_scan_from_caps(c, n, radio_id, num_radio);

	return 0;
}


struct wifi_scanres_element *find_scanres_el(struct controller *c,
		uint8_t *radio, char *timestamp)
{
	struct netif_radio *r = NULL;
	struct wifi_scanres_element *b = NULL;

	r = cntlr_find_radio(c, radio);
	if (!r)
		return NULL;

	if (list_empty(&r->radio_el->scanlist))
		return NULL;

	list_for_each_entry(b, &r->radio_el->scanlist, list) {
		if (!strncmp(timestamp, b->tsp, strlen(timestamp)))
			return b;
	}

	return NULL;
}

struct wifi_scanres_element *get_scanlist_element(struct controller *c,
		uint8_t *radio, char *timestamp)
{
	trace("%s: --->\n", __func__);

	struct wifi_scanres_element *b = NULL;
	struct netif_radio *r;

	/* Reuse element if data from same radio and time */
	b = find_scanres_el(c, radio, timestamp);
	if (!b) {
		r = cntlr_find_radio(c, radio);
		if (!r)
			return NULL;

		b = calloc(1, sizeof(*b));
		if (!b)
			return NULL;

		/* Keep only SCANRES_MAX_NUM results per radio */
		if (r->radio_el->num_scanresult >= SCANRES_MAX_NUM) {
			struct wifi_scanres_element *el = NULL;

			/* remove oldest (fifo queue) element */
			el = list_first_entry(&r->radio_el->scanlist, struct wifi_scanres_element, list);
			if (el) {
				if (!cntlr_radio_clean_scanlist_el(el))
					r->radio_el->num_scanresult--;
			}
		}

		/* add new element (to fifo queue) */
		list_add_tail(&b->list, &r->radio_el->scanlist);
		r->radio_el->num_scanresult++;

		strncpy(b->tsp, timestamp, sizeof(b->tsp) - 1);

		/* Initialize opclass list for the measurement */
		INIT_LIST_HEAD(&b->opclass_scanlist);
	}

	return b;
}

int add_scanres_element(struct controller *c,
		struct tlv_channel_scan_result *tlv, char *timestamp)
{
	trace("%s: --->\n", __func__);

	struct wifi_scanres_element *el = NULL;
	struct wifi_scanres_opclass_element *op = NULL, *otmp = NULL;
	struct wifi_scanres_channel_element *ch = NULL, *ctmp = NULL;
	uint8_t *tv_data = NULL;
	int offset = 0;
	int i;
	int new_neighbors = 0;

	/* Reuse old or add new element to the list */
	el = get_scanlist_element(c, tlv->radio, timestamp);
	if (!el)
		return -1; /* error condition */

	list_for_each_entry(otmp, &el->opclass_scanlist, list) {
		if (otmp->opclass == tlv->opclass) {
			op = otmp;
			break;
		}
	}

	if (!op) {
		op = calloc(1, sizeof(*op));
		if (!op)
			goto error; /* error condition */

		/* add opclass element to the list */
		list_add(&op->list, &el->opclass_scanlist);
		el->num_opclass_scanned++;

		op->opclass = tlv->opclass;

		/* Initialize channel list for this measurement */
		INIT_LIST_HEAD(&op->channel_scanlist);
	}

	list_for_each_entry(ctmp, &op->channel_scanlist, list) {
		if (ctmp->channel == tlv->channel) {
			dbg("%s: channel %d already on the list\n", __func__, tlv->channel);
			ch = ctmp;
			break;
		}
	}

	if (!ch) {
		ch = calloc(1, sizeof(*ch));
		if (!ch)
			goto error; /* error condition */

		/* add channel element to the list */
		list_add(&ch->list, &op->channel_scanlist);
		op->num_channels_scanned++;

		/* channel */
		ch->channel = tlv->channel;

		/* Initialize nbrlist for this channel of current measurement */
		ch->num_neighbors = 0;
		INIT_LIST_HEAD(&ch->nbrlist);
	}

	/* tsp */
	// TODO: compare tsp before squashing neighbors
	memset(ch->tsp, 0, sizeof(ch->tsp)); /* null term */
	memcpy(ch->tsp, tlv->detail[0].tsp.timestamp,
		sizeof(ch->tsp) - 1 < tlv->detail[0].tsp.len ?
		sizeof(ch->tsp) - 1 : tlv->detail[0].tsp.len);

	/* don't use struct detail anylonger due to variable tsp len */
	tv_data = (uint8_t *) &tlv->detail[0];
	offset += sizeof(tlv->detail[0].tsp) + tlv->detail[0].tsp.len;

	ch->utilization = tv_data[offset];
	offset++; /* uint8_t utilization; */
	ch->anpi = tv_data[offset];
	offset++; /* uint8_t noise; */
	new_neighbors = BUF_GET_BE16(tv_data[offset]);
	ch->num_neighbors += new_neighbors;
	offset += 2; /* uint16_t num_neighbor; */

	dbg("%s: channel %d, tsp: %s, util: %d, noise: %d, num_nbr: %d\n",
	    __func__, ch->channel, ch->tsp, ch->utilization, ch->anpi, ch->num_neighbors);

	/* Update nbrlist for this channel of current measurement */
	for (i = 0; i < new_neighbors; i++) {
		struct wifi_scanres_neighbor_element *nbr = NULL;
		uint8_t len = 0, ssidlen;
		uint8_t info = 0x00;
		uint8_t bw_len;

		nbr = calloc(1, sizeof(*nbr));
		if (!nbr)
			goto error; /* error condition */

		/* add nbr element to the list */
		list_add(&nbr->list, &ch->nbrlist);

		memcpy(nbr->bssid, &tv_data[offset], 6);
		offset += 6;
		ssidlen = tv_data[offset++];
		len = (ssidlen + 1 > sizeof(nbr->ssid)
				? sizeof(nbr->ssid) : ssidlen + 1);
		snprintf(nbr->ssid, len, "%s", (char *)&tv_data[offset]);
		offset += ssidlen;
		nbr->rssi = rcpi_to_rssi(tv_data[offset]);
		offset++;
		bw_len = tv_data[offset++];
		nbr->bw = atoi((char *)&tv_data[offset]);
		offset += bw_len;
		info = tv_data[offset];
		offset++;

		if (info & CH_SCAN_RESULT_BSSLOAD_PRESENT) {
			nbr->utilization = tv_data[offset];
			offset++;
			nbr->num_stations = BUF_GET_BE16(tv_data[offset]);
			offset += 2;
		}
	}

	return 0;

error:
	warn("%s: hit error condition\n", __func__);
	cntlr_radio_clean_scanlist_el(el);
	return -1;
}

void cntlr_radio_remove_old_scanres(struct controller *c)
{
	struct node *n = NULL;
	struct netif_radio *r = NULL;
	struct wifi_scanres_element *el = NULL, *tmp;

	list_for_each_entry(n, &c->nodelist, list) {
		list_for_each_entry(r, &n->radiolist, list) {
			list_for_each_entry_safe(el, tmp, &r->radio_el->scanlist, list) {
				struct timespec ts;

				ts = timestamp_to_timespec(el->tsp, false);
				if (timestamp_expired(&ts, SCANRES_MAX_AGE * 1000)) {
					cntlr_radio_clean_scanlist_el(el);
					r->radio_el->num_scanresult--;
				}
			}
		}
	}
}

int cntlr_radio_update_scanlist(void *cntlr, char *timestamp,
		struct tlv **tv_scan, int num_result)
{
	struct controller *c = (struct controller *) cntlr;
	int i;

	/* remove outdated entries from all radio scanlists */
	cntlr_radio_remove_old_scanres(c);

	/* Go trhough all results */
	for (i = 0; i < num_result; i++) {
		struct tlv_channel_scan_result *tlv =
				(struct tlv_channel_scan_result *)tv_scan[i]->data;

		dbg("%s: radio " MACFMT " scan status: %d, opclass/channel: %d/%d\n",
		    __func__,  MAC2STR(tlv->radio), tlv->status,
		    tlv->opclass, tlv->channel);

		/* Skip unsuccesfull scans */
		if (tlv->status != CH_SCAN_STATUS_SUCCESS)
			continue;

		if (add_scanres_element(c, tlv, timestamp))
			return -1;
	}

	return 0;
}


int cntlr_radio_clean_scanlist_el(struct wifi_scanres_element *el)
{
	struct wifi_scanres_opclass_element *op = NULL, *otmp;
	struct wifi_scanres_channel_element *ch = NULL, *ctmp;
	struct wifi_scanres_neighbor_element *nbr = NULL, *ntmp;

	if (!el)
		return -1; /* error condition */

	list_for_each_entry_safe(op, otmp, &el->opclass_scanlist, list) {
		list_for_each_entry_safe(ch, ctmp, &op->channel_scanlist, list) {
			list_for_each_entry_safe(nbr, ntmp, &ch->nbrlist, list) {
				list_del(&nbr->list);
				free(nbr);
			}
			list_del(&ch->list);
			free(ch);
		}
		list_del(&op->list);
		free(op);
	}

	list_del(&el->list);
	free(el);

	return 0;
}

