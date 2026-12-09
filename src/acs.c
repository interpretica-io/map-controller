/*
 * cntlr_acs.c - Auto Channel Selection
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 */
#include "acs.h"

#include <easymesh.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <easy/easy.h>
#include <libubox/list.h>
#include <libubus.h>
#include <wifidefs.h>
#include <time.h>

#include "cntlr.h"
#include "cntlr_cmdu.h"
#include "cntlr_events.h"
#include "cntlr_map.h"
#include "topology.h"
#include "utils/debug.h"
#include "utils/utils.h"
#include "wifi_dataelements.h"
#include "wifi_opclass.h"
#include "timer.h"
#include "timeutils.h"
#include "sta.h"

/* Per radio ACS recalc timer */
static void cntlr_radio_acs_timer(atimer_t *t);

/* Opclass helpers - move it to other place */
int cntlr_radio_pref_opclass_reset(struct wifi_radio_element *radio)
{
	/*
	 * Build initial preferred opclasses from supported opclasses
	 * we receive in basic radio capabilities.
	 */
	memcpy(&radio->pref_opclass, &radio->supp_opclass, sizeof(radio->pref_opclass));
	wifi_opclass_set_preferences(&radio->pref_opclass, 15 << 4);
	timestamp_update(&radio->pref_opclass.entry_time);

	return radio->pref_opclass.num_opclass;
}

enum wifi_radio_opclass_dfs dfs_state_from_preference(uint8_t preference)
{
	uint8_t reas = preference & CHANNEL_PREF_REASON;

	switch(reas) {
	case CHANNEL_PREF_REASON_DFS_USABLE:
		return WIFI_RADIO_OPCLASS_CHANNEL_DFS_USABLE;
	case CHANNEL_PREF_REASON_DFS_AVAILABLE:
		return WIFI_RADIO_OPCLASS_CHANNEL_DFS_AVAILABLE;
	case CHANNEL_PREF_REASON_DFS_NOP:
		return WIFI_RADIO_OPCLASS_CHANNEL_DFS_NOP;
	default:
		break;
	}

	return WIFI_RADIO_OPCLASS_CHANNEL_DFS_NONE;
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
	new_chan.dfs = dfs_state_from_preference(preference);

	timestamp_update(&opclass->entry_time);

	/* Don't clean cac_methods/cac_time */
	chan = wifi_opclass_find_channel(entry, channel);
	if (chan) {
		chan->channel = channel;
		chan->preference = preference;

		chan->dfs = dfs_state_from_preference(preference);

		return 0;
	}

	return wifi_opclass_add_channel(entry, &new_chan);
}

int cntlr_radio_pref_opclass_set_dfs_status(struct wifi_radio_element *radio, uint8_t classid,
					    uint8_t channel, enum wifi_radio_opclass_dfs state)
{
	struct wifi_radio_opclass_channel *chan;
	struct wifi_radio_opclass *opclass;

	opclass = &radio->pref_opclass;

	chan = wifi_opclass_get_channel(opclass, classid, channel);
	if (!chan)
		return -1;

	chan->dfs = state;
	return 0;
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

	ret = wifi_opclass_get_attr(&radio->cur_opclass, NULL, NULL, &id, NULL);
	if (ret)
		return 0;
	return id;
}

uint8_t ctrl_radio_cur_opclass_ctrl_chan(struct wifi_radio_element *radio)
{
	uint8_t ctrl_chan = 0;
	int ret;

	ret = wifi_opclass_get_attr(&radio->cur_opclass, &ctrl_chan, NULL, NULL, NULL);
	if (ret)
		return 0;
	return ctrl_chan;
}

uint8_t ctrl_radio_cur_opclass_chan(struct wifi_radio_element *radio)
{
	uint8_t chan = 0;
	int ret;

	ret = wifi_opclass_get_attr(&radio->cur_opclass, NULL, NULL, NULL, &chan);
	if (ret)
		return 0;
	return chan;
}

uint16_t ctrl_radio_cur_opclass_max_bw(struct wifi_radio_element *radio)
{
	uint32_t bw = 0;
	int ret;

	ret = wifi_opclass_get_attr(&radio->cur_opclass, NULL, &bw, NULL, NULL);
	if (ret)
		return 0;
	return bw;
}

void cntlr_radio_pref_opclass_set_pref(struct wifi_radio_element *radio, uint8_t id, uint8_t preference)
{
	wifi_opclass_id_set_preferences(&radio->pref_opclass, id, preference);
}

void cntlr_radio_pref_opclass_base(struct wifi_radio_element *radio,
				   struct wifi_radio_opclass *out)
{
	if (radio->pref_opclass.num_opclass)
		memcpy(out, &radio->pref_opclass, sizeof(*out));
	else
		memcpy(out, &radio->supp_opclass, sizeof(*out));
}

void cntlr_radio_cur_opclass_dump(struct wifi_radio_element *radio)
{
	wifi_opclass_dump(&radio->cur_opclass, "dev_cur_opclass", radio->macaddr);
}

static bool cntlr_radio_pref_opclass_expired(struct wifi_radio_element *radio, int age)
{
	return wifi_opclass_expired(&radio->pref_opclass, age);
}

bool cntlr_node_pref_opclass_expired(struct node *node, int age)
{
	struct netif_radio *r = NULL;
	bool expired = false;

	list_for_each_entry(r, &node->radiolist, list) {
		expired |= cntlr_radio_pref_opclass_expired(r->radio_el, age);
	}

	return expired;
}

static bool cntrl_radio_acs_enabled(struct netif_radio *r)
{
	struct wifi_radio_opclass_channel *chan;
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	uint8_t pref;
	int num = 0;
	int i, j;

	opclass = &r->radio_el->pref_opclass;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];
		for (j = 0; j < entry->num_channel; j++) {
			chan = &entry->channel[j];
			pref = (chan->preference & CHANNEL_PREF_MASK) >> 4;

			if (pref > 1)
				num++;

			if (num > 1)
				return true;
		}
	}

	return false;
}

enum acs_cleanup_status {
	ACS_CLEANUP_STATUS_SKIPPED,
	ACS_CLEANUP_STATUS_SELECTED,
	ACS_CLEANUP_STATUS_REQUESTED,
	ACS_CLEANUP_STATUS_REJECTED,
	ACS_CLEANUP_STATUS_RADAR,
	ACS_CLEANUP_STATUS_ACCEPTED,
	ACS_CLEANUP_STATUS_DONE,
	ACS_CLEANUP_STATUS_ALL_CLEAN,
	ACS_CLEANUP_STATUS_NOT_SUPPORTED,
	ACS_CLEANUP_STATUS_NO_APS,
	ACS_CLEANUP_STATUS_ALREADY_ONGOING,
	ACS_CLEANUP_STATUS_TIMEOUT,
};

enum acs_recalc_status {
	ACS_RECALC_STATUS_SKIPPED,
	ACS_RECALC_STATUS_SCAN_REQUESTED,
	ACS_RECALC_STATUS_SCAN_DONE,
	ACS_RECALC_STATUS_BEST_SELECTED,
	ACS_RECALC_STATUS_BEST_REQUESTED,
	ACS_RECALC_STATUS_BEST_REJECTED,
	ACS_RECALC_STATUS_BEST_ACCEPTED,
	ACS_RECALC_STATUS_BEST_SET,
	ACS_RECALC_STATUS_BEST_ALREADY_SET,
	ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT,
	ACS_RECALC_STATUS_BSTA_CONNECTED,
	ACS_RECALC_STATUS_INVALID_DATA,
	ACS_RECALC_STATUS_BEST_SET_TIMEOUT,
	ACS_RECALC_STATUS_BEST_CAC,
	ACS_RECALC_STATUS_BEST_CAC_RADAR,
	ACS_RECALC_STATUS_BACKOFF,
};

struct acs_params {
	struct timespec entry_time;

	/* Input params */
	int opclass;			/* recalc for this opclass */
	int bw;				/* recalc for this bandwidth */

	bool skip_dfs;			/* Skip all DFS channels */
	bool skip_dfs_not_available;	/* Prevent CAC */
	bool metrics_trigger;
	bool higest_bandwidth;		/* Use highest possible bandwidth */

	/* Output params - for channel selection request */
	int best_channel;
	int best_opclass;
	int best_bw;
	int best_pref;
	uint32_t best_cac_time;

	enum acs_recalc_status status;	/* current recalc state */
	uint16_t scan_mid;		/* scan request mid */
	uint16_t mid;			/* channel selection mid */

	bool recalc;			/* run new recalc */
};

struct acs_cac_data {
	struct cac_data data;		/* data for CAC CMDU */

	struct timespec entry_time;
	enum acs_cleanup_status status;	/* current CAC state */
	uint16_t mid;			/* CAC request mid */
	uint32_t cac_time;		/* CAC time for current request */
};

/* Preference steps a metrics-triggered recalc must gain to move */
#define ACS_METRICS_MIN_GAIN 2

enum acs_metric {
	ACS_METRIC_NONE,
	ACS_METRIC_OBSS,
	ACS_METRIC_ANPI,
};

/* The metric change behind a metrics trigger */
struct acs_metric_trigger {
	enum acs_metric metric;
	int prev;
	int cur;
	int threshold;
};

struct acs_radio_metrics_entry {
	struct timespec time;

	uint8_t channel;
	uint16_t bandwidth;

	uint8_t anpi;			/* Noise level */
	uint8_t obss;			/* Other BSS busy factor */
	uint8_t tx;			/* tx self */
	uint8_t rx;			/* rx self */
};

struct acs_radio_metrics {
	struct timespec time;

	uint8_t channel;
	uint16_t bandwidth;

	uint8_t anpi;	/* EWMA value */
	uint8_t obss;	/* EWMA value */
	uint8_t tx;	/* EWMA value */
	uint8_t rx;	/* EWMA value */

	uint8_t last_tx;
	uint8_t last_rx;

	/* Ring buffer for more data */
	uint8_t idx;
	struct acs_radio_metrics_entry entry[16];

	/* rise seen at the last snapshot, waiting to be confirmed */
	struct acs_metric_trigger pending;
};

/* One channel switch request or unsolicited channel change */
struct acs_history_entry {
	struct timespec time;
	bool unsolicited;
	enum acs_trigger trigger;
	struct acs_metric_trigger metric;

	uint8_t from_channel;
	uint16_t from_bw;
	uint8_t from_opclass;

	uint8_t to_channel;
	uint16_t to_bw;
	uint8_t to_opclass;
};

#define ACS_HISTORY_LEN	16

#define ACS_NOP_PERIOD		1800
#define ACS_NOP_FRESH_MARGIN	120
#define ACS_NOP_MAX		32

/* A 20 MHz channel in non-occupancy after radar, as the agent reports it */
struct acs_nop_channel {
	uint8_t channel;
	uint32_t remaining;
	struct timespec reported;
	bool fresh;
};

/* acs per radio structure */
struct acs {
	struct acs_params last_acs;
	struct acs_cac_data last_cac_data;
	struct acs_radio_metrics radio_metrics;

	/* cause of the next recalc; every recalc clears last_acs */
	enum acs_trigger trigger;
	struct acs_metric_trigger metric;

	uint32_t num_recalc;
	uint32_t num_switch_req;
	uint32_t num_switch_req_by[ACS_TRIGGER_NUM];
	uint32_t num_unsolicited;

	/* ring of the last switch requests and unsolicited channel changes */
	struct acs_history_entry history[ACS_HISTORY_LEN];
	uint8_t history_next;
	uint8_t history_len;

	struct acs_nop_channel nop[ACS_NOP_MAX];
	int num_nop;

	struct controller *cntlr;
	struct node *node;
	struct netif_radio *radio;

	atimer_t acs_timer;
};

/* Called when conroller alloc radio structure */
void *cntlr_radio_acs_alloc(struct controller *c, struct node *n, struct netif_radio *r)
{
	struct acs *acs;

	acs = calloc(1, sizeof(struct acs));
	if (!acs)
		return NULL;

	acs->cntlr = c;
	acs->node = n;
	acs->radio = r;

	timer_init(&acs->acs_timer, cntlr_radio_acs_timer);
	return acs;
}

/* Called before controller destroy radio structure */
void cntlr_radio_acs_free(void *acs)
{
	struct acs *ptr = acs;

	if (!ptr)
		return;

	timer_del(&ptr->acs_timer);
	ptr->cntlr = NULL;
	ptr->node = NULL;
	ptr->radio = NULL;

	/* Do required cleanup here before free memory */
	free(ptr);
}

/* acs/cac/metrics - helpers */
static struct acs *cntlr_radio_get_acs(struct netif_radio *r)
{
	return r->radio_el->acs;
}

static struct acs_params *cntlr_radio_get_last_acs(struct netif_radio *r)
{
	struct acs *acs;

	acs = r->radio_el->acs;
	if (!acs)
		return NULL;

	return &acs->last_acs;
}

static struct acs_cac_data *cntlr_radio_get_last_cac(struct netif_radio *r)
{
	struct acs *acs;

	acs = r->radio_el->acs;
	if (!acs)
		return NULL;

	return &acs->last_cac_data;
}

static struct acs_radio_metrics *cntlr_radio_get_metrics(struct netif_radio *r)
{
	struct acs *acs;

	acs = r->radio_el->acs;
	if (!acs)
		return NULL;

	return &acs->radio_metrics;
}

