/*
 * cntlr_acs.c - Auto Channel Selection
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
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
#include <timer_impl.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <i1905_wsc.h>
#include <easymesh.h>
#include <map_module.h>

#include <wifidefs.h>
#include "wifi_dataelements.h"

#if (EASYMESH_VERSION > 2)
#include "dpp.h"
#endif
#include "utils/utils.h"
#include "utils/debug.h"
#include "config.h"
#include "sta.h"
#include "steer.h"
#include "cntlr.h"
#include "cntlr_map.h"
#include "cntlr_ubus.h"
#include "cntlr_tlv.h"

#include "wifi_opclass.h"
#include "cntlr_tlv.h"
#include "cntlr_cmdu.h"
#include "acs.h"


int cntlr_radio_pref_opclass_reset(struct wifi_radio_element *radio)
{
	/*
	 * Build initial preferred opclasses from supported opclasses
	 * we receive in basic radio capabilities.
	 */
	memcpy(&radio->pref_opclass, &radio->supp_opclass, sizeof(radio->pref_opclass));
	wifi_opclass_set_preferences(&radio->pref_opclass, 15 << 4);

	return radio->pref_opclass.num_opclass;
}

int cntlr_radio_pref_opclass_add(struct wifi_radio_element *radio, uint8_t classid,
				 uint8_t channel, uint8_t preference)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass_channel *chan;
	struct wifi_radio_opclass_channel new_chan = {};
	struct wifi_radio_opclass *opclass;

	opclass = &radio->pref_opclass;

	entry = wifi_opclass_find_entry(opclass, classid);
	if (!entry)
		return -1;

	entry->id = classid;
	entry->bandwidth = wifi_opclass_get_bw(classid);

	new_chan.channel = channel;
	new_chan.preference = preference;

	timestamp_update(&opclass->entry_time);

	/* Don't clean cac_methods/cac_time */
	chan = wifi_opclass_find_channel(entry, channel);
	if (chan) {
		chan->channel = channel;
		chan->preference = preference;
		return 0;
	}

	return wifi_opclass_add_channel(entry, &new_chan);
}

void cntlr_radio_pref_opclass_dump(struct wifi_radio_element *radio)
{
	wifi_opclass_dump(&radio->pref_opclass, "dev_pref_opclass", radio->macaddr);
}

void cntlr_radio_cur_opclass_reset(struct wifi_radio_element *radio)
{
	wifi_opclass_reset(&radio->cur_opclass);
}

int cntlr_radio_cur_opclass_add(struct wifi_radio_element *radio, uint8_t classid,
				uint8_t channel, uint8_t txpower)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass_channel chan = {};

	entry = wifi_opclass_find_entry(&radio->cur_opclass, classid);
	if (!entry)
		entry = wifi_opclass_new_entry(&radio->cur_opclass);
	if (!entry)
		return -1;

	entry->id = classid;
	entry->bandwidth = wifi_opclass_get_bw(classid);
	entry->max_txpower = txpower;

	chan.channel = channel;
	chan.preference = 15 << 4;

	timestamp_update(&radio->cur_opclass.entry_time);
	return wifi_opclass_add_channel(entry, &chan);
}

uint8_t ctrl_radio_cur_opclass_id(struct wifi_radio_element *radio)
{
	uint8_t id = 0;
	int ret;

	ret = wifi_opclass_get_max_bw(&radio->cur_opclass, NULL, NULL, &id);
	if (ret)
		return 0;
	return id;
}

uint8_t ctrl_radio_cur_opclass_ctrl_chan(struct wifi_radio_element *radio)
{
	uint8_t ctrl_chan = 0;
	int ret;

	ret = wifi_opclass_get_max_bw(&radio->cur_opclass, &ctrl_chan, NULL, NULL);
	if (ret)
		return 0;
	return ctrl_chan;
}

