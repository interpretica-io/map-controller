/*
 * rcpi.c - RCPI based STA steering.
 *
 * Copyright (C) 2022 IOPSYS Software Solutions AB. All rights reserved.
 *
 * See LICENSE file for license related information.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <libubox/list.h>

#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <uci.h>

#include <easy/easy.h>
#include <wifidefs.h>
#include <cmdu.h>
#include <1905_tlvs.h>
#include <i1905_wsc.h>
#include <easymesh.h>

#include "wifi_dataelements.h"
#include "wifi_opclass.h"

#include "timer.h"
#include "utils.h"
#include "debug.h"
#include "steer.h"

#include "cntlr_commands_impl.h"

#define RCPI_PLUGIN_NAME             "rcpi"

#define DEFAULT_RCPI_THRESHOLD       86	/* = -67 dBm */
#define DEFAULT_RCPI_HYSTERESIS      10	/* = 5dBm */
#define DEFAULT_RCPI_DIFFSNR         16	/* = 8dB */

#define DEFAULT_RCPI_LOW_CNT         4
#define DEFAULT_RCPI_HIGH_CNT        7

#define DEFAULT_STEER_RETRY_INT      30        /* 30s */
#define DEFAULT_STEER_INT            180       /* 180s */
#define DEFAULT_STEER_DISABLE_INT    600       /* 600s */


/* per-sta steer context data */
struct rcpi_steer_sta_data {
	uint8_t macaddr[6];
	uint8_t rcpi[32];	/* last 32 samples of avg-rcpi */
	uint8_t rcpi_hysteresis;
	uint8_t rcpi_low_trigger_cnt;
	uint8_t rcpi_high_trigger_cnt;
	uint8_t diffsnr;
	time_t bcn_query_time;
	atimer_t bcn_query_timer;
	struct list_head list;
};

/* rcpi plugin private config options.
 *
 * config sta-steer 'rcpi'
 *	option enabled '1              # rcpi plugin is enabled or not
 *	option steer_retry_int '30'    # steer retry interval in seconds
 *	option steer_int '180'         # steer interval in seconds
 *	option steer_disable_int '600' # steer disable interval in seconds
 *	option diffsnr '8'             # target-AP should be better by this SNR (in dB)
 *	option bandsteer '0            # steer to different band
 *	option use_bcn_metrics '1'     # use Beacon Report in steering decision
 *	option use_usta_metrics '1'    # use unassociated sta metrics from neighboring APs
 *	option max_steer_attempt '-1'  # max steer attempts in a connection session
 *
 */

/* rcpi private context */
struct rcpi_steer_control {
	bool enabled;
	uint8_t rcpi_hysteresis;
	uint8_t rcpi_threshold;
	uint8_t report_rcpi_threshold;
	uint8_t diffsnr;
	bool bandsteer;
	int max_btm_attempt;
	uint32_t steer_int;
	uint32_t steer_retry_int;
	uint32_t steer_disable_int;
	bool use_bcn_metrics;
	bool use_usta_metrics;
	uint32_t sta_count;
	struct list_head stalist;
	atimer_t t;
	void *self;	/* our steer_control struct */
};

static int rcpi_steer_init(void **priv);
static int rcpi_steer_configure(void *priv, void *config_section);
static int rcpi_steer_exit(void *priv);

static int is_meas_old(time_t t, uint32_t age)
{
	time_t now = time(NULL);

	return (difftime(now, t) > age) ? 1 : 0;
}


static bool is_bandsteer_allowed(void *priv)
{
	struct rcpi_steer_control *sc = (struct rcpi_steer_control *)priv;

	if (sc->bandsteer) {
		cntlr_dbg(LOG_STEER,
			  "%s: bandsteer is allowed\n",
			  __func__);
		return true;
	}

	cntlr_dbg(LOG_STEER,
		  "%s: bandsteer is not allowed\n",
		  __func__);
	return false;
}

struct rcpi_steer_sta_data *rcpi_lookup_sta(struct rcpi_steer_control *ctl,
					    uint8_t *macaddr)
{
	struct rcpi_steer_sta_data *st = NULL;

	list_for_each_entry(st, &ctl->stalist, list) {
		if (!memcmp(st->macaddr, macaddr, 6))
			return st;
	}

	return NULL;
}