bool cntlr_acs_chip_is_allowed(struct controller *c, const char *vendor)
{
	int i;

	if (vendor[0] == '\0')
		return true;

	for (i = 0; i < c->cfg.num_acs_disable_chipset; i++) {
		if (!strcasecmp(vendor, c->cfg.acs_disable_chipset[i]))
			return false;
	}

	return true;
}

static int cntlr_radio_acs_timer_set(struct netif_radio *r, uint32_t tmo_ms)
{
	struct acs *acs;

	acs = r->radio_el->acs;
	if (!acs)
		return -1;

	if (!acs->cntlr->cfg.acs)
		return -1;

	return timer_set(&acs->acs_timer, tmo_ms);
}

static const char *cntlr_acs_trigger_str(enum acs_trigger trigger)
{
	switch (trigger) {
	case ACS_TRIGGER_METRICS:
		return "metrics";
	case ACS_TRIGGER_PERIODIC:
		return "periodic";
	case ACS_TRIGGER_SCHEDULE:
		return "schedule";
	case ACS_TRIGGER_CAC:
		return "cac";
	case ACS_TRIGGER_MANUAL:
		return "manual";
	case ACS_TRIGGER_RADAR:
		return "radar";
	default:
		break;
	}

	return "unknown";
}

/* JSON status print - for UBUS radio status and trigger_acs/trigger_channel_clearing */
static char *cntlr_acs_radio_status(enum acs_recalc_status status)
{
	switch (status) {
	case ACS_RECALC_STATUS_SKIPPED:
		return "skipped";
	case ACS_RECALC_STATUS_SCAN_REQUESTED:
		return "scan requested";
	case ACS_RECALC_STATUS_SCAN_DONE:
		return "scan done";
	case ACS_RECALC_STATUS_BEST_SELECTED:
		return "best_selected";
	case ACS_RECALC_STATUS_BEST_REQUESTED:
		return "best_requested";
	case ACS_RECALC_STATUS_BEST_ACCEPTED:
		return "best_accepted";
	case ACS_RECALC_STATUS_BEST_REJECTED:
		return "best_rejected";
	case ACS_RECALC_STATUS_BEST_SET:
		return "best_set";
	case ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT:
		return "insufficient_data";
	case ACS_RECALC_STATUS_BEST_ALREADY_SET:
		return "current_best";
	case ACS_RECALC_STATUS_BSTA_CONNECTED:
		return "skipped - bsta connected";
	case ACS_RECALC_STATUS_INVALID_DATA:
		return "skipped - invalid data";
	case ACS_RECALC_STATUS_BEST_SET_TIMEOUT:
		return "best_set timeout";
	case ACS_RECALC_STATUS_BEST_CAC:
		return "best_set CAC ongoing";
	case ACS_RECALC_STATUS_BEST_CAC_RADAR:
		return "best_set CAC RADAR hit";
	case ACS_RECALC_STATUS_BACKOFF:
		return "backoff";
	default:
		break;
	}

	return "recalc_unknown";
}

static void cntlr_acs_channel_info(struct blob_buf *bb, const char *name,
				   uint8_t channel, uint16_t bw,
				   uint8_t opclass)
{
	void *t;

	t = blobmsg_open_table(bb, name);
	blobmsg_add_u32(bb, "channel", channel);
	blobmsg_add_u32(bb, "bandwidth", bw);
	blobmsg_add_u32(bb, "opclass", opclass);
	blobmsg_close_table(bb, t);
}

static const char *acs_metric_name(enum acs_metric metric)
{
	switch (metric) {
	case ACS_METRIC_OBSS:
		return "obss";
	case ACS_METRIC_ANPI:
		return "anpi";
	default:
		return "none";
	}
}

static void cntlr_acs_metric_info(struct blob_buf *bb,
				  struct acs_metric_trigger *m)
{
	void *t;

	t = blobmsg_open_table(bb, "metric");
	blobmsg_add_string(bb, "name", acs_metric_name(m->metric));
	blobmsg_add_u32(bb, "previous", m->prev);
	blobmsg_add_u32(bb, "current", m->cur);
	blobmsg_add_u32(bb, "threshold", m->threshold);
	blobmsg_close_table(bb, t);
}

/* ACS counters and switch request history of a radio, oldest first */
void cntlr_acs_radio_history_info(struct blob_buf *bb, struct netif_radio *r)
{
	struct acs *acs = r->radio_el->acs;
	void *t, *s, *a;
	int num;
	int i;

	if (!acs)
		return;

	t = blobmsg_open_table(bb, "stats");
	blobmsg_add_u32(bb, "recalculations", acs->num_recalc);
	blobmsg_add_u32(bb, "switch_requests", acs->num_switch_req);
	blobmsg_add_u32(bb, "unsolicited_changes", acs->num_unsolicited);
	s = blobmsg_open_table(bb, "switch_requests_by_trigger");
	for (i = 0; i < ACS_TRIGGER_NUM; i++)
		blobmsg_add_u32(bb, cntlr_acs_trigger_str(i),
				acs->num_switch_req_by[i]);
	blobmsg_close_table(bb, s);
	blobmsg_close_table(bb, t);

	num = acs->history_len;

	a = blobmsg_open_array(bb, "history");
	for (i = 0; i < num; i++) {
		int idx = (acs->history_next + ACS_HISTORY_LEN - num + i) %
			  ACS_HISTORY_LEN;
		struct acs_history_entry *e = &acs->history[idx];

		t = blobmsg_open_table(bb, "");
		blobmsg_add_u32(bb, "age", timestamp_elapsed_sec(&e->time));
		blobmsg_add_string(bb, "trigger",
				   e->unsolicited ? "unsolicited" :
				   cntlr_acs_trigger_str(e->trigger));
		if (e->trigger == ACS_TRIGGER_METRICS && e->metric.metric != ACS_METRIC_NONE)
			cntlr_acs_metric_info(bb, &e->metric);
		cntlr_acs_channel_info(bb, "from", e->from_channel, e->from_bw,
				       e->from_opclass);
		cntlr_acs_channel_info(bb, "to", e->to_channel, e->to_bw,
				       e->to_opclass);
		blobmsg_close_table(bb, t);
	}
	blobmsg_close_array(bb, a);
}

void cntlr_acs_radio_info(struct blob_buf *bb, struct netif_radio *r)
{
	struct acs_params *acs;
	void *t, *a;

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return;

	blobmsg_add_u32(bb, "acs_request_age", (uint32_t) timestamp_elapsed_sec(&acs->entry_time));
	a = blobmsg_open_array(bb, "acs_request");
	t = blobmsg_open_table(bb, "");
	blobmsg_add_string(bb, "status", cntlr_acs_radio_status(acs->status));
	blobmsg_add_u32(bb, "channel", acs->best_channel);
	blobmsg_add_u32(bb, "bandwidth", acs->best_bw);

	if (acs->status == ACS_RECALC_STATUS_BEST_REQUESTED)
		blobmsg_add_u32(bb, "mid", acs->mid);
	blobmsg_close_table(bb, t);
	blobmsg_close_array(bb, a);
}

void cntlr_acs_node_info(struct node *node, enum wifi_band band, struct blob_buf *bb)
{
	struct netif_radio *r = NULL;
	void *t;

	list_for_each_entry(r, &node->radiolist, list) {
		struct acs_params *acs;

		acs = cntlr_radio_get_last_acs(r);
		if (!acs)
			continue;

		if (band && band != BAND_ANY && band != r->radio_el->band)
			continue;

		if (acs->status == ACS_RECALC_STATUS_SKIPPED)
			continue;

		t = blobmsg_open_table(bb, "");
		blobmsg_add_macaddr(bb, "agent", node->almacaddr);
		blobmsg_add_macaddr(bb, "radio", r->radio_el->macaddr);
		blobmsg_add_string(bb, "status", cntlr_acs_radio_status(acs->status));
		blobmsg_add_u32(bb, "channel", acs->best_channel);
                blobmsg_add_u32(bb, "bandwidth", acs->best_bw);

		if (acs->status == ACS_RECALC_STATUS_BEST_REQUESTED)
			blobmsg_add_u32(bb, "mid", acs->mid);

		blobmsg_close_table(bb, t);
	}
}

static struct acs_history_entry *cntlr_acs_history_add(struct acs *acs)
{
	struct acs_history_entry *e;

	e = &acs->history[acs->history_next];
	acs->history_next = (acs->history_next + 1) % ACS_HISTORY_LEN;
	if (acs->history_len < ACS_HISTORY_LEN)
		acs->history_len++;

	memset(e, 0, sizeof(*e));
	timestamp_update(&e->time);

	return e;
}

/* Publish and log a channel switch request and why it was made */
static void cntlr_acs_notify_switch(struct node *n, struct netif_radio *r,
				    struct acs_params *res,
				    enum acs_trigger trigger,
				    uint8_t ctrl_channel)
{
	struct wifi_radio_element *re = r->radio_el;
	struct controller *c = n->cntlr;
	struct acs *acs = re->acs;
	uint8_t cur_channel = ctrl_radio_cur_opclass_ctrl_chan(re);
	uint16_t cur_bw = ctrl_radio_cur_opclass_max_bw(re);
	uint8_t cur_opclass = ctrl_radio_cur_opclass_id(re);
	struct acs_history_entry *e;
	struct blob_buf bb = {0};
	char why[64] = {0};
	void *d;

	e = cntlr_acs_history_add(acs);
	e->trigger = trigger;
	e->metric = acs->metric;
	e->from_channel = cur_channel;
	e->from_bw = cur_bw;
	e->from_opclass = cur_opclass;
	e->to_channel = ctrl_channel;
	e->to_bw = res->best_bw;
	e->to_opclass = res->best_opclass;

	blob_buf_init(&bb, 0);
	blobmsg_add_string(&bb, "event", CNTLR_EVENT_ACS_SWITCH_REQUEST);
	d = blobmsg_open_table(&bb, "data");
	blobmsg_add_macaddr(&bb, "agent", n->almacaddr);
	blobmsg_add_macaddr(&bb, "radio", re->macaddr);
	blobmsg_add_u32(&bb, "band", wifi_band_to_freqband(re->band));
	blobmsg_add_string(&bb, "trigger", cntlr_acs_trigger_str(trigger));

	if (trigger == ACS_TRIGGER_METRICS && acs->metric.metric != ACS_METRIC_NONE) {
		cntlr_acs_metric_info(&bb, &acs->metric);

		snprintf(why, sizeof(why), " (%s %d -> %d, > +%d)",
			 acs_metric_name(acs->metric.metric), acs->metric.prev,
			 acs->metric.cur, acs->metric.threshold);
	}

	cntlr_acs_channel_info(&bb, "from", cur_channel, cur_bw, cur_opclass);
	cntlr_acs_channel_info(&bb, "to", ctrl_channel, res->best_bw,
			       res->best_opclass);

	blobmsg_close_table(&bb, d);
	ubus_send_event(c->ubus_ctx, "map.controller", bb.head);
	blob_buf_free(&bb);

	cntlr_info(LOG_CHANNEL, "ACS: agent " MACFMT " radio " MACFMT
		   " switch request %u/%u -> %u/%d (opclass %d) trigger %s%s mid %u\n",
		   MAC2STR(n->almacaddr), MAC2STR(re->macaddr),
		   cur_channel, cur_bw, ctrl_channel, res->best_bw,
		   res->best_opclass, cntlr_acs_trigger_str(trigger), why,
		   res->mid);
}

/* Forget why a recalc was requested once it is decided or dropped */
static void cntlr_acs_trigger_clear(struct acs *acs)
{
	acs->trigger = ACS_TRIGGER_UNKNOWN;
	memset(&acs->metric, 0, sizeof(acs->metric));
}

/* Count a radio's ACS decision, and report it when it requests a switch */
static void cntlr_acs_decision_done(struct node *n, struct netif_radio *r,
				    struct acs_params *res,
				    enum acs_trigger trigger,
				    uint8_t ctrl_channel)
{
	struct acs *acs = r->radio_el->acs;

	acs->num_recalc++;

	if (res->status == ACS_RECALC_STATUS_BEST_REQUESTED) {
		acs->num_switch_req++;
		acs->num_switch_req_by[trigger]++;

		cntlr_acs_notify_switch(n, r, res, trigger, ctrl_channel);
	}

	/* A manual run leaves a pending automatic trigger in place */
	if (trigger != ACS_TRIGGER_MANUAL)
		cntlr_acs_trigger_clear(acs);
}

static char *cntlr_acs_radio_cleanup_status(enum acs_cleanup_status status)
{
	switch (status) {
	case ACS_CLEANUP_STATUS_SKIPPED:
		return "none";
	case ACS_CLEANUP_STATUS_SELECTED:
		return "selected";
	case ACS_CLEANUP_STATUS_REQUESTED:
		return "requested";
	case ACS_CLEANUP_STATUS_REJECTED:
		return "rejected";
	case ACS_CLEANUP_STATUS_RADAR:
		return "radar";
	case ACS_CLEANUP_STATUS_ACCEPTED:
		return "accepted";
	case ACS_CLEANUP_STATUS_DONE:
		return "done";
	case ACS_CLEANUP_STATUS_ALL_CLEAN:
		return "all clean";
	case ACS_CLEANUP_STATUS_NOT_SUPPORTED:
		return "not supported";
	case ACS_CLEANUP_STATUS_NO_APS:
		return "no APs iface";
	case ACS_CLEANUP_STATUS_ALREADY_ONGOING:
		return "CAC already ongoing";
	case ACS_CLEANUP_STATUS_TIMEOUT:
		return "timeout";
	default:
		break;
	}
	return "unknown";
}