uint8_t ctrl_radio_cur_opclass_max_bw(struct wifi_radio_element *radio)
{
	uint32_t bw = 0;
	int ret;

	ret = wifi_opclass_get_max_bw(&radio->cur_opclass, NULL, &bw, NULL);
	if (ret)
		return 0;
	return bw;
}

void cntlr_radio_pref_opclass_set_pref(struct wifi_radio_element *radio, uint8_t id, uint8_t preference)
{
	wifi_opclass_id_set_preferences(&radio->pref_opclass, id, preference);
}

void cntlr_radio_cur_opclass_dump(struct wifi_radio_element *radio)
{
	wifi_opclass_dump(&radio->cur_opclass, "dev_cur_opclass", radio->macaddr);
}

static bool cntlr_radio_pref_opclass_expired(struct wifi_radio_element *radio)
{
	return wifi_opclass_expired(&radio->pref_opclass, 120);
}

bool cntlr_node_pref_opclass_expired(struct node *node)
{
	struct netif_radio *r = NULL;
	bool expired = false;

	list_for_each_entry(r, &node->radiolist, list) {
		expired |= cntlr_radio_pref_opclass_expired(r->radio_el);
	}

	return expired;
}


int cntlr_acs_radio_channel_recalc(struct wifi_radio_element *radio, struct acs_params *params)
{
	struct acs_params acs_params[64] = {};
	int acs_params_num = 0;
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	int chan, pref, reas;
	int pref_best = 0;
	int pref_cur = 0;
	int prefered[64] = {0};
	int i, j, r;

	opclass = &radio->pref_opclass;

	cntlr_dbg(LOG_CHANNEL, "acs radio channel recalc " MACFMT " opclass %d bw %d skip_dfs %d\n",
	    MAC2STR(radio->macaddr),
	    params->opclass, params->bw, params->skip_dfs);

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];

		/* First check if opclass set */
		if (params->opclass && params->opclass != entry->id)
			continue;

		/* Next check if bandwidth set */
		if (params->bw && params->bw != entry->bandwidth)
			continue;

		for (j = 0; j < entry->num_channel; j++) {
			chan = entry->channel[j].channel;
			pref = (entry->channel[j].preference & CHANNEL_PREF_MASK) >> 4;
			reas = entry->channel[j].preference & CHANNEL_PREF_REASON;

			trace("\tacs check/cmp chan %d pref %d reas %d\n", chan, pref, reas);

			/* Always skip disabled channels */
			if (reas == CHANNEL_PREF_REASON_DFS_NOP)
				continue;
			if (reas == CHANNEL_PREF_REASON_REG_DISALLOWED)
				continue;

			/* Skip DFS channels if requested */
			if (params->skip_dfs) {
				if (reas == CHANNEL_PREF_REASON_DFS_AVAILABLE ||
				    reas == CHANNEL_PREF_REASON_DFS_USABLE)
					continue;
			}

			/* Skip non available DFS channels if requested */
			if (params->skip_dfs_not_available && reas != CHANNEL_PREF_REASON_DFS_AVAILABLE)
				continue;

			if (WARN_ON(acs_params_num >= ARRAY_SIZE(acs_params)))
				break;

			/* Current channel preference */
			if (chan == params->best_channel)
				pref_cur = pref;

			/* Kick best value */
			if (pref > pref_best)
				pref_best = pref;

			acs_params[acs_params_num].best_channel = chan;
			acs_params[acs_params_num].best_opclass = entry->id;
			acs_params[acs_params_num].best_bw = entry->bandwidth;
			acs_params[acs_params_num].best_pref = pref;

			acs_params_num++;
		}
	}

	if (!pref_best)
		return -1;

	cntlr_dbg(LOG_CHANNEL, "acs radio " MACFMT " best pref %d vs current pref %d\n",
	    MAC2STR(radio->macaddr), pref_best, pref_cur);

	/* If current channel equal to best don't switch */
	if (pref_cur == pref_best) {
		cntlr_dbg(LOG_CHANNEL, "acs skip - current channel %d is the best\n", params->best_channel);
		return -1;
	}

	/* Get random channel from best performance */
	for (i = 0, j = 0; i < acs_params_num; i++) {
		if (acs_params[i].best_pref != pref_best)
			continue;

		if (j >= ARRAY_SIZE(prefered) - 1)
			break;

		/* Save index in table */
		prefered[j] = i;
		j++;
	}

	if (WARN_ON(!j))
		return -1;

	srand(time(NULL));
	r = rand() % j;

	cntlr_dbg(LOG_CHANNEL, "acs radio " MACFMT " table size %d - rand %d, index %d\n",
	    MAC2STR(radio->macaddr), j, r, prefered[r]);

	if (prefered[r] >= acs_params_num)
		return -1;

	params->best_channel = acs_params[prefered[r]].best_channel;
	params->best_bw = acs_params[prefered[r]].best_bw;
	params->best_opclass = acs_params[prefered[r]].best_opclass;

	cntlr_dbg(LOG_CHANNEL, "acs radio " MACFMT " best chan %d/%d opclass %d\n",
	    MAC2STR(radio->macaddr),
	    params->best_channel, params->best_bw, params->best_opclass);

	return 0;
}