int rcpi_query_sta_metrics(struct rcpi_steer_control *sc, struct steer_sta *s)
{
	void *cntlr = ((struct steer_control *)(sc->self))->controller;
	struct blob_buf bi = { 0 };
	struct blob_buf bo = { 0 };
	char stamac[18] = {0};
	char agent[18] = {0};
	int ret = 0;


	cntlr_dbg(LOG_STEER, "%s: Enter\n", __func__);
	blob_buf_init(&bi, 0);
	blob_buf_init(&bo, 0);

	hwaddr_ntoa(s->bss.agent, agent);
	blobmsg_add_string(&bi, "agent", agent);

	hwaddr_ntoa(s->sta->macaddr, stamac);
	blobmsg_add_string(&bi, "sta", stamac);

	ret = COMMAND(query_sta_metrics)(cntlr, bi.head, &bo);
	if (!ret) {
		struct blob_attr *tb[2];
		const struct blobmsg_policy rattr[2] = {
			[0] = { .name = "mid", .type = BLOBMSG_TYPE_INT32 },
			[1] = { .name = "status", .type = BLOBMSG_TYPE_STRING }
		};

		blobmsg_parse(rattr, 2, tb, blob_data(bo.head), blob_len(bo.head));

		if (tb[0]) {
			uint16_t req_mid = blobmsg_get_u32(tb[0]);

			cntlr_dbg(LOG_STEER, "%s: Request STA-Metrics cmdu mid = %hu\n",
				  __func__, req_mid);
		}
	} else {
		cntlr_dbg(LOG_STEER, "%s: failed to Request STA-Metrics\n", __func__);
	}

	blob_buf_free(&bi);
	blob_buf_free(&bo);

	cntlr_dbg(LOG_STEER, "%s: Exit\n", __func__);
	return ret;
}

int rcpi_query_unassoc_sta_metrics(struct rcpi_steer_control *sc, struct steer_sta *s)
{
	void *cntlr = ((struct steer_control *)(sc->self))->controller;
	struct steer_sta_target_bss *nbr = NULL;
	char stamac[18] = {0};
	int ret = 0;

	cntlr_dbg(LOG_STEER, "%s: Enter\n", __func__);

	if (!s->nbrlist)
		return -1;

	hwaddr_ntoa(s->sta->macaddr, stamac);

	/* Request unassoc-sta-metrics reports from all neighbor fBSSs */
	list_for_each_entry(nbr, s->nbrlist, list) {
		struct blob_buf bi = { 0 };
		struct blob_buf bo = { 0 };
		char agent[18] = {0};
		void *arr;

		blob_buf_init(&bi, 0);
		blob_buf_init(&bo, 0);

		hwaddr_ntoa(nbr->agent, agent);
		blobmsg_add_string(&bi, "agent", agent);
		arr = blobmsg_open_array(&bi, "stalist");
		blobmsg_add_string(&bi, "", stamac);
		blobmsg_close_array(&bi, arr);

		ret = COMMAND(query_unassoc_sta_metrics)(cntlr, bi.head, &bo);
		if (!ret) {
			struct blob_attr *tb[2];
			const struct blobmsg_policy rattr[2] = {
				[0] = { .name = "mid", .type = BLOBMSG_TYPE_INT32 },
				[1] = { .name = "status", .type = BLOBMSG_TYPE_STRING }
			};

			blobmsg_parse(rattr, 2, tb, blob_data(bo.head), blob_len(bo.head));

			if (tb[0]) {
				uint16_t req_mid = blobmsg_get_u32(tb[0]);

				cntlr_dbg(LOG_STEER,
					  "%s: request Unassoc-STA metrics cmdu mid = %hu\n",
					  __func__, req_mid);
			}
		} else {
			cntlr_dbg(LOG_STEER,
				  "%s: failed to request Unassoc-STA metrics\n", __func__);
		}

		blob_buf_free(&bi);
		blob_buf_free(&bo);
	}

	cntlr_dbg(LOG_STEER, "%s: Exit\n", __func__);
	return ret;
}