void cntlr_dfs_radio_cleanup_info(struct node *n, struct netif_radio *r, struct blob_buf *bb)
{
	struct acs_cac_data *cac;
	void *t;

	cac = cntlr_radio_get_last_cac(r);
	if (!cac)
		return;

	t = blobmsg_open_table(bb, "");
	blobmsg_add_macaddr(bb, "agent", n->almacaddr);
	blobmsg_add_macaddr(bb, "radio", r->radio_el->macaddr);
	blobmsg_add_string(bb, "status", cntlr_acs_radio_cleanup_status(cac->status));
	blobmsg_add_u32(bb, "channel", cac->data.channel);
	blobmsg_add_u32(bb, "opclass", cac->data.opclass);

	if (cac->status == ACS_CLEANUP_STATUS_REQUESTED)
		blobmsg_add_u32(bb, "mid", cac->mid);
	blobmsg_close_table(bb, t);
}

void cntlr_acs_radio_cleanup_info(struct blob_buf *bb, struct netif_radio *r)
{
	struct acs_cac_data *cac;
	void *t, *a;

	cac = cntlr_radio_get_last_cac(r);
	if (!cac)
		return;

	blobmsg_add_u32(bb, "cleanup_request_age", (uint32_t) timestamp_elapsed_sec(&cac->entry_time));
	a = blobmsg_open_array(bb, "cleanup_request");
	t = blobmsg_open_table(bb, "");
	blobmsg_add_string(bb, "status", cntlr_acs_radio_cleanup_status(cac->status));
	blobmsg_add_u32(bb, "channel", cac->data.channel);
	blobmsg_add_u32(bb, "opclass", cac->data.opclass);

	if (cac->status == ACS_CLEANUP_STATUS_REQUESTED)
		blobmsg_add_u32(bb, "mid", cac->mid);
	blobmsg_close_table(bb, t);
	blobmsg_close_array(bb, a);
}

/* CMDU ACS builders - for scan request / preference request */
static uint16_t cntlr_acs_send_scan_request(struct node *n, struct netif_radio *r, bool fast)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	struct scan_req_data req = {};
	enum wifi_band band;
	struct cmdu_buff *cmdu;
	uint16_t mid = 0xffff;
	int num = 0;
	int i;

	cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " - scan request (%s)\n",
		  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr), fast ? "short": "full");

	opclass = &r->radio_el->pref_opclass;

	if (!opclass->num_opclass)
		goto out;

	/* Build proper scan request - all 20MHz channels */
	req.is_fresh_scan = true;
	req.num_radio = 1;
	memcpy(req.radios[0].radio_mac, r->radio_el->macaddr, 6);
	band = r->radio_el->band;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];

		if (entry->bandwidth != 20)
			continue;
		if (entry->num_channel == 0)
			continue;

		if (num >= ARRAY_SIZE(req.radios[0].opclasses))
			break;

		if (fast) {
			if (band == BAND_2 && entry->id == 81) {
				req.radios[0].opclasses[num].channels[0] = 1;
				req.radios[0].opclasses[num].channels[1] = 6;
				req.radios[0].opclasses[num].channels[2] = 11;
				req.radios[0].opclasses[num].num_channel = 3;
			}

			if (band == BAND_5 && entry->id == 115) {
				req.radios[0].opclasses[num].channels[0] = 36;
				req.radios[0].opclasses[num].num_channel = 1;
			}

			if (band == BAND_5 && entry->id == 118) {
				req.radios[0].opclasses[num].channels[0] = 52;
				req.radios[0].opclasses[num].num_channel = 1;
			}

			if (band == BAND_5 && entry->id == 121) {
				req.radios[0].opclasses[num].channels[0] = 100;
				req.radios[0].opclasses[num].channels[1] = 116;
				req.radios[0].opclasses[num].num_channel = 2;
			}

			if (band == BAND_5 && entry->id == 124) {
				req.radios[0].opclasses[num].channels[0] = 149;
				req.radios[0].opclasses[num].num_channel = 1;
			}

			if (band == BAND_5 && entry->id == 125)
				continue;

			if (band == BAND_6 && entry->id == 131) {
				/* scan PSC channels */
				req.radios[0].opclasses[num].channels[0] = 5;
				req.radios[0].opclasses[num].channels[1] = 21;
				req.radios[0].opclasses[num].channels[2] = 37;
				req.radios[0].opclasses[num].channels[3] = 53;
				req.radios[0].opclasses[num].channels[4] = 69;
				req.radios[0].opclasses[num].channels[5] = 85;
				req.radios[0].opclasses[num].channels[6] = 101;
				req.radios[0].opclasses[num].channels[7] = 117;
				req.radios[0].opclasses[num].channels[8] = 133;
				req.radios[0].opclasses[num].channels[9] = 149;
				req.radios[0].opclasses[num].channels[10] = 165;
				req.radios[0].opclasses[num].channels[11] = 181;
				req.radios[0].opclasses[num].channels[12] = 197;
				req.radios[0].opclasses[num].num_channel = 13;
			}
		}

		req.radios[0].opclasses[num].classid = entry->id;
		num++;
	}

	req.radios[0].num_opclass = num;

	cmdu = cntlr_gen_channel_scan_request(n->cntlr, n->almacaddr, &req);
	if (!cmdu)
		goto out;

	mid = send_cmdu(n->cntlr, cmdu);
	cmdu_free(cmdu);

out:
	cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " - scan request mid %u\n",
		  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr), mid);
	return mid;
}

static uint16_t cntlr_acs_send_pref_request(struct node *n)
{
	struct cmdu_buff *cmdu;
	uint16_t mid = 0xffff;

	cntlr_dbg(LOG_CHANNEL, "acs node send pref request " MACFMT "\n", MAC2STR(n->almacaddr));
	cmdu = cntlr_gen_channel_preference_query(n->cntlr, n->almacaddr);
	if (!cmdu)
		return mid;

	mid = send_cmdu(n->cntlr, cmdu);
	cmdu_free(cmdu);

	return mid;
}

/* ACS recalc code */

/* A centre-numbered entry is allowed when any of its control channels is */
static bool cntlr_acs_has_allowed_ctrl_channel(struct controller_config *cfg,
					       enum wifi_band band,
					       struct wifi_radio_opclass_channel *chan)
{
	int k;

	if (!chan->ctrl_channels[0])
		return cntlr_acs_channel_allowed(cfg, band, chan->channel);

	/* An entry numbered by its control channel is checked as is */
	for (k = 0; k < ARRAY_SIZE(chan->ctrl_channels) && chan->ctrl_channels[k]; k++) {
		if (chan->ctrl_channels[k] == chan->channel)
			return cntlr_acs_channel_allowed(cfg, band, chan->channel);
	}

	/* A centre-numbered entry is allowed when any control channel is */
	for (k = 0; k < ARRAY_SIZE(chan->ctrl_channels) && chan->ctrl_channels[k]; k++) {
		if (cntlr_acs_channel_allowed(cfg, band, chan->ctrl_channels[k]))
			return true;
	}

	return false;
}

static uint8_t cntlr_acs_listed_ctrl_channel(struct controller_config *cfg,
					     struct wifi_radio_element *radio,
					     struct wifi_radio_opclass_channel *chan)
{
	uint8_t allowed[ARRAY_SIZE(chan->ctrl_channels)] = {0};
	int num = 0;
	int k;

	for (k = 0; k < ARRAY_SIZE(chan->ctrl_channels) && chan->ctrl_channels[k]; k++) {
		if (cntlr_acs_channel_allowed(cfg, radio->band, chan->ctrl_channels[k]))
			allowed[num++] = chan->ctrl_channels[k];
	}

	if (!num)
		return wifi_get_best_ctrl_channel(&radio->pref_opclass,
						  chan->ctrl_channels,
						  ARRAY_SIZE(chan->ctrl_channels));

	return wifi_get_best_ctrl_channel(&radio->pref_opclass, allowed, num);
}

uint8_t cntrl_acs_radio_ctrl_channel(struct controller_config *cfg,
				     struct wifi_radio_element *radio,
				     uint8_t opclass, uint8_t channel)
{
	struct wifi_radio_opclass_channel *chan;

	chan = wifi_opclass_get_channel(&radio->pref_opclass, opclass, channel);
	if (!chan)
		return 0;

	return cntlr_acs_listed_ctrl_channel(cfg, radio, chan);
}

#define FNV1A_OFFSET_BASIS	2166136261u
#define FNV1A_PRIME		16777619u

static unsigned int cntlr_hash_almac(const uint8_t *almac)
{
	unsigned int h = FNV1A_OFFSET_BASIS;
	int i;

	for (i = 0; i < 6; i++) {
		h ^= almac[i];
		h *= FNV1A_PRIME;
	}

	return h;
}

/* per-controller offset in [0, acs_time_window], so meshes do not replan together */
int cntlr_acs_time_offset(struct controller *cntlr)
{
	if (cntlr->cfg.acs_time_window <= 0)
		return 0;

	return cntlr_hash_almac(cntlr->almacaddr) % (cntlr->cfg.acs_time_window + 1);
}

static int cntlr_acs_secs_to_next(struct controller *cntlr)
{
	time_t now = time(NULL);
	struct tm tm = {};
	int offset = cntlr_acs_time_offset(cntlr);
	int best = -1;
	int secs;
	int i;

	if (!localtime_r(&now, &tm) || tm.tm_year < (2020 - 1900))
		return -1;

	secs = tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec;

	for (i = 0; i < cntlr->cfg.num_acs_time; i++) {
		int delta = (cntlr->cfg.acs_time[i] * 60 + offset) % (24 * 60 * 60) - secs;

		if (delta <= 0)
			delta += 24 * 60 * 60;

		if (best < 0 || delta < best)
			best = delta;
	}

	return best;
}

void cntlr_acs_time_schedule(struct controller *cntlr)
{
	int secs;

	if (!cntlr->cfg.acs || !cntlr->cfg.num_acs_time) {
		timer_del(&cntlr->acs_time);
		return;
	}

	secs = cntlr_acs_secs_to_next(cntlr);
	if (secs < 0)
		secs = 60;	/* clock not set yet, look again shortly */

	cntlr_dbg(LOG_CHANNEL, "%s: next acs run in %d seconds\n",
		  __func__, secs);
	timer_set(&cntlr->acs_time, secs * 1000);
}

static void cntlr_acs_time_run(atimer_t *t)
{
	struct controller *c = container_of(t, struct controller, acs_time);

	cntlr_acs_recalc(c, ACS_TRIGGER_SCHEDULE);
	cntlr_acs_time_schedule(c);
}

void cntlr_acs_time_init(struct controller *cntlr)
{
	timer_init(&cntlr->acs_time, cntlr_acs_time_run);
	cntlr_acs_time_schedule(cntlr);
}

static bool cntlr_acs_radio_has_bsta_downstream(struct netif_radio *radio)
{
	struct netif_iface *bss = NULL;

	list_for_each_entry(bss, &radio->iflist, list) {
		if (!bss->bss || !bss->bss->is_bbss || !bss->bss->num_stations)
			continue;

		cntlr_dbg(LOG_CHANNEL,
			  "%s: acs radio " MACFMT " bbss has %u sta\n",
			  __func__, MAC2STR(radio->radio_el->macaddr),
			  bss->bss->num_stations);
		return true;
	}

	return false;
}

static bool cntlr_acs_radio_has_bsta_link(struct controller *cntlr,
					  struct netif_radio *radio)
{
	struct sta *sta;

	if (cntlr->cfg.acs_prevent_bh_switch &&
	    cntlr_acs_radio_has_bsta_downstream(radio))
		return true;

	sta = cntlr_find_sta(cntlr->sta_table, radio->radio_el->bsta.macaddr);
	if (!sta || !sta->is_bsta || sta->state != STA_CONNECTED)
		return false;

	return true;
}

/* Take the per-channel minimum preference of 'out' and 'peer' into 'out'. */
static void cntlr_acs_opclass_min(struct wifi_radio_opclass *out,
				  struct wifi_radio_opclass *peer)
{
	int i, j;

	for (i = 0; i < out->num_opclass; i++) {
		struct wifi_radio_opclass_entry *e = &out->opclass[i];
		struct wifi_radio_opclass_entry *pe;

		pe = wifi_opclass_find_entry(peer, e->id);
		if (!pe)
			continue;

		for (j = 0; j < e->num_channel; j++) {
			struct wifi_radio_opclass_channel *c = &e->channel[j];
			struct wifi_radio_opclass_channel *pc;
			uint8_t cur, pp;

			pc = wifi_opclass_find_channel(pe, c->channel);
			if (!pc)
				continue;

			cur = (c->preference & CHANNEL_PREF_MASK) >> 4;
			pp = (pc->preference & CHANNEL_PREF_MASK) >> 4;
			if (pp < cur) {
				c->preference &= CHANNEL_PREF_REASON;
				c->preference |= pp << 4;
			}
		}
	}
}

/* Band of dev's Wi-Fi hop to its parent, or -1 if unknown. */
static int cntlr_bh_hop_band(struct controller *cntlr,
			     const struct bh_topology_dev *dev)
{
	const struct local_iface *pi = dev->bh.parent_iface;
	struct netif_radio *pr;

	if (!pi)
		return -1;

	pr = cntlr_find_radio_with_bssid(cntlr, (uint8_t *)pi->macaddr);

	return (pr && pr->radio_el) ? (int)pr->radio_el->band : -1;
}

