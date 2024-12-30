/*
 * sta.c - STA management
 *
 * Copyright (C) 2020-2024 IOPSYS Software Solutions AB.
 *
 * See LICENSE file for source code license information.
 *
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>


#include <libubox/uloop.h>

#include <easy/easy.h>
#include <wifidefs.h>

#include "wifi_dataelements.h"
#include "timer.h"
#include "sta.h"
#include "utils/debug.h"


extern void cntlr_bcn_metrics_timer_cb(atimer_t *t);
extern void cntlr_btm_req_timer_cb(atimer_t *t);

struct sta *cntlr_find_sta(struct hlist_head *table, uint8_t *macaddr)
{
	int idx = sta_hash(macaddr);
	struct sta *s = NULL;

	if (hlist_empty(&table[idx]))
		return NULL;

	hlist_for_each_entry(s, &table[idx], hlist) {
		if (!memcmp(s->macaddr, macaddr, 6))
			return s;
	}

	return NULL;
}

static struct sta *sta_alloc(uint8_t *macaddr)
{
	struct sta *s;
	struct wifi_sta_element *wse = NULL;

	s = calloc(1, sizeof(*s) + sizeof(*wse));
	if (!s)
		return NULL;

	memcpy(s->macaddr, macaddr, 6);
	INIT_LIST_HEAD(&s->umetriclist);
	timer_init(&s->bcn_metrics_timer, cntlr_bcn_metrics_timer_cb);
	timer_init(&s->btm_req_timer, cntlr_btm_req_timer_cb);
	time(&s->lookup_time);

	s->de_sta = (struct wifi_sta_element *)(s + 1);
	wse = s->de_sta;
	memcpy(wse->macaddr, macaddr, 6);
	INIT_LIST_HEAD(&wse->meas_reportlist);
	wse->num_meas_reports = 0;
	wse->mapsta.pending_btm_resp_num = 0;
	wse->mapsta.stats.blacklist_attempt_cnt = STEER_STATS_NO_DATA;
	wse->mapsta.stats.blacklist_success_cnt = STEER_STATS_NO_DATA;
	wse->mapsta.stats.blacklist_failure_cnt = STEER_STATS_NO_DATA;

	return s;
}

static void sta_free(struct sta *s)
{
	free(s);
}

struct sta *sta_add(struct hlist_head *table, uint8_t *macaddr)
{
	struct sta *s;
	int idx;

#if 0	//TODO
	if (n->sta_count >= LIMIT_STA_COUNT) {
		time_t least_used_sta_time = (time_t)(~(time_t)0);
		struct sta *least_used_sta = NULL;

		list_for_each_entry(s, &n->stalist, list) {
			if ((uint64_t)s->lookup_time < (uint64_t)least_used_sta_time) {
				least_used_sta = s;
				least_used_sta_time = s->lookup_time;
			}
		}

		if (least_used_sta) {
			cntlr_dbg(LOG_STA, "%s: remove least used STA " MACFMT
				  " to add new STA " MACFMT "\n", __func__,
				  MAC2STR(least_used_sta->de_sta->macaddr),
				  MAC2STR(macaddr));

			node_remove_sta(c, n, least_used_sta);
		} else {
			//Why ?
			dbg("%s: failed to find least used sta\n", __func__);
		}
	}
#endif

	s = sta_alloc(macaddr);
	if (!s)
		return NULL;

	idx = sta_hash(macaddr);
	hlist_add_head(&s->hlist, &table[idx]);
	return s;
}

void sta_del(struct hlist_head *table, uint8_t *macaddr)
{
	struct hlist_node *tmp;
	struct sta *s = NULL;
	int idx;

	idx = sta_hash(macaddr);
	if (hlist_empty(&table[idx]))
		return;

	hlist_for_each_entry_safe(s, tmp, &table[idx], hlist) {
		if (!memcmp(s->macaddr, macaddr, 6)) {
			hlist_del(&s->hlist, &table[idx]);
			sta_free(s);
			return;
		}
	}
}

int sta_link_metrics_process(struct sta *s)
{
	//TODO:

	return 0;
}

void free_bcn_metrics(struct sta *s)
{
	dbg("%s: --->\n", __func__);
	struct wifi_sta_meas_report *b = NULL, *tmp;

	if (!s || !s->de_sta) {
		cntlr_dbg(LOG_STA, "%s: Unexpected empty STA reference!\n", __func__);
		return;
	}

	list_for_each_entry_safe(b, tmp, &s->de_sta->meas_reportlist, list) {
		list_del(&b->list);
		free(b);
		s->de_sta->num_meas_reports--;
	}
}

void free_usta_metrics(struct sta *s)
{
#if 0	//TODO
	struct una_sta_metrics *u = NULL, *tmp;

	list_for_each_entry_safe(u, tmp, &s->umetriclist, list) {
		list_del(&u->list);
		free(u);
	}
#endif
}


#if 0
void sta_table_print(struct hlist_head *table)
{
	struct sta *s = NULL;
	int idx;

	for (idx = 0; idx < STA_HASHTABLE_SIZE; idx++) {
		if (hlist_empty(&table[idx]))
			continue;

		printf("[%3d]: ", idx);
		hlist_for_each_entry(s, &table[idx], hlist) {
			printf(MACFMT ", ", MAC2STR(s->macaddr));
		}
		printf("\n");
	}
}
#endif