int rcpi_query_beacon_metrics(struct rcpi_steer_control *sc, struct steer_sta *s)
{
	void *cntlr = ((struct steer_control *)(sc->self))->controller;
	struct steer_sta_target_bss *nbr = NULL;
	struct blob_buf bi = { 0 };
	struct blob_buf bo = { 0 };
	char stamac[18] = {0};
	char agent[18] = {0};
	int ret = 0;
	void *arr;

	cntlr_dbg(LOG_STEER, "%s: Enter\n", __func__);

	/* controller has not passed nbr fBSS list yet */
	if (!s->nbrlist)
		return -1;

	blob_buf_init(&bi, 0);
	blob_buf_init(&bo, 0);

	hwaddr_ntoa(s->bss.agent, agent);
	blobmsg_add_string(&bi, "agent", agent);

	hwaddr_ntoa(s->sta->macaddr, stamac);
	blobmsg_add_string(&bi, "sta", stamac);

	/* Request beacon reports from all neighbor fBSSs */
	arr = blobmsg_open_array(&bi, "channel_report");
	list_for_each_entry(nbr, s->nbrlist, list) {
		//char bssid[18] = {0};
		void *tt;

		tt = blobmsg_open_table(&bi, "");
		//hwaddr_ntoa(nbr->bssid, bssid);
		//blobmsg_add_string(&bi, "bssid", bssid);
		blobmsg_add_u32(&bi, "opclass", nbr->opclass);
		blobmsg_add_u32(&bi, "channel", nbr->channel);
		blobmsg_close_table(&bi, tt);
	}
	blobmsg_close_array(&bi, arr);

	ret = COMMAND(query_beacon_metrics)(cntlr, bi.head, &bo);
	if (!ret) {
		struct blob_attr *tb[2];
		const struct blobmsg_policy rattr[2] = {
			[0] = { .name = "mid", .type = BLOBMSG_TYPE_INT32 },
			[1] = { .name = "status", .type = BLOBMSG_TYPE_STRING }
		};

		blobmsg_parse(rattr, 2, tb, blob_data(bo.head), blob_len(bo.head));

		if (tb[0]) {
			uint16_t req_mid = blobmsg_get_u32(tb[0]);

			cntlr_dbg(LOG_STEER,
				  "%s: req-bcn-metrics cmdu mid = %hu\n",
				  __func__, req_mid);
		}
	} else {
		cntlr_dbg(LOG_STEER,
			  "%s: failed to send request-beacon-metrics\n", __func__);
	}

	blob_buf_free(&bi);
	blob_buf_free(&bo);

	cntlr_dbg(LOG_STEER, "%s: Exit\n", __func__);
	return ret;
}