/* True if n reaches rd's node over an unbroken same-band Wi-Fi chain. */
static bool cntlr_node_downstream_of_radio(struct controller *cntlr,
					   struct netif_radio *rd,
					   struct node *n)
{
	const uint8_t *up = rd->agent->almacaddr;
	const struct bh_topology_dev *dev;
	int band = rd->radio_el->band;
	int hop;

	if (!is_topology_valid(&cntlr->topology))
		return false;

	dev = topology_find_device(&cntlr->topology, n->almacaddr);
	if (!dev)
		return false;

	while (dev->bh.parent) {
		if (!dev->bh.own_iface ||
		    !topology_media_is_wifi(dev->bh.own_iface->media_type))
			return false;

		hop = cntlr_bh_hop_band(cntlr, dev);
		if (hop >= 0 && hop != band)
			return false;

		if (hwaddr_equal(dev->bh.parent->al_macaddr, up))
			return true;
		dev = dev->bh.parent;
	}

	return false;
}

/* The non-occupancy entry of a 20 MHz channel, if the radio has one */
static struct acs_nop_channel *cntlr_acs_nop_find(struct acs *acs, uint8_t channel)
{
	int i;

	for (i = 0; i < acs->num_nop; i++) {
		if (acs->nop[i].channel == channel)
			return &acs->nop[i];
	}

	return NULL;
}

/* Drop channels whose non-occupancy period has run out */
static void cntlr_acs_nop_expire(struct acs *acs)
{
	int i = 0;

	while (i < acs->num_nop) {
		struct acs_nop_channel *nop = &acs->nop[i];

		if (timestamp_elapsed_sec(&nop->reported) < nop->remaining) {
			i++;
			continue;
		}

		acs->num_nop--;
		if (i < acs->num_nop)
			acs->nop[i] = acs->nop[acs->num_nop];
	}
}

/* Is any 20 MHz channel of 'chan' in the non-occupancy list of 'acs' */
/* Is any 20 MHz channel of 'chan' in the non-occupancy list of 'acs' */
static bool cntlr_acs_is_nop(struct acs *acs, struct wifi_radio_opclass_channel *chan)
{
	int k;

	if (!chan->ctrl_channels[0])
		return cntlr_acs_nop_find(acs, chan->channel) != NULL;

	for (k = 0; k < ARRAY_SIZE(chan->ctrl_channels) && chan->ctrl_channels[k]; k++) {
		if (cntlr_acs_nop_find(acs, chan->ctrl_channels[k]))
			return true;
	}

	return false;
}

/* Does 'radio' operate on a channel in the non-occupancy list of 'acs' */
static bool cntlr_acs_radio_on_nop(struct acs *acs, struct wifi_radio_element *radio)
{
	struct wifi_radio_opclass_channel *chan;
	uint8_t id, channel;

	if (!acs->num_nop)
		return false;

	if (wifi_opclass_get_attr(&radio->cur_opclass, NULL, NULL, &id, &channel))
		return false;

	chan = wifi_opclass_get_channel(&radio->pref_opclass, id, channel);
	if (!chan)
		chan = wifi_opclass_get_channel(&radio->supp_opclass, id, channel);
	if (!chan)
		return cntlr_acs_nop_find(acs, channel) != NULL;

	return cntlr_acs_is_nop(acs, chan);
}

/* Mark every channel that overlaps the non-occupancy list as non-operable */
static void cntlr_acs_opclass_mark_nop(struct wifi_radio_opclass *opclass,
				       struct acs *acs)
{
	int i, j;

	for (i = 0; i < opclass->num_opclass; i++) {
		struct wifi_radio_opclass_entry *e = &opclass->opclass[i];

		for (j = 0; j < e->num_channel; j++) {
			struct wifi_radio_opclass_channel *c = &e->channel[j];

			if (cntlr_acs_is_nop(acs, c))
				c->preference = CHANNEL_PREF_REASON_DFS_NOP;
		}
	}
}

/*
 * Mark the channels any other radio of the mesh has in non-occupancy as
 * non-operable in 'opclass': no radio moves to a channel radar was seen on.
 */
static void cntlr_acs_exclude_mesh_nop(struct controller *cntlr,
				       struct netif_radio *rd,
				       struct wifi_radio_opclass *opclass)
{
	struct node *n = NULL;

	list_for_each_entry(n, &cntlr->agentlist, list) {
		struct netif_radio *r = NULL;

		list_for_each_entry(r, &n->radiolist, list) {
			struct acs *acs = cntlr_radio_get_acs(r);

			if (!acs || !r->radio_el || r->radio_el->band != rd->radio_el->band)
				continue;

			if (r == rd)
				continue;

			cntlr_acs_nop_expire(acs);
			if (!acs->num_nop)
				continue;

			cntlr_acs_opclass_mark_nop(opclass, acs);
			cntlr_dbg(LOG_CHANNEL, "acs common: radio " MACFMT
				  " radar-blocked channels excluded\n",
				  MAC2STR(r->radio_el->macaddr));
		}
	}
}

static void cntrl_acs_radio_common_opclass(struct controller *cntlr, struct netif_radio *rd,
					   struct wifi_radio_opclass *opclass)
{
	struct node *n = NULL;

	memcpy(opclass, &rd->radio_el->pref_opclass, sizeof(*opclass));

	/*
	 * Constrain the pick to what the downstream Wi-Fi chain can share: each
	 * such peer marks its unsupported channels non-operable, and an
	 * ACS-active peer also lowers the common preferences toward its own.
	 */
	list_for_each_entry(n, &cntlr->agentlist, list) {
		struct netif_radio *r = NULL;

		/* only nodes that follow this radio's channel on its band */
		if (!cntlr_node_downstream_of_radio(cntlr, rd, n)) {
			cntlr_trace(LOG_CHANNEL, "acs common: skip node " MACFMT
				    " (does not follow this radio)\n",
				    MAC2STR(n->almacaddr));
			continue;
		}

		list_for_each_entry(r, &n->radiolist, list) {
			struct wifi_radio_opclass *supp, *pref;

			if (!r->radio_el)
				continue;
			if (r->radio_el->band != rd->radio_el->band)
				continue;

			supp = &r->radio_el->supp_opclass;
			if (supp->num_opclass)
				wifi_opclass_mark_unsupported(opclass, supp);

			pref = &r->radio_el->pref_opclass;
			if (cntrl_radio_acs_enabled(r)) {
				cntlr_acs_opclass_min(opclass, pref);
				cntlr_dbg(LOG_CHANNEL, "acs common: peer " MACFMT
					  " merged (capability + preference)\n",
					  MAC2STR(r->radio_el->macaddr));
			} else {
				cntlr_dbg(LOG_CHANNEL, "acs common: peer " MACFMT
					  " merged (capability only, pinned)\n",
					  MAC2STR(r->radio_el->macaddr));
			}
		}
	}

	cntlr_acs_exclude_mesh_nop(cntlr, rd, opclass);

	wifi_opclass_dump(opclass, "acs common-opclass", rd->radio_el->macaddr);
}

int cntlr_acs_radio_channel_recalc(struct node *node, struct netif_radio *rd, struct acs_params *params)
{
	struct wifi_radio_element *radio = rd->radio_el;
	struct controller_config *cfg = &node->cntlr->cfg;
	struct wifi_radio_opclass common_opclass = {};
	struct acs_params acs_params[64] = {};
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	struct acs_params *last_acs;
	int acs_params_num = 0;
	int chan, pref, reas;
	int pref_best = 0;
	int pref_cur = 0;
	uint32_t bw_best = 0;
	uint32_t cac_time = 0;
	int prefered[64] = {0};
	int i, j, r;

	cntlr_trace(LOG_CHANNEL, "acs radio channel recalc " MACFMT " opclass %d bw %d skip_dfs %d\n",
	    MAC2STR(radio->macaddr),
	    params->opclass, params->bw, params->skip_dfs);

	last_acs = cntlr_radio_get_last_acs(rd);
	if (!last_acs)
		return -1;

	memset(last_acs, 0, sizeof(*last_acs));
	last_acs->scan_mid = 0xffff;

	if (!radio->pref_opclass.num_opclass) {
		/* We don't know node preferences yet */
		cntlr_dbg(LOG_CHANNEL, "acs radio channel recalc " MACFMT " - no pref opclass - skip recalc\n",
			  MAC2STR(radio->macaddr));

		params->status = ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT;
		goto out;
	}

	if (cntlr_acs_radio_has_bsta_link(node->cntlr, rd)) {
		/*
		 * Node is leaf with active wifi backhaul. In such leaf should
		 * simple follow parent node. Skip channel switch request.
		 */
		cntlr_dbg(LOG_CHANNEL, "acs radio " MACFMT " - skip switch - bsta link\n",
			  MAC2STR(radio->macaddr));

		params->status = ACS_RECALC_STATUS_BSTA_CONNECTED;
		goto out;
	}

	cntrl_acs_radio_common_opclass(node->cntlr, rd, &common_opclass);
	opclass = &common_opclass;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];

		/* First check if opclass set */
		if (params->opclass && params->opclass != entry->id)
			continue;

		/* Next check if bandwidth set, as a ceiling when the widest is wanted */
		if (params->bw && (params->higest_bandwidth ?
				   entry->bandwidth > params->bw :
				   entry->bandwidth != params->bw))
			continue;

		for (j = 0; j < entry->num_channel; j++) {
			chan = entry->channel[j].channel;
			pref = (entry->channel[j].preference & CHANNEL_PREF_MASK) >> 4;
			reas = entry->channel[j].preference & CHANNEL_PREF_REASON;
			cac_time = entry->channel[j].cac_time;

			cntlr_trace(LOG_CHANNEL, "\tacs check/cmp chan %d pref %d reas %d\n", chan, pref, reas);

			/* Always skip disabled channels */
			if (reas == CHANNEL_PREF_REASON_DFS_NOP)
				continue;
			if (reas == CHANNEL_PREF_REASON_REG_DISALLOWED)
				continue;

			/* Skip channels outside the ACS white list */
			if (!cntlr_acs_has_allowed_ctrl_channel(cfg, radio->band,
								&entry->channel[j]))
				continue;

			/* Current channel preference, judged at its current width */
			if (chan == params->best_channel &&
			    (!params->best_bw || entry->bandwidth == params->best_bw))
				pref_cur = pref;

			/* Skip DFS channels if requested */
			if (params->skip_dfs) {
				if (reas == CHANNEL_PREF_REASON_DFS_AVAILABLE ||
				    reas == CHANNEL_PREF_REASON_DFS_USABLE)
					continue;
			}

			/* Skip non available DFS channels if requested */
			if (params->skip_dfs_not_available && reas == CHANNEL_PREF_REASON_DFS_USABLE)
				continue;

			if (params->metrics_trigger && reas == CHANNEL_PREF_REASON_DFS_USABLE)
				continue;

			/* If background CAC supported and enabled - wait background CAC complete */
			if (radio->bgcac_supported &&
			    reas == CHANNEL_PREF_REASON_DFS_USABLE &&
			    cfg->dfs_cleanup)
				continue;

			if (WARN_ON(acs_params_num >= ARRAY_SIZE(acs_params)))
				break;

			/* Kick best value */
			if (pref > pref_best)
				pref_best = pref;

			acs_params[acs_params_num].best_channel = chan;
			acs_params[acs_params_num].best_opclass = entry->id;
			acs_params[acs_params_num].best_bw = entry->bandwidth;
			acs_params[acs_params_num].best_pref = pref;
			acs_params[acs_params_num].best_cac_time = cac_time;

			acs_params_num++;
		}
	}

	/* The widest bandwidth left decides first, then the preference within it */
	if (params->higest_bandwidth) {
		int bw_top = 0;

		for (i = 0; i < acs_params_num; i++) {
			if (acs_params[i].best_pref && acs_params[i].best_bw > bw_top)
				bw_top = acs_params[i].best_bw;
		}

		pref_best = 0;
		for (i = 0; i < acs_params_num; i++) {
			if (acs_params[i].best_bw == bw_top &&
			    acs_params[i].best_pref > pref_best)
				pref_best = acs_params[i].best_pref;
		}
	}

	if (!pref_best) {
		cntlr_dbg(LOG_CHANNEL, "acs radio channel recalc " MACFMT " - no pref best - skip recalc\n",
			  MAC2STR(radio->macaddr));

		params->status = ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT;
		goto out;
	}

	/* Widest bandwidth reachable among the best-preference channels */
	for (i = 0; i < acs_params_num; i++) {
		if (acs_params[i].best_pref == pref_best &&
		    acs_params[i].best_bw > bw_best)
			bw_best = acs_params[i].best_bw;
	}

	cntlr_trace(LOG_CHANNEL, "acs radio " MACFMT " best pref %d bw %u vs current pref %d bw %u\n",
	    MAC2STR(radio->macaddr), pref_best, bw_best, pref_cur, params->best_bw);

	/* Keep the current channel only if it already carries the best
	 * preference and nothing wider is available at that preference */
	if (pref_cur == pref_best && params->best_bw >= bw_best) {
		cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " current channel %d is the best\n",
			   MAC2STR(node->almacaddr), MAC2STR(radio->macaddr), params->best_channel);

		params->status = ACS_RECALC_STATUS_BEST_ALREADY_SET;
		goto out;
	}

	if (params->metrics_trigger && pref_cur &&
	    ((pref_best - pref_cur) < ACS_METRICS_MIN_GAIN) &&
	    (params->best_bw >= bw_best)) {
		cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT
			  " current channel %d pref %d, best pref %d: gain below %d, keep\n",
			  MAC2STR(node->almacaddr), MAC2STR(radio->macaddr),
			  params->best_channel, pref_cur, pref_best,
			  ACS_METRICS_MIN_GAIN);

		params->status = ACS_RECALC_STATUS_BEST_ALREADY_SET;
		goto out;
	}

	/* Get random channel from best performance, widest bandwidth first */
	for (i = 0, j = 0; i < acs_params_num; i++) {
		if (acs_params[i].best_pref != pref_best)
			continue;

		if (acs_params[i].best_bw != bw_best)
			continue;

		if (j >= ARRAY_SIZE(prefered) - 1)
			break;

		/* Save index in table */
		prefered[j] = i;
		j++;
	}

	if (WARN_ON(!j)) {
		params->status = ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT;
		goto out;
	}

	srandom(time(NULL));
	r = random() % j;

	cntlr_trace(LOG_CHANNEL, "acs radio " MACFMT " table size %d - rand %d, index %d\n",
	    MAC2STR(radio->macaddr), j, r, prefered[r]);

	if (prefered[r] >= acs_params_num) {
		params->status = ACS_RECALC_STATUS_INPUT_DATA_INSUFFICIENT;
		goto out;
	}

	params->best_channel = acs_params[prefered[r]].best_channel;
	params->best_bw = acs_params[prefered[r]].best_bw;
	params->best_opclass = acs_params[prefered[r]].best_opclass;
	params->best_cac_time = acs_params[prefered[r]].best_cac_time;
	params->best_pref = acs_params[prefered[r]].best_pref;
	params->status = ACS_RECALC_STATUS_BEST_SELECTED;


	cntlr_dbg(LOG_CHANNEL, "acs radio " MACFMT " best chan %d/%d opclass %d\n",
	    MAC2STR(radio->macaddr),
	    params->best_channel, params->best_bw, params->best_opclass);