static bool cntlr_acs_radio_is_bsta_connected(struct netif_radio *radio)
{
	struct netif_iface *iface = NULL;

	list_for_each_entry(iface, &radio->iflist, list) {
		/* Check if sta iface connected */
		if (iface->bss->is_bbss || iface->bss->is_fbss)
			continue;

		if (hwaddr_is_zero(iface->upstream_bssid))
			continue;

		return true;
	}

	return false;
}

static int cntlr_get_current_acs_params(struct wifi_radio_element *radio, struct acs_params *params)
{
	memset(params, 0, sizeof(*params));

	if (!radio->cur_opclass.num_opclass)
		return -1;

	params->opclass = ctrl_radio_cur_opclass_id(radio);
	params->bw = ctrl_radio_cur_opclass_max_bw(radio);

	params->best_channel = ctrl_radio_cur_opclass_ctrl_chan(radio);
	params->best_bw = params->bw;
	params->best_opclass = params->opclass;

	return 0;
}

void cntlr_acs_node_channel_recalc(struct node *node, bool skip_dfs)
{
	struct acs_params cur_acs_params = {};
	struct acs_params acs_params = {};
	struct netif_radio *r = NULL;
	int ret;

	acs_params.skip_dfs = skip_dfs;

	cntlr_dbg(LOG_CHANNEL, "acs node channel recalc " MACFMT " skip_dfs %d\n",
	    MAC2STR(node->almacaddr), acs_params.skip_dfs);

	list_for_each_entry(r, &node->radiolist, list) {
		WARN_ON(cntlr_get_current_acs_params(r->radio_el, &cur_acs_params));

		/* Use current opclass - TODO: if no opclass check 80/40/20 */
		acs_params.opclass = cur_acs_params.opclass;
		acs_params.best_channel = cur_acs_params.best_channel;

		ret = cntlr_acs_radio_channel_recalc(r->radio_el, &acs_params);
		if (WARN_ON(ret))
			continue;

		cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " radio " MACFMT " new %d/%d opclass %d vs old %d/%d opclass %d\n",
		    MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr), acs_params.best_channel,
		    acs_params.best_bw, acs_params.best_opclass, cur_acs_params.best_channel,
		    cur_acs_params.bw, cur_acs_params.opclass);

		if (cntlr_acs_radio_is_bsta_connected(r))
			continue;

		warn("acs switch to best channel %d/%d\n", acs_params.best_channel, acs_params.best_bw);
		ret = cntlr_send_channel_selection(node->cntlr, node->almacaddr,
						   r->radio_el->macaddr,
						   acs_params.best_channel,
						   acs_params.best_opclass,
						   14);

		if (ret)
			warn("acs switch failed\n");
	}
}

void cntlr_acs_recalc(struct controller *c, bool skip_dfs)
{
	struct node *n = NULL;

	list_for_each_entry(n, &c->nodelist, list) {
		cntlr_acs_node_channel_recalc(n, skip_dfs);
	}
}