int rcpi_steer(void *priv, struct steer_sta *s)
{
	struct rcpi_steer_control *sc = (struct rcpi_steer_control *)priv;
	struct rcpi_steer_sta_data *st = rcpi_lookup_sta(sc, s->sta->macaddr);
	struct wifi_sta_meas_report *b = NULL;
	uint8_t curr_rcpi = s->sta->rcpi;

	cntlr_trace(LOG_STEER, "%s: --------->\n", __func__);

	if (!st) {
		/* initialize steer state data for the STA */
		st = calloc(1, sizeof(*st));
		if (st) {
			memcpy(st->macaddr, s->sta->macaddr, 6);
			//st->rcpi[st->rcpi_idx++] = s->sta->rcpi;
			st->diffsnr = sc->diffsnr;
			st->rcpi_hysteresis = sc->rcpi_hysteresis;
			st->rcpi_low_trigger_cnt = DEFAULT_RCPI_LOW_CNT;
			st->rcpi_high_trigger_cnt = DEFAULT_RCPI_HIGH_CNT;

			list_add(&st->list, &sc->stalist);
			sc->sta_count++;
		}

		s->verdict = STEER_VERDICT_UNDECIDED;
		s->reason = STEER_REASON_UNDEFINED;
	}

	cntlr_dbg(LOG_STEER,
		  "%s: STA " MACFMT " has RCPI = %u\n",
		  __func__, MAC2STR(s->sta->macaddr),
		  curr_rcpi);

	cntlr_dbg(LOG_STEER,
		  "%s: Configured RCPI steering threshold = %u\n",
		  __func__, sc->rcpi_threshold);

	if (curr_rcpi < sc->report_rcpi_threshold) {
		int ret;

		/* CNTLR_CMD(send-beacon-metrics-request) */
		ret = rcpi_query_beacon_metrics(sc, s);
		if (!ret) {
			time(&st->bcn_query_time);
			timer_set(&st->bcn_query_timer, 10 * 1000); //FIXME: timeout
			//st->rcpi_low_trigger_cnt++;
		}

		return 0;
	}

	if (curr_rcpi >= sc->rcpi_threshold) {
		/* RCPI above threshold level */
		cntlr_dbg(LOG_STEER,
			  "%s: STA " MACFMT " has RCPI above steering threshold\n",
			  __func__, MAC2STR(s->sta->macaddr));

		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	if (sc->max_btm_attempt != DEFAULT_MAX_STEER_ATTEMPT &&
	    s->sta->mapsta.failed_steer_attempts > sc->max_btm_attempt) {
		/* skip further checks for sticky candidates */
		cntlr_dbg(LOG_STEER,
			  "%s: STA " MACFMT " has been steered %d times."
			  " Mark it sticky and skip\n",
			  __func__, MAC2STR(s->sta->macaddr),
			  s->sta->mapsta.failed_steer_attempts);

		s->verdict = STEER_VERDICT_EXCLUDE;
		return 0;
	}

	if (list_empty(s->meas_reportlist)) {
		cntlr_dbg(LOG_STEER,
			  "%s: No Beacon reports available yet from STA " MACFMT "\n",
			  __func__, MAC2STR(s->sta->macaddr));
		s->verdict = STEER_VERDICT_UNDECIDED;
		return 0;
	}

	/* Set temporary best - fresh for current BSS */
	s->best = NULL;
	list_for_each_entry(b, s->meas_reportlist, list) {
		if (!memcmp(b->bssid, s->bss.bssid, 6))
			cntlr_dbg(LOG_STEER,
				  "%s: local bssid ("MACFMT") measurement found rcpi:%u\n",
				  __func__, MAC2STR(s->bss.bssid), b->rcpi);
		if (!is_meas_old(b->rpt_time, 10) && !memcmp(b->bssid, s->bss.bssid, 6) && !s->best) {
			/* Current BSS's measurement is set as tmp best */
			curr_rcpi = b->rcpi;
			s->best = b;
			cntlr_dbg(LOG_STEER,
				  "%s: new best (local) rcpi:%u based on measurement report\n",
				  __func__, curr_rcpi);
			//break;
		}
	}

	if (s->best == NULL) {
		cntlr_dbg(LOG_STEER,
			  "%s: local bssid not found with active measurement in list, search for first recent measurement\n", __func__);
		list_for_each_entry(b, s->meas_reportlist, list) {
			if (is_meas_old(b->rpt_time, 10))
				continue;

			if (!is_bandsteer_allowed(priv)
			    /* Consider tBSS only from STA's current band */
			    && wifi_opclass_get_band(b->opclass) != s->bss.band)
				continue;
			s->best = b;
			break;
		}
	}

	if (s->best == NULL) {
		/* Only old measurements available; do not steer */
		cntlr_dbg(LOG_STEER, "%s: missing fresh reports\n", __func__);
		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	/* Find measurement with best RCPI on the list */
	list_for_each_entry(b, s->meas_reportlist, list) {
		if (b->rcpi > s->best->rcpi) {

			/* Use only recent measurements */
			if (is_meas_old(b->rpt_time, 10)) {
				cntlr_dbg(LOG_STEER, "%s: ignoring old bcn report\n", __func__);
				continue;
			}

			cntlr_err(LOG_STEER,
				  "%s: beacon-resp: {  bssid:"MACFMT", band:%d, opclass:%u, channel:%u }, station: { band: %d }\n",
				  __func__, MAC2STR(b->bssid),
				  wifi_opclass_get_band(b->opclass),
				  b->opclass, b->channel, s->bss.band);

			if (!is_bandsteer_allowed(priv)
			    /* Consider tBSS only from STA's current band */
			    && wifi_opclass_get_band(b->opclass) != s->bss.band)
				continue;

			cntlr_dbg(LOG_STEER, "%s: new best bcn from "MACFMT" with rcpi %d\n",
				  __func__, MAC2STR(b->bssid), b->rcpi);

			s->best = b;
		}
	}

	if (s->best->rcpi - curr_rcpi < sc->diffsnr) {
		/* New best rcpi is not good enough */
		cntlr_dbg(LOG_STEER, "%s: best_rcpi[%d] - rcpi[%d] < diff_rcpi[%d]\n",
			  __func__, s->best->rcpi, curr_rcpi, sc->diffsnr);
		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	/* Best bssid is a current one - no need to steer */
	if (!memcmp(s->best->bssid, s->bss.bssid, 6)) {
		cntlr_dbg(LOG_STEER, "%s: own BSS is best - no need to steer\n", __func__);
		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	s->reason = STEER_REASON_LOW_RCPI;
	s->verdict = STEER_VERDICT_OK;

	cntlr_dbg(LOG_STEER,
		  "%s: decision to steer STA " MACFMT " to new AP " MACFMT " with RCPI = %u\n",
		  __func__, MAC2STR(s->sta->macaddr), MAC2STR(s->best->bssid), s->best->rcpi);

	return 0;
}

void rcpi_timer_cb(atimer_t *t)
{
	UNUSED(t);
}

int rcpi_cmdu_notifier(void *priv, struct cmdu_buff *cmdu)
{
	cntlr_dbg(LOG_STEER, "%s: received CMDU 0x%02X\n", __func__, cmdu_get_type(cmdu));

	//TODO

	return 0;
}

uint16_t cmdu_notifylist[] = {
	CMDU_ASSOC_STA_LINK_METRICS_RESPONSE,
	CMDU_BEACON_METRICS_RESPONSE,
	CMDU_UNASSOC_STA_LINK_METRIC_RESPONSE,
	CMDU_TYPE_TOPOLOGY_NOTIFICATION,
	CMDU_ASSOCIATION_STATUS_NOTIFICATION,
	CMDU_CLIENT_STEERING_BTM_REPORT,
};

extern struct steer_control rcpi;
struct steer_control rcpi = {
	.name = RCPI_PLUGIN_NAME,
	.init = rcpi_steer_init,
	.config = rcpi_steer_configure,
	.exit = rcpi_steer_exit,
	.steer = rcpi_steer,
	.cmdu_notifier = rcpi_cmdu_notifier,
	.num_cmdu = ARRAY_SIZE(cmdu_notifylist),
	.cmdulist = cmdu_notifylist,
};

static int rcpi_steer_init(void **priv)
{
	struct rcpi_steer_control *p;

	p = calloc(1, sizeof(struct rcpi_steer_control));
	if (!p)
		return -1;

	*priv = p;
	p->self = &rcpi;
	p->rcpi_threshold = DEFAULT_RCPI_THRESHOLD;
	p->rcpi_hysteresis = DEFAULT_RCPI_HYSTERESIS;
	p->diffsnr = DEFAULT_RCPI_DIFFSNR;
	p->max_btm_attempt = DEFAULT_MAX_STEER_ATTEMPT;
	p->steer_int = DEFAULT_STEER_INT;
	p->steer_retry_int = DEFAULT_STEER_RETRY_INT;
	p->steer_disable_int = DEFAULT_STEER_DISABLE_INT;

	timer_init(&p->t, rcpi_timer_cb);

	cntlr_info(LOG_STEER, "%s", "RCPI based STA steering initalized");
	return 0;
}

static int rcpi_steer_configure(void *priv, void *config_section)
{
	enum {
		RCPI_ENABLED,
		RCPI_ALLOW_BANDSTEER,
		RCPI_DIFFSNR,
		RCPI_STEER_RETRY_INT,
		RCPI_STEER_INT,
		RCPI_STEER_DISABLE_INT,
		RCPI_USE_BCN_METRICS,
		RCPI_USE_USTA_METRICS,
		NUM_RCPI_ATTRS,
	};
	const struct uci_parse_option opts[] = {
		[RCPI_ENABLED] = { .name = "enabled", .type = UCI_TYPE_STRING },
		[RCPI_ALLOW_BANDSTEER] = { .name = "bandsteer", .type = UCI_TYPE_STRING },
		[RCPI_DIFFSNR] = { .name = "diffsnr", .type = UCI_TYPE_STRING },
		[RCPI_STEER_RETRY_INT] = { .name = "steer_retry_int", .type = UCI_TYPE_STRING },
		[RCPI_STEER_INT] = { .name = "steer_int", .type = UCI_TYPE_STRING },
		[RCPI_STEER_DISABLE_INT] = { .name = "steer_disable_int", .type = UCI_TYPE_STRING },
		[RCPI_USE_BCN_METRICS] = { .name = "use_bcn_metrics", .type = UCI_TYPE_STRING },
		[RCPI_USE_USTA_METRICS] = { .name = "use_usta_metrics", .type = UCI_TYPE_STRING },
	};
	struct rcpi_steer_control *p = (struct rcpi_steer_control *)priv;
	struct uci_section *s = (struct uci_section *)config_section;
	struct uci_option *tb[NUM_RCPI_ATTRS] = {0};


	cntlr_dbg(LOG_STEER, "%s: Enter\n", __func__);
	if (!p)
		return -1;

	uci_parse_section(s, opts, NUM_RCPI_ATTRS, tb);

	if (strncmp(s->e.name, RCPI_PLUGIN_NAME, strlen(s->e.name)))
		return 0;	/* not our config */

	if (tb[RCPI_ENABLED]) {
		const char *val = tb[RCPI_ENABLED]->v.string;

		p->enabled = atoi(val) == 1 ? true : false;
	}

	if (tb[RCPI_ALLOW_BANDSTEER]) {
		const char *val = tb[RCPI_ALLOW_BANDSTEER]->v.string;

		p->bandsteer = atoi(val) == 1 ? true : false;
	}

	if (tb[RCPI_DIFFSNR]) {
		const char *val = tb[RCPI_DIFFSNR]->v.string;
		int diffsnr = atoi(val);

		if (diffsnr > 0)
			p->diffsnr = diffsnr * 2;	/* store as SNI */
	}

	if (tb[RCPI_STEER_RETRY_INT]) {
		const char *val = tb[RCPI_STEER_RETRY_INT]->v.string;
		int ival = atoi(val);

		if (ival > 0)
			p->steer_retry_int = ival;
	}

	if (tb[RCPI_STEER_INT]) {
		const char *val = tb[RCPI_STEER_INT]->v.string;
		int ival = atoi(val);

		if (ival > 0)
			p->steer_int = ival;
	}

	if (tb[RCPI_STEER_DISABLE_INT]) {
		const char *val = tb[RCPI_STEER_DISABLE_INT]->v.string;
		int ival = atoi(val);

		if (ival > 0)
			p->steer_disable_int = ival;
	}

	if (tb[RCPI_USE_BCN_METRICS]) {
		const char *val = tb[RCPI_USE_BCN_METRICS]->v.string;

		p->use_bcn_metrics = atoi(val) == 1 ? true : false;
	}

	if (tb[RCPI_USE_USTA_METRICS]) {
		const char *val = tb[RCPI_USE_USTA_METRICS]->v.string;

		p->use_usta_metrics = atoi(val) == 1 ? true : false;
	}

	cntlr_dbg(LOG_STEER, "%s: Exit\n", __func__);
	return 0;
}

static int rcpi_steer_exit(void *priv)
{
	struct rcpi_steer_control *p = (struct rcpi_steer_control *)priv;

	if (p) {
		timer_del(&p->t);
		free(p);
	}

	cntlr_dbg(LOG_STEER, "%s: Exit\n", __func__);
	return 0;
}