out:
	memcpy(last_acs, params, sizeof(*last_acs));
	timestamp_update(&last_acs->entry_time);

	return params->status != ACS_RECALC_STATUS_BEST_SELECTED;
}

static int cntlr_get_current_acs_params(struct wifi_radio_element *radio, struct acs_params *params)
{
	memset(params, 0, sizeof(*params));

	if (!radio->cur_opclass.num_opclass)
		return -1;

	params->opclass = ctrl_radio_cur_opclass_id(radio);
	params->bw = ctrl_radio_cur_opclass_max_bw(radio);

	params->best_channel = ctrl_radio_cur_opclass_chan(radio);
	params->best_bw = params->bw;
	params->best_opclass = params->opclass;

	return 0;
}

/* Widest bandwidth with a usable non-DFS channel */
static uint32_t cntlr_acs_widest_non_dfs(struct wifi_radio_opclass *opclass)
{
	uint32_t bandwidth = 0;
	int i, j;

	for (i = 0; i < opclass->num_opclass; i++) {
		struct wifi_radio_opclass_entry *entry = &opclass->opclass[i];

		if (entry->bandwidth <= bandwidth)
			continue;

		for (j = 0; j < entry->num_channel; j++) {
			struct wifi_radio_opclass_channel *chan = &entry->channel[j];
			uint8_t reas = chan->preference & CHANNEL_PREF_REASON;

			if (!(chan->preference & CHANNEL_PREF_MASK))
				continue;
			if (reas != CHANNEL_PREF_REASON_UNSPEC)
				continue;

			bandwidth = entry->bandwidth;
			break;
		}
	}

	return bandwidth;
}

/* Recalc the node's radios of 'band', or just 'only' when given */
static void cntlr_acs_node_radios_recalc(struct node *node, const struct netif_radio *only,
					 enum wifi_band band, uint8_t opclass,
					 uint32_t bandwidth, bool skip_dfs, bool prevent_cac,
					 bool highest_bandwidth, bool manual)
{
	struct acs_params cur_acs_params = {};
	struct acs_params acs_params = {};
	uint32_t bw = bandwidth;
	struct netif_radio *r = NULL;
	int ret;

	acs_params.skip_dfs = skip_dfs;
	acs_params.skip_dfs_not_available = prevent_cac;

	cntlr_dbg(LOG_CHANNEL, "acs node channel recalc " MACFMT " opclass %u bandwidth %u skip_dfs %d prevent_cac %d higest_bandwidth %d\n",
	    MAC2STR(node->almacaddr), opclass, bandwidth, acs_params.skip_dfs, acs_params.skip_dfs_not_available, highest_bandwidth);

	list_for_each_entry(r, &node->radiolist, list) {
		struct wifi_radio_opclass req_opclass = {};
		struct acs_params *last_acs;
		enum acs_trigger trigger;
		uint8_t ctrl_channel;

		if (only && r != only)
			continue;

		if (band && band != BAND_ANY && band != r->radio_el->band)
			continue;

		last_acs = cntlr_radio_get_last_acs(r);
		if (!last_acs)
			continue;

		trigger = manual ? ACS_TRIGGER_MANUAL :
				   cntlr_radio_get_acs(r)->trigger;

		/* With ACS off a radar report overrides a pinned channel */
		if (last_acs->status == ACS_RECALC_STATUS_BACKOFF &&
		    trigger != ACS_TRIGGER_RADAR) {
			cntlr_dbg(LOG_CHANNEL, "acs node radio channel recalc " MACFMT " - backoff - skip recalc\n",
				  MAC2STR(r->radio_el->macaddr));
			if (!manual)
				cntlr_acs_trigger_clear(cntlr_radio_get_acs(r));
			continue;
		}

		memset(&acs_params, 0, sizeof(acs_params));
		bw = bandwidth;
		acs_params.skip_dfs = skip_dfs;
		acs_params.skip_dfs_not_available = prevent_cac;
		acs_params.metrics_trigger = (trigger == ACS_TRIGGER_METRICS);

		/* On 5 GHz, target the widest already-cleared bandwidth (bgcac
		 * also counts DFS it clears in the background), or the widest
		 * non-DFS one when DFS is excluded.
		 */
		if (!bandwidth && !opclass && r->radio_el->band == BAND_5) {
			bool available_only = prevent_cac || !r->radio_el->bgcac_supported;

			if (skip_dfs)
				bw = cntlr_acs_widest_non_dfs(&r->radio_el->pref_opclass);
			else
				bw = wifi_opclass_highest_bandwidth(&r->radio_el->pref_opclass, available_only);
			cntlr_dbg(LOG_CHANNEL, "acs node channel recalc " MACFMT " radio " MACFMT " widest bandwidth %d\n",
				  MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr), bw);
		} else if (highest_bandwidth && !bandwidth && !opclass) {
			bw = wifi_opclass_highest_bandwidth(&r->radio_el->pref_opclass, prevent_cac);
			cntlr_dbg(LOG_CHANNEL, "acs node channel recalc " MACFMT " radio " MACFMT " highest bandwidth %d\n",
				  MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr), bw);
		}

		if (opclass) {
			cntlr_get_current_acs_params(r->radio_el, &cur_acs_params);
			acs_params.opclass = opclass;

			if (cur_acs_params.opclass == opclass) {
				acs_params.best_channel = cur_acs_params.best_channel;
				acs_params.best_bw = cur_acs_params.best_bw;
			}
		} else if (bw) {
			cntlr_get_current_acs_params(r->radio_el, &cur_acs_params);
			acs_params.bw = bw;
			/* exclusions can leave nothing at bw: take the widest that is left */
			acs_params.higest_bandwidth = !bandwidth;

			if (cur_acs_params.bw == bw) {
				acs_params.best_channel = cur_acs_params.best_channel;
				acs_params.best_bw = cur_acs_params.best_bw;
			}
		} else {
			if (cntlr_get_current_acs_params(r->radio_el, &cur_acs_params)) {
				cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " - current channel not known\n",
					  MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr));
				if (!manual)
					cntlr_acs_trigger_clear(cntlr_radio_get_acs(r));
				continue;
			}

			/* Leave opclass unpinned so a narrowed radio can widen again. */
			acs_params.best_channel = cur_acs_params.best_channel;
			acs_params.best_bw = cur_acs_params.best_bw;
		}

		ret = cntlr_acs_radio_channel_recalc(node, r, &acs_params);
		if (WARN_ON(ret)) {
			cntlr_acs_decision_done(node, r, last_acs, trigger, 0);
			continue;
		}

		cntlr_trace(LOG_CHANNEL, "acs node " MACFMT " radio " MACFMT " new %d/%d opclass %d vs old %d/%d opclass %d cac_time %u\n",
		    MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr), acs_params.best_channel,
		    acs_params.best_bw, acs_params.best_opclass, cur_acs_params.best_channel,
		    cur_acs_params.bw, cur_acs_params.opclass, acs_params.best_cac_time);

		/* Pick up control channel */
		if (acs_params.best_bw > 40) {
			ctrl_channel = cntrl_acs_radio_ctrl_channel(&node->cntlr->cfg,
							r->radio_el,
							acs_params.best_opclass,
							acs_params.best_channel);
		} else {
			ctrl_channel = acs_params.best_channel;
		}

		/* Build opclass we would like to send: start from the Agent's
		 * reported preferences, lowest to highest preferred score.
		 * Non-selected channels remain valid fallbacks. */
		cntlr_radio_pref_opclass_base(r->radio_el, &req_opclass);
		wifi_opclass_set_pref_least(&req_opclass);

		if (wifi_radio_opclass_update_channel(&req_opclass,
						      wifi_band_to_freqband(r->radio_el->band),
						      ctrl_channel, acs_params.best_bw, 15)) {

			cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " - update opclass failed\n",
				  MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr));
			cntlr_acs_decision_done(node, r, last_acs, trigger,
						ctrl_channel);
			continue;
		}

		wifi_opclass_dump_ex(&req_opclass, "acs_selection", r->radio_el->macaddr, false);

		ret = cntlr_send_channel_selection(node->cntlr, node->almacaddr,
						   r->radio_el->macaddr, &req_opclass);
		if (ret == 0xffff) {
			cntlr_warn(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " send channel switch request failed\n",
				   MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr));
			cntlr_acs_decision_done(node, r, last_acs, trigger,
						ctrl_channel);
			continue;
		}

		cntlr_dbg(LOG_CHANNEL, "acs node " MACFMT " " MACFMT " switch to best channel %d/%d ctrl %d mid %u\n",
			   MAC2STR(node->almacaddr), MAC2STR(r->radio_el->macaddr), acs_params.best_channel,
			   acs_params.best_bw, ctrl_channel, ret);

		last_acs->mid = ret;
		last_acs->status = ACS_RECALC_STATUS_BEST_REQUESTED;
		timestamp_update(&last_acs->entry_time);

		cntlr_acs_decision_done(node, r, last_acs, trigger,
					ctrl_channel);
	}
}

void cntlr_acs_node_channel_recalc(struct node *node, enum wifi_band band, uint8_t opclass,
				   uint32_t bandwidth, bool skip_dfs, bool prevent_cac,
				   bool highest_bandwidth, bool manual)
{
	cntlr_acs_node_radios_recalc(node, NULL, band, opclass, bandwidth,
				     skip_dfs, prevent_cac, highest_bandwidth, manual);
}