static uint8_t cntlr_dfs_cac_method(uint32_t methods)
{
	uint8_t cac_method = 0;

	/* allow only bgcac methods */
	if (methods & (1 << WIFI_CAC_MIMO_REDUCED))
		cac_method = CAC_METHOD_MIMO_DIM_REDUCED;
	else if (methods & (1 << WIFI_CAC_DEDICATED))
		cac_method = CAC_METHOD_DEDICATED_RADIO;
	else if (methods & (1 << WIFI_CAC_TIME_SLICED))
		cac_method = CAC_METHOD_TIME_SLICED;

	return cac_method;
}

static bool cntlr_dfs_get_usable(struct wifi_radio_opclass_entry *entry, struct cac_data *cac_data)
{
	uint8_t reas;
	int i;

	for (i = 0; i < entry->num_channel; i++) {
		reas = entry->channel[i].preference & CHANNEL_PREF_REASON;

		if (reas != CHANNEL_PREF_REASON_DFS_USABLE)
			continue;

		cac_data->cac_method = cntlr_dfs_cac_method(entry->channel[i].cac_methods);
		if (!cac_data->cac_method)
			continue;

		cac_data->channel = entry->channel[i].channel;
		cac_data->opclass = entry->id;
		return true;
	}

	return false;
}

static bool cntlr_radio_is_ap_iface(struct netif_radio *radio)
{
	struct netif_iface *iface = NULL;

	list_for_each_entry(iface, &radio->iflist, list) {
		/* Check if AP iface connected */
		if (iface->bss->is_fbss)
			return true;
		if (iface->bss->is_bbss)
			return true;
	}

	return false;
}

static bool cntlr_dfs_get_cac_data(struct wifi_radio_element *radio, struct cac_data *cac_data)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	int i;

	/* TODO check dfs_region early - skip non EU */

	opclass = &radio->pref_opclass;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];
		uint32_t cur_bw = 0;
		uint32_t cur_ctrl_chan = 0;

		cur_bw = ctrl_radio_cur_opclass_max_bw(radio);
		cur_ctrl_chan = ctrl_radio_cur_opclass_ctrl_chan(radio);

		if (entry->bandwidth != cur_bw)
			continue;

		if (!cntlr_dfs_get_usable(entry, cac_data))
			continue;

		/* TODO check chan/bw - not only control channel */
		if (cac_data->channel == cur_ctrl_chan)
			continue;

		memcpy(cac_data->radio, radio->macaddr, sizeof(cac_data->radio));

		return true;
	}

	return false;
}

void cntlr_dfs_radio_cleanup(struct node *node, struct netif_radio *radio)
{
	struct cac_data cac_data = {};

	cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC cleanup " MACFMT "\n", MAC2STR(radio->radio_el->macaddr));
	if (!cntlr_radio_is_ap_iface(radio)) {
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC no AP ifaces, skip radio\n");
		return;
	}

	if (!cntlr_dfs_get_cac_data(radio->radio_el, &cac_data)) {
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC cleanup no channels left\n");
		return;
	}

	cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC run chan %d opclass %d\n", cac_data.channel, cac_data.opclass);
	WARN_ON(cntlr_send_cac_req(node->cntlr, node->almacaddr, 1, &cac_data));
}

void cntlr_dfs_node_cleanup(struct node *node)
{
	struct netif_radio *radio = NULL;

	cntlr_dbg(LOG_CHANNEL, "dfs node preCAC cleanup " MACFMT "\n", MAC2STR(node->almacaddr));

	list_for_each_entry(radio, &node->radiolist, list) {
		cntlr_dfs_radio_cleanup(node, radio);
	}
}

void cntlr_dfs_cleanup(struct controller *c)
{
	struct node *n = NULL;

	list_for_each_entry(n, &c->nodelist, list) {
		cntlr_dfs_node_cleanup(n);
	}
}