static void cntlr_radio_acs_timer(atimer_t *t)
{
	struct acs *acs = container_of(t, struct acs, acs_timer);
	struct netif_radio *r = acs->radio;
	struct controller *c = acs->cntlr;
	struct node *n = acs->node;
	struct acs_params *last_acs;

	last_acs = cntlr_radio_get_last_acs(r);
	if (!last_acs)
		return;

	if (!c->cfg.acs) {
		cntlr_acs_trigger_clear(acs);
		return;
	}

	if (last_acs->status == ACS_RECALC_STATUS_BACKOFF) {
		cntlr_dbg(LOG_CHANNEL, "acs timer recalc (backoff) " MACFMT " " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		timestamp_update(&last_acs->entry_time);
		cntlr_acs_trigger_clear(acs);
		return;
	}

	if (cntlr_acs_radio_has_bsta_link(c, r)) {
		cntlr_dbg(LOG_CHANNEL, "acs timer recalc (bsta link) " MACFMT " " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		last_acs->status = ACS_RECALC_STATUS_BSTA_CONNECTED;
		timestamp_update(&last_acs->entry_time);
		cntlr_acs_trigger_clear(acs);
		return;
	}

	if (last_acs->recalc) {
		cntlr_dbg(LOG_CHANNEL, "acs timer recalc (recalc already set) " MACFMT " " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		return;
	}

	if (c->cfg.acs_scan_before_recalc == false) {
		cntlr_dbg(LOG_CHANNEL, "acs timer recalc node (don't scan) " MACFMT " " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

		last_acs->scan_mid = 0xffff;
		last_acs->recalc = true;

		/* Send node preference request */
		cntlr_acs_send_pref_request(n);
	} else {
		struct acs_radio_metrics *m;
		bool fast = false;

		m = cntlr_radio_get_metrics(r);
		/* Check traffic ongoing */
		if (m && (m->tx || m->rx || m->last_tx || m->last_rx))
			fast = true;

		cntlr_dbg(LOG_CHANNEL, "acs timer recalc node (scan) " MACFMT " " MACFMT " fast %d\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr), fast);

		/* Send scan request */
		last_acs->recalc = true;
		last_acs->scan_mid = cntlr_acs_send_scan_request(n, r, fast);
		if (last_acs->scan_mid != 0xffff) {
			last_acs->status = ACS_RECALC_STATUS_SCAN_REQUESTED;
			timestamp_update(&last_acs->entry_time);
		}
	}
}

void cntlr_acs_recalc(struct controller *c, enum acs_trigger trigger)
{
	struct node *n = NULL;
	uint32_t delay = 10;

	/* Handle main timer - prevent scan/switch at same time */
	list_for_each_entry(n, &c->agentlist, list) {
		struct netif_radio *r = NULL;

		/* Run fresh scan before preference recalc */
		list_for_each_entry(r, &n->radiolist, list) {
			cntlr_dbg(LOG_CHANNEL, "acs setup recalc timer %u seconds " MACFMT " " MACFMT "\n",
				  delay, MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

			if (cntlr_radio_get_acs(r))
				cntlr_radio_get_acs(r)->trigger = trigger;

			/* In the future check more params - possible recalc postpond */
			cntlr_radio_acs_timer_set(r, delay * 1000);
			delay += 60;
		}
	}
}


/* DFS background CAC cleanup */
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

static bool cntlr_dfs_cac_ongoing(struct wifi_radio_element *radio)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	int i, j;

	opclass = &radio->pref_opclass;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];

		for (j = 0; j < entry->num_channel; j++) {
			if (entry->channel[j].dfs == WIFI_RADIO_OPCLASS_CHANNEL_DFS_CAC)
				return true;
		}
	}

	return false;
}

static bool cntlr_dfs_get_usable(struct wifi_radio_opclass_entry *entry, struct acs_cac_data *cac)
{
	uint8_t reas;
	int i;

	for (i = 0; i < entry->num_channel; i++) {
		reas = entry->channel[i].preference & CHANNEL_PREF_REASON;

		if (reas != CHANNEL_PREF_REASON_DFS_USABLE)
			continue;

		/* Check if background CAC supported */
		cac->data.cac_method = cntlr_dfs_cac_method(entry->channel[i].cac_methods);
		if (!cac->data.cac_method)
			continue;

		cac->data.channel = entry->channel[i].channel;
		cac->data.opclass = entry->id;
		cac->cac_time = entry->channel[i].cac_time;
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

static bool cntlr_dfs_get_cac_data(struct wifi_radio_element *radio, struct acs_cac_data *cac, uint16_t bw)
{
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *opclass;
	uint32_t cur_bw = 0;
	uint32_t cur_chan = 0;
	int i;

	if (!bw) {
		cur_bw = ctrl_radio_cur_opclass_max_bw(radio);
		cur_chan = ctrl_radio_cur_opclass_chan(radio);
	} else {
		cur_bw = bw;
		cur_chan = 0;
	}

	if (!cur_bw)
		return false;

	opclass = &radio->pref_opclass;

	for (i = 0; i < opclass->num_opclass; i++) {
		entry = &opclass->opclass[i];

		if (entry->bandwidth != cur_bw)
			continue;

		if (!cntlr_dfs_get_usable(entry, cac))
			continue;

		if (cac->data.channel == cur_chan)
			continue;

		memcpy(cac->data.radio, radio->macaddr, sizeof(cac->data.radio));

		return true;
	}

	return false;
}

void cntlr_dfs_radio_cleanup(struct node *node, struct netif_radio *radio)
{
	struct acs_cac_data cac_data = {};
	struct acs_cac_data *last_cac_data;

	last_cac_data = cntlr_radio_get_last_cac(radio);
	if (!last_cac_data)
		return;

	if (!radio->radio_el->pref_opclass.num_opclass ||
	    !radio->radio_el->cur_opclass.num_opclass) {
		/* We don't know preferences and channels DFS state */
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC not yet " MACFMT "\n", MAC2STR(radio->radio_el->macaddr));
		timestamp_update(&last_cac_data->entry_time);
		last_cac_data->status = ACS_CLEANUP_STATUS_SKIPPED;
		return;
	}

	if (!radio->radio_el->bgcac_supported) {
		/* Some nodes don't even support it */
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC not supported " MACFMT "\n", MAC2STR(radio->radio_el->macaddr));
		timestamp_update(&last_cac_data->entry_time);
		last_cac_data->status = ACS_CLEANUP_STATUS_NOT_SUPPORTED;
		return;
	}

	cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC cleanup " MACFMT "\n", MAC2STR(radio->radio_el->macaddr));
	if (!cntlr_radio_is_ap_iface(radio)) {
		/* Wait controller get proper AP list */
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC no AP ifaces, skip radio\n");
		timestamp_update(&last_cac_data->entry_time);
		last_cac_data->status = ACS_CLEANUP_STATUS_NO_APS;
		return;
	}

	/* So far keep it simple - don't start new CAC request if one ongoing */
	if (cntlr_dfs_cac_ongoing(radio->radio_el)) {
		/* Could be device run own background CAC */
		cntlr_dbg(LOG_CHANNEL, "dfs radio CAC ongoing " MACFMT "\n", MAC2STR(radio->radio_el->macaddr));
		timestamp_update(&last_cac_data->entry_time);
		last_cac_data->status = ACS_CLEANUP_STATUS_ALREADY_ONGOING;
		return;
	}

	if (!cntlr_dfs_get_cac_data(radio->radio_el, &cac_data, 0)) {
		/* First use current bandwidth for clearing. Finally switch to 20MHz for left channels */
		cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC cleanup no channels left check 20MHz\n");
		if (!cntlr_dfs_get_cac_data(radio->radio_el, &cac_data, 20)) {
			cntlr_dbg(LOG_CHANNEL, "dfs radio preCAC cleanup no channels left\n");
			timestamp_update(&last_cac_data->entry_time);
			last_cac_data->status = ACS_CLEANUP_STATUS_ALL_CLEAN;
			return;
		}
	}

	cntlr_info(LOG_CHANNEL, "dfs node " MACFMT " radio " MACFMT " preCAC run chan %d opclass %d\n",
		   MAC2STR(node->almacaddr), MAC2STR(radio->radio_el->macaddr),
		   cac_data.data.channel, cac_data.data.opclass);
	memcpy(last_cac_data, &cac_data, sizeof(*last_cac_data));
	timestamp_update(&last_cac_data->entry_time);
	last_cac_data->status = ACS_CLEANUP_STATUS_SELECTED;

	cac_data.mid = cntlr_send_cac_req(node->cntlr, node->almacaddr, 1, &cac_data.data);

	last_cac_data->mid = cac_data.mid;
	if (cac_data.mid != 0xffff)
		last_cac_data->status = ACS_CLEANUP_STATUS_REQUESTED;
}

void cntlr_dfs_node_cleanup(struct node *node)
{
	struct netif_radio *radio = NULL;

	cntlr_trace(LOG_CHANNEL, "dfs node preCAC cleanup " MACFMT "\n", MAC2STR(node->almacaddr));

	list_for_each_entry(radio, &node->radiolist, list) {
		if (radio->radio_el->band != BAND_5)
			continue;
		cntlr_dfs_radio_cleanup(node, radio);
	}
}

void cntlr_dfs_cleanup(struct controller *c)
{
	struct node *n = NULL;

	list_for_each_entry(n, &c->agentlist, list) {
		cntlr_dfs_node_cleanup(n);
	}
}

/* CMDU callbacks we expect to receive from nodes */
void cntlr_acs_channel_sel_response(struct netif_radio *r, uint16_t mid, uint8_t status)
{
	struct acs_params *acs;

	cntlr_dbg(LOG_CHANNEL, "new channel selection response radio " MACFMT " mid %u status %u\n",
		  MAC2STR(r->radio_el->macaddr), mid, status);

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return;

	if (acs->status != ACS_RECALC_STATUS_BEST_REQUESTED)
		return;

	if (acs->mid != mid)
		return;

	switch (status) {
	case 0:
		acs->status = ACS_RECALC_STATUS_BEST_ACCEPTED;
		break;
	case 0x2:
		acs->status = ACS_RECALC_STATUS_BACKOFF;
		break;
	default:
		acs->status = ACS_RECALC_STATUS_BEST_REJECTED;
		break;
	}

	timestamp_update(&acs->entry_time);
}

/* Returns true when the report completes a switch ACS requested */
bool cntlr_acs_oper_channel_report(struct netif_radio *r)
{
	struct acs_params *acs;
	struct wifi_radio_opclass_entry *entry;
	struct wifi_radio_opclass *cur;
	int i, j;

	cntlr_dbg(LOG_CHANNEL, "new oper channel report radio " MACFMT " %u/%u\n",
		  MAC2STR(r->radio_el->macaddr),
		  ctrl_radio_cur_opclass_ctrl_chan(r->radio_el),
		  ctrl_radio_cur_opclass_max_bw(r->radio_el));

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return false;

	/* a requested DFS channel completes after its CAC */
	if (acs->status != ACS_RECALC_STATUS_BEST_REQUESTED &&
	    acs->status != ACS_RECALC_STATUS_BEST_ACCEPTED &&
	    acs->status != ACS_RECALC_STATUS_BEST_CAC)
		return false;

	cur = &r->radio_el->cur_opclass;
	for (i = 0; i < cur->num_opclass; i++) {
		entry = &cur->opclass[i];

		if (entry->bandwidth != acs->best_bw)
			continue;

		for (j = 0; j < entry->num_channel; j++) {
			if (entry->channel[j].channel == acs->best_channel) {
				acs->status = ACS_RECALC_STATUS_BEST_SET;
				timestamp_update(&acs->entry_time);
				return true;
			}
		}
	}

	/* timeout check - worst case when continous CAC required */
	if (timestamp_elapsed_sec(&acs->entry_time) > 30 + acs->best_cac_time) {
		acs->status = ACS_RECALC_STATUS_BEST_SET_TIMEOUT;
		timestamp_update(&acs->entry_time);
	}

	return false;
}

void cntlr_acs_unsolicited_change(struct node *n, struct netif_radio *r,
				  uint8_t from_channel, uint16_t from_bw,
				  uint8_t from_opclass)
{
	struct wifi_radio_element *re = r->radio_el;
	struct acs *acs = re->acs;
	struct acs_history_entry *e;

	if (!acs)
		return;

	acs->num_unsolicited++;

	e = cntlr_acs_history_add(acs);
	e->unsolicited = true;
	e->from_channel = from_channel;
	e->from_bw = from_bw;
	e->from_opclass = from_opclass;
	e->to_channel = ctrl_radio_cur_opclass_ctrl_chan(re);
	e->to_bw = ctrl_radio_cur_opclass_max_bw(re);
	e->to_opclass = ctrl_radio_cur_opclass_id(re);

	cntlr_info(LOG_CHANNEL, "ACS: agent " MACFMT " radio " MACFMT
		   " channel changed %u/%u -> %u/%u (opclass %u) not solicited by ACS\n",
		   MAC2STR(n->almacaddr), MAC2STR(re->macaddr),
		   e->from_channel, e->from_bw, e->to_channel, e->to_bw,
		   e->to_opclass);
}

void cntlr_acs_cac_completion(struct netif_radio *r, uint8_t classid,
			      uint8_t channel, uint8_t status)
{
	struct acs_params *acs;
	struct acs_cac_data *cac;

	cntlr_dbg(LOG_CHANNEL, "new cac completion radio " MACFMT " opclass %u channel %u status %u\n",
		  MAC2STR(r->radio_el->macaddr), classid, channel, status);

	cac = cntlr_radio_get_last_cac(r);
	if (!cac)
		return;

	acs = cntlr_radio_get_last_acs(r);

	if (cac->status != ACS_CLEANUP_STATUS_REQUESTED)
		return;

	if (cac->data.channel != channel)
		return;
	if (cac->data.opclass != classid)
		return;


	switch (status) {
	case CAC_COMP_REPORT_STATUS_SUCCESSFUL:
		cac->status = ACS_CLEANUP_STATUS_DONE;

		/* Kick ACS recalc - we have new available channel */
		if (acs && acs->scan_mid == 0xffff) {
			cntlr_radio_get_acs(r)->trigger = ACS_TRIGGER_CAC;
			cntlr_radio_acs_timer_set(r, 5 * 1000);
		}
		break;
	case CAC_COMP_REPORT_STATUS_CAC_NOT_SUPPORTED:
	case CAC_COMP_REPORT_STATUS_TOO_BUSY:
	case CAC_COMP_REPORT_STATUS_NON_CONFORMANT:
	case CAC_COMP_REPORT_STATUS_OTHER:
		cac->status = ACS_CLEANUP_STATUS_REJECTED;
		break;
	case CAC_COMP_REPORT_STATUS_RADAR_DETECTED:
		cac->status = ACS_CLEANUP_STATUS_RADAR;
		break;
	default:
		break;
	}
}

/*
 * Track one 20 MHz channel in non-occupancy. A channel is a fresh radar hit
 * when the agent's remaining time is close to the full period and the
 * channel was either not in non-occupancy before or had less time left; a
 * channel that shows up with little time left was hit before this
 * controller heard of it, and one with no time left is not tracked at all.
 */
static void cntlr_acs_nop_add(struct netif_radio *r, struct acs *acs,
			      uint8_t channel, uint16_t remaining)
{
	struct acs_nop_channel *nop;
	bool hit;

	/* a period that has run out, or an agent that gives no time */
	if (!remaining)
		return;

	/* the remaining time is the age of the hit: only a recent one is news */
	hit = (remaining >= (ACS_NOP_PERIOD - ACS_NOP_FRESH_MARGIN));

	nop = cntlr_acs_nop_find(acs, channel);
	if (!nop) {
		if (acs->num_nop >= ACS_NOP_MAX) {
			cntlr_dbg(LOG_CHANNEL, "radio " MACFMT " channel %u in non-occupancy not tracked, list full\n",
				  MAC2STR(r->radio_el->macaddr), channel);
			return;
		}

		nop = &acs->nop[acs->num_nop++];
		nop->channel = channel;
		nop->fresh = hit;
	} else if (hit && remaining > nop->remaining) {
		/* the period started over: radar hit the channel again */
		nop->fresh = true;
	}

	nop->remaining = remaining;
	timestamp_update(&nop->reported);

	cntlr_dbg(LOG_CHANNEL, "radio " MACFMT " channel %u in non-occupancy, %u s left%s\n",
		  MAC2STR(r->radio_el->macaddr), channel, remaining,
		  nop->fresh ? " (new)" : "");
}

/* The 5 GHz channels that need radar detection, the same in every domain */
static bool cntlr_acs_dfs_channel(uint8_t channel)
{
	return (channel >= 52 && channel <= 64) || (channel >= 100 && channel <= 144);
}

/* Bandwidth of one of the radio's operating classes, 0 when unknown */
static int cntlr_acs_opclass_bandwidth(struct netif_radio *r, uint8_t opclass)
{
	struct wifi_radio_opclass_entry *entry;

	entry = wifi_opclass_find_entry(&r->radio_el->supp_opclass, opclass);
	if (!entry)
		entry = wifi_opclass_find_entry(&r->radio_el->pref_opclass, opclass);

	return entry ? entry->bandwidth : 0;
}

/* Put the DFS 20 MHz channels of a wide block into non-occupancy */
static void cntlr_acs_nop_add_block(struct netif_radio *r, struct acs *acs,
				    uint8_t opclass, uint8_t channel,
				    uint16_t remaining)
{
	struct wifi_radio_opclass_channel *chan;
	int k;

	chan = wifi_opclass_get_channel(&r->radio_el->supp_opclass, opclass, channel);
	if (!chan)
		chan = wifi_opclass_get_channel(&r->radio_el->pref_opclass, opclass, channel);
	if (!chan)
		return;

	for (k = 0; k < ARRAY_SIZE(chan->ctrl_channels) && chan->ctrl_channels[k]; k++) {
		if (cntlr_acs_dfs_channel(chan->ctrl_channels[k]))
			cntlr_acs_nop_add(r, acs, chan->ctrl_channels[k], remaining);
	}
}

/*
 * The non-occupancy list of a CAC Status Report. An agent lists a blocked
 * channel once per operating class it supports, and the entry of a wide
 * class carries the longest time of the channels it covers. The 20 MHz
 * entries therefore say it all; the wide ones are only broken down for
 * an agent that reports nothing else.
 */
void cntlr_acs_nop_report(struct netif_radio *r,
			  const struct acs_nop_entry *entries, int num)
{
	struct acs *acs = cntlr_radio_get_acs(r);
	bool narrow = false;
	int i;

	if (!acs)
		return;

	cntlr_acs_nop_expire(acs);

	for (i = 0; i < num; i++) {
		if (cntlr_acs_opclass_bandwidth(r, entries[i].opclass) != 20)
			continue;

		cntlr_acs_nop_add(r, acs, entries[i].channel, entries[i].remaining);
		narrow = true;
	}

	if (narrow)
		return;

	for (i = 0; i < num; i++) {
		if (cntlr_acs_opclass_bandwidth(r, entries[i].opclass) <= 20)
			continue;

		cntlr_acs_nop_add_block(r, acs, entries[i].opclass,
					entries[i].channel, entries[i].remaining);
	}
}

/* Channels the current report marked as fresh radar hits; clears the marks */
static int cntlr_acs_nop_fresh(struct acs *acs, uint8_t *channels, int max)
{
	int i, num = 0;

	for (i = 0; i < acs->num_nop; i++) {
		if (!acs->nop[i].fresh)
			continue;

		acs->nop[i].fresh = false;
		if (num < max)
			channels[num++] = acs->nop[i].channel;
	}

	return num;
}

/*
 * A radar report matters when the reporting radio carries, or just lost,
 * a Wi-Fi backhaul. An agent on Ethernet keeps its uplink whatever its
 * radio does, so nothing has to move for it.
 */
static bool cntlr_acs_radar_on_wifi_bh(struct controller *cntlr, struct node *n,
				       struct netif_radio *r)
{
	const struct bh_topology_dev *dev;

	if (hwaddr_is_zero(r->radio_el->bsta.macaddr))
		return false;

	if (!is_topology_valid(&cntlr->topology))
		return true;

	dev = topology_find_device(&cntlr->topology, n->almacaddr);
	if (!dev)
		return true;

	/* the root of the tree has no uplink to lose; an orphan may have one */
	if (dev->bh.depth == 0)
		return false;

	if (!dev->bh.own_iface)
		return true;

	return topology_media_is_wifi(dev->bh.own_iface->media_type);
}

/* A radio on the radar channels that no CSA will move: a root radio or the reporter */
static bool cntlr_acs_radar_needs_move(struct controller *c, struct node *node,
				       struct netif_radio *radio,
				       struct netif_radio *reporter_radio,
				       struct acs *reporter)
{
	if (radio->radio_el->band != BAND_5 || !cntlr_radio_get_acs(radio))
		return false;

	if (cntlr_acs_radio_has_bsta_link(c, radio))
		return false;

	if (radio == reporter_radio)
		return true;

	if (cntlr_acs_radar_on_wifi_bh(c, node, radio))
		return false;

	return cntlr_acs_radio_on_nop(reporter, radio->radio_el);
}

static void cntlr_acs_radar_move_radio(struct node *n, struct netif_radio *r,
				       uint8_t channel, struct node *node,
				       struct netif_radio *radio)
{
	struct acs *acs = cntlr_radio_get_acs(radio);

	cntlr_info(LOG_CHANNEL, "ACS: agent " MACFMT " radio " MACFMT " reports radar, channel %u in non-occupancy - ACS off, move radio " MACFMT " to a non-DFS channel\n",
		   MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr),
		   channel, MAC2STR(radio->radio_el->macaddr));

	acs->trigger = ACS_TRIGGER_RADAR;
	memset(&acs->metric, 0, sizeof(acs->metric));
	cntlr_acs_node_radios_recalc(node, radio, BAND_5, 0, 0,
				     true, true, false, false);
}

/*
 * With ACS off, move every 5 GHz radio on the radar channels that has no
 * Wi-Fi uplink to the widest non-DFS channel; the others follow by CSA.
 */
static void cntlr_acs_radar_leave_dfs(struct node *n, struct netif_radio *r,
				      struct acs *reporter, uint8_t channel)
{
	struct controller *c = n->cntlr;
	struct node *node = NULL;

	if (!cntlr_acs_radar_on_wifi_bh(c, n, r)) {
		cntlr_dbg(LOG_CHANNEL, "agent " MACFMT " radio " MACFMT " reports radar, channel %u in non-occupancy - no Wi-Fi backhaul, nothing to move\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr),
			  channel);
		return;
	}

	list_for_each_entry(node, &c->agentlist, list) {
		struct netif_radio *radio = NULL;

		list_for_each_entry(radio, &node->radiolist, list) {
			if (cntlr_acs_radar_needs_move(c, node, radio, r, reporter))
				cntlr_acs_radar_move_radio(n, r, channel, node, radio);
		}
	}
}

static void cntlr_acs_notify_radar(struct node *n, struct netif_radio *r,
				   uint8_t *channels, int num)
{
	struct controller *c = n->cntlr;
	struct blob_buf bb = {};
	void *d, *a;
	int i;

	blob_buf_init(&bb, 0);
	blobmsg_add_string(&bb, "event", CNTLR_EVENT_RADAR_DETECTED);
	d = blobmsg_open_table(&bb, "data");
	blobmsg_add_macaddr(&bb, "agent", n->almacaddr);
	blobmsg_add_macaddr(&bb, "radio", r->radio_el->macaddr);
	a = blobmsg_open_array(&bb, "channels");
	for (i = 0; i < num; i++)
		blobmsg_add_u32(&bb, NULL, channels[i]);
	blobmsg_close_array(&bb, a);
	blobmsg_close_table(&bb, d);
	ubus_send_event(c->ubus_ctx, "map.controller", bb.head);
	blob_buf_free(&bb);
}

static bool cntlr_acs_radar_recalc(struct node *n, struct netif_radio *r,
				   uint8_t channel, struct netif_radio *target)
{
	struct acs *acs = cntlr_radio_get_acs(target);

	/* a recalc already waiting for this report covers the radar */
	if (!cntrl_radio_acs_enabled(target) || acs->last_acs.recalc)
		return false;

	cntlr_info(LOG_CHANNEL, "ACS: agent " MACFMT " radio " MACFMT " reports radar, channel %u in non-occupancy - recalc radio " MACFMT "\n",
		   MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr),
		   channel, MAC2STR(target->radio_el->macaddr));

	acs->trigger = ACS_TRIGGER_RADAR;
	memset(&acs->metric, 0, sizeof(acs->metric));

	/* Trigger scan/pref_req and get fresh preference report */
	cntlr_radio_acs_timer_set(target, 5 * 1000);
	return true;
}

/* Re-evaluate a radio's channel when its agent reports a new radar hit */
static void cntlr_acs_radar_check(struct node *n, struct netif_radio *r)
{
	struct acs *reporter = cntlr_radio_get_acs(r);
	struct controller *c = n->cntlr;
	uint8_t channels[ACS_NOP_MAX];
	struct node *node = NULL;
	bool moved = false;
	int num;

	if (!reporter || r->radio_el->band != BAND_5)
		return;

	num = cntlr_acs_nop_fresh(reporter, channels, ARRAY_SIZE(channels));

	if (!num)
		return;

	cntlr_acs_notify_radar(n, r, channels, num);

	if (!c->cfg.acs) {
		cntlr_acs_radar_leave_dfs(n, r, reporter, channels[0]);
		return;
	}

	/* move every radio on a channel that has hit radar, a bSTA follows its parent */
	list_for_each_entry(node, &c->agentlist, list) {
		struct netif_radio *radio = NULL;

		list_for_each_entry(radio, &node->radiolist, list) {
			if (radio == r || !radio->radio_el ||
			    radio->radio_el->band != BAND_5 || !cntlr_radio_get_acs(radio))
				continue;

			if (cntlr_acs_radio_has_bsta_link(c, radio))
				continue;

			if (cntlr_acs_radio_on_nop(reporter, radio->radio_el))
				moved |= cntlr_acs_radar_recalc(n, r, channels[0], radio);
		}
	}

	if (!moved)
		cntlr_acs_radar_recalc(n, r, channels[0], r);
}

void cntlr_acs_channel_pref_report(struct node *n, struct netif_radio *r)
{
	struct acs_params *acs;
	struct acs_cac_data *cac;

	cntlr_dbg(LOG_CHANNEL, "new pref report node " MACFMT " radio " MACFMT "\n",
		  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

	cac = cntlr_radio_get_last_cac(r);
	if (!cac)
		return;

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return;

	cntlr_acs_radar_check(n, r);

	/* A pending recalc must not survive ACS being turned off. */
	if (acs->recalc && !n->cntlr->cfg.acs) {
		acs->recalc = false;
		acs->scan_mid = 0xffff;
		return;
	}

	/* ACS status update */
	if (acs->status == ACS_RECALC_STATUS_BEST_REQUESTED ||
	    acs->status == ACS_RECALC_STATUS_BEST_ACCEPTED) {
		struct wifi_radio_opclass_channel *chan;

		chan = wifi_opclass_get_channel(&r->radio_el->pref_opclass,
						acs->best_opclass,
						acs->best_channel);
		if (chan) {
			switch (chan->dfs) {
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_CAC:
				acs->status = ACS_RECALC_STATUS_BEST_CAC;
				timestamp_update(&acs->entry_time);
				break;
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_NOP:
				acs->status = ACS_RECALC_STATUS_BEST_CAC_RADAR;
				timestamp_update(&acs->entry_time);
				break;
			default:
				break;
			}
		}
	}

	/* Background CAC status update */
	if (cac->status == ACS_CLEANUP_STATUS_REQUESTED ||
	    cac->status == ACS_CLEANUP_STATUS_ACCEPTED ||
	    cac->status == ACS_CLEANUP_STATUS_TIMEOUT) {
		struct wifi_radio_opclass_channel *chan;

		chan = wifi_opclass_get_channel(&r->radio_el->pref_opclass,
						cac->data.opclass,
						cac->data.channel);
		if (chan) {
			switch (chan->dfs) {
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_AVAILABLE:
				cac->status = ACS_CLEANUP_STATUS_DONE;
				break;
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_CAC:
				cac->status = ACS_CLEANUP_STATUS_ACCEPTED;
				break;
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_NOP:
				cac->status = ACS_CLEANUP_STATUS_RADAR;
				break;
			case WIFI_RADIO_OPCLASS_CHANNEL_DFS_USABLE:
				/* change CAC -> USABLE - abort possible */
				if (cac->status == ACS_CLEANUP_STATUS_ACCEPTED)
					cac->status = ACS_CLEANUP_STATUS_REJECTED;
				if (timestamp_elapsed_sec(&cac->entry_time) > 30 + cac->cac_time)
					cac->status = ACS_CLEANUP_STATUS_TIMEOUT;
				break;
			default:
				break;
			}
		}
	}

	/* Kick CAC background clearing */
	if (n->cntlr->cfg.dfs_cleanup &&
	    r->radio_el->band == BAND_5 &&
	    r->radio_el->bgcac_supported &&
	    cac->status != ACS_CLEANUP_STATUS_REQUESTED &&
	    cac->status != ACS_CLEANUP_STATUS_ACCEPTED &&
	    n->cntlr->cfg.acs) {
		cntlr_dbg(LOG_CHANNEL, "kick dfs cleanup " MACFMT " radio " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

		cntlr_dfs_radio_cleanup(n, r);
	}

	if (!cntrl_radio_acs_enabled(r)) {
		cntlr_dbg(LOG_CHANNEL, "new pref report node " MACFMT " radio " MACFMT " - ACS disabled\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		acs->status = ACS_RECALC_STATUS_BACKOFF;
	} else {
		cntlr_dbg(LOG_CHANNEL, "new pref report node " MACFMT " radio " MACFMT " - ACS enabled\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		if (acs->status == ACS_RECALC_STATUS_BACKOFF)
			acs->status = ACS_RECALC_STATUS_SKIPPED;
	}

	/* Kick ACS recalc code */
	if (acs->recalc && n->cntlr->cfg.acs && acs->scan_mid == 0xffff) {
		cntlr_dbg(LOG_CHANNEL, "kick acs reclac " MACFMT " radio " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

		acs->recalc = false;
		cntlr_acs_node_channel_recalc(n, r->radio_el->band, 0, 0,
				n->cntlr->cfg.acs_skip_dfs,
				n->cntlr->cfg.acs_prevent_cac,
				n->cntlr->cfg.acs_highest_bandwidth, false);
	}
}

static uint8_t ewma(uint8_t cur, uint8_t prev, uint8_t alpha)
{
	uint8_t new;

	if (alpha > 100)
		alpha = 100;

	new = (alpha * cur)/100 + ((100 - alpha) * prev) / 100;

	return new;
}

static bool cntlr_acs_radio_add_and_check_metrics(struct netif_radio *r, uint8_t anpi, uint8_t obss,
						  uint8_t tx, uint8_t rx,
						  struct acs_metric_trigger *mt)
{
	struct acs_radio_metrics *m;
	struct acs_radio_metrics_entry *last, *next;
	uint8_t channel;
	uint16_t bandwidth;

	m = cntlr_radio_get_metrics(r);
	if (!m)
		return false;

	last = &m->entry[m->idx];

	channel = ctrl_radio_cur_opclass_ctrl_chan(r->radio_el);
	bandwidth = ctrl_radio_cur_opclass_max_bw(r->radio_el);

	if (m->channel != channel || m->bandwidth != bandwidth) {
		cntlr_dbg(LOG_CHANNEL, "radio " MACFMT " %s CSA %u/%u -> %u/%u reset metrics\n",
			  MAC2STR(r->radio_el->macaddr), __func__,
			  m->channel, m->bandwidth,
			  channel, bandwidth);

		timestamp_update(&last->time);
		last->channel = 0;
		last->bandwidth = 0;

		m->anpi = 0;
		m->obss = 0;
		m->tx = 0;
		m->rx = 0;

		m->last_tx = 0;
		m->last_rx = 0;
		m->pending.metric = ACS_METRIC_NONE;
	}

	timestamp_update(&m->time);
	m->anpi = ewma(anpi, m->anpi, 60);
	m->obss = ewma(obss, m->obss, 60);
	m->tx = ewma(tx, m->tx, 60);
	m->rx = ewma(rx, m->rx, 60);

	m->last_tx = tx;
	m->last_rx = rx;

	m->channel = channel;
	m->bandwidth = bandwidth;

	cntlr_trace(LOG_CHANNEL, "radio (%u/%u) ewma metrics " MACFMT " anpi %u obss %u tx %u rx %u\n",
		    m->channel, m->bandwidth, MAC2STR(r->radio_el->macaddr), m->anpi, m->obss, m->tx, m->rx);

	/* Update ring buffer */
	if (timestamp_invalid(&last->time))
		timestamp_update(&last->time);

	/* Save/check data to ring buffer each 300 seconds */
	if (timestamp_elapsed_sec(&last->time) >= 300) {
		m->idx++;
		m->idx %= ARRAY_SIZE(m->entry);

		next = &m->entry[m->idx];

		/* Save current data */
		timestamp_update(&next->time);
		next->channel = m->channel;
		next->bandwidth = m->bandwidth;

		next->anpi = m->anpi;
		next->obss = m->obss;
		next->tx = m->tx;
		next->rx = m->rx;

		cntlr_dbg(LOG_CHANNEL, "metrics[%u] radio (%u/%u vs %u/%u) " MACFMT " anpi %u (%d) obss %u (%d) tx %u (%d) rx %u (%d)\n",
			  m->idx, next->channel, next->bandwidth, last->channel, last->bandwidth, MAC2STR(r->radio_el->macaddr), next->anpi,
			  next->anpi - last->anpi, next->obss, next->obss - last->obss,
			  next->tx, next->tx - last->tx,
			  next->rx, next->rx - last->rx);

		/* Don't compare metrics for different channel/bandwidth */
		if (last->channel != next->channel ||
		    last->bandwidth != next->bandwidth) {
			m->pending.metric = ACS_METRIC_NONE;
			return false;
		}

		/* A rise seen at the previous snapshot must still hold
		 * against the same baseline, or it was a short burst not
		 * worth a channel change
		 */
		if (m->pending.metric != ACS_METRIC_NONE) {
			int cur = (m->pending.metric == ACS_METRIC_OBSS) ?
				  next->obss : next->anpi;

			if (cur - m->pending.prev > m->pending.threshold) {
				*mt = m->pending;
				mt->cur = cur;
				m->pending.metric = ACS_METRIC_NONE;
				return true;
			}

			cntlr_dbg(LOG_CHANNEL, "metrics radio " MACFMT
				  " %s rise %d -> %d not sustained (now %d)\n",
				  MAC2STR(r->radio_el->macaddr), acs_metric_name(m->pending.metric),
				  m->pending.prev, m->pending.cur, cur);
			m->pending.metric = ACS_METRIC_NONE;
		}

		/* If other BSS busy increase - worth to check it (100% == 255) */
		if (next->obss - last->obss > 30) {
			m->pending.metric = ACS_METRIC_OBSS;
			m->pending.prev = last->obss;
			m->pending.cur = next->obss;
			m->pending.threshold = 30;
		} else if (next->anpi - last->anpi > 20) {
			/* If noise level worst - worth to check it (0.5 dBm) */
			m->pending.metric = ACS_METRIC_ANPI;
			m->pending.prev = last->anpi;
			m->pending.cur = next->anpi;
			m->pending.threshold = 20;
		}

		if (m->pending.metric != ACS_METRIC_NONE)
			cntlr_dbg(LOG_CHANNEL, "metrics radio " MACFMT
				  " %s rise %d -> %d (> +%d), confirm at next snapshot\n",
				  MAC2STR(r->radio_el->macaddr), acs_metric_name(m->pending.metric),
				  m->pending.prev, m->pending.cur, m->pending.threshold);
	}

	return false;
}

/* tx+rx airtime of a radio 'back' snapshots before its latest one, or -1 */
static int cntlr_acs_radio_airtime_at(struct acs_radio_metrics *m, int back,
				      uint8_t channel)
{
	int idx = (m->idx + ARRAY_SIZE(m->entry) - back) % ARRAY_SIZE(m->entry);
	struct acs_radio_metrics_entry *e = &m->entry[idx];

	if (!e->time.tv_sec || e->channel != channel)
		return -1;

	return e->tx + e->rx;
}

/* A repeater's clients count as other BSS traffic on the parent radio, and
 * the repeater follows a channel change, so moving away from the mesh's own
 * airtime does not help. Only the mesh airtime added over the same two
 * snapshots as the rise can explain it; what was there before is in prev.
 */
static bool cntlr_acs_rise_is_mesh_traffic(struct controller *c,
					   struct netif_radio *r,
					   struct acs_metric_trigger *mt)
{
	struct acs_radio_metrics *m = cntlr_radio_get_metrics(r);
	struct netif_radio *other = NULL;
	struct node *n = NULL;
	int now, before;
	int mesh = 0;

	if (!m || mt->metric != ACS_METRIC_OBSS)
		return false;

	list_for_each_entry(n, &c->agentlist, list) {
		list_for_each_entry(other, &n->radiolist, list) {
			struct acs_radio_metrics *om;

			if (other == r || other->radio_el->band != r->radio_el->band)
				continue;

			om = cntlr_radio_get_metrics(other);
			if (!om || om->channel != m->channel)
				continue;

			now = cntlr_acs_radio_airtime_at(om, 0, m->channel);
			before = cntlr_acs_radio_airtime_at(om, 2, m->channel);
			if (now < 0 || before < 0)
				continue;

			mesh += now - before;
		}
	}

	if (mesh * 2 < mt->cur - mt->prev)
		return false;

	cntlr_dbg(LOG_CHANNEL, "metrics radio " MACFMT
		  " obss rise %d -> %d matches a mesh airtime rise of %d on channel %u, keep\n",
		  MAC2STR(r->radio_el->macaddr), mt->prev, mt->cur, mesh, m->channel);

	return true;
}

void cntlr_acs_radio_metrics(struct node *n, struct netif_radio *r,
			     uint8_t anpi, uint8_t obss,
			     uint8_t tx, uint8_t rx)
{
	struct acs_metric_trigger mt = {0};
	struct acs_params *acs;
	struct acs_cac_data *cac;

	cntlr_trace(LOG_CHANNEL, "new radio metrics node " MACFMT " radio " MACFMT " anpi %u busy %u tx %u rx %u\n",
		    MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr), anpi, obss, tx, rx);

	cac = cntlr_radio_get_last_cac(r);
	if (!cac)
		return;

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return;

	/* Kick CAC background clearing - check AP apears */
	if (n->cntlr->cfg.dfs_cleanup &&
	    r->radio_el->band == BAND_5 &&
	    r->radio_el->bgcac_supported &&
	    cac->status == ACS_CLEANUP_STATUS_NO_APS &&
	    timestamp_elapsed_sec(&cac->entry_time) >= 30 &&
	    n->cntlr->cfg.acs) {
		cntlr_dbg(LOG_CHANNEL, "kick dfs cleanup (NO_APS before) " MACFMT " radio " MACFMT "\n",
			  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));
		cntlr_dfs_radio_cleanup(n, r);
	}

	if (!n->cntlr->cfg.acs)
		return;

	/* Store data for future use/compare */
	if (!cntlr_acs_radio_add_and_check_metrics(r, anpi, obss, tx, rx, &mt))
		return;

	if (cntlr_acs_rise_is_mesh_traffic(n->cntlr, r, &mt))
		return;

	/* running on a schedule, ignore what the metrics say */
	if (n->cntlr->cfg.num_acs_time)
		return;

	/* Smth changed in current channel noise/busy */
	cntlr_dbg(LOG_CHANNEL, "issue ACS recalc due to metrics (request fresh pref) " MACFMT " radio " MACFMT " %s %d -> %d (> +%d)\n",
		  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr),
		  acs_metric_name(mt.metric), mt.prev, mt.cur, mt.threshold);

	cntlr_radio_get_acs(r)->trigger = ACS_TRIGGER_METRICS;
	cntlr_radio_get_acs(r)->metric = mt;

	/* Trigger scan/pref_req and get fresh preference report */
	cntlr_radio_acs_timer_set(r, 5 * 1000);
}

void cntlr_acs_scan_report(struct node *n, struct netif_radio *r, uint16_t mid)
{
	struct acs_params *acs;

	cntlr_dbg(LOG_CHANNEL, "new scan report node " MACFMT " radio " MACFMT " mid %u\n",
		  MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr), mid);

	acs = cntlr_radio_get_last_acs(r);
	if (!acs)
		return;

	if (!n->cntlr->cfg.acs)
		return;

	/* Scan done for this radio, safe to switch channel */
	if (acs->recalc && acs->scan_mid != 0xffff) {
		acs->status = ACS_RECALC_STATUS_SCAN_DONE;
		timestamp_update(&acs->entry_time);
	}

	acs->scan_mid = 0xffff;

	/* Request fresh preferences if required */
	if (cntlr_node_pref_opclass_expired(n, 10) || acs->recalc)
		/* Preference responose with new data will trigger actions */
		cntlr_acs_send_pref_request(n);
}

void cntlr_acs_dev_supp_opclass(struct node *n, struct netif_radio *r)
{
	cntlr_trace(LOG_CHANNEL, "new dev supp opclass " MACFMT " radio " MACFMT "\n",
		    MAC2STR(n->almacaddr), MAC2STR(r->radio_el->macaddr));

	if (r->radio_el->pref_opclass.num_opclass == 0)
		cntlr_acs_send_pref_request(n);
}
