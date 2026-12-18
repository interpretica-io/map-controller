/*
 * assoc_ctrl.h - controller-side association control persistence
 *
 * Copyright (C) 2026 Genexis AB. All rights reserved.
 *
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <easy/easy.h>
#include <easy/timestamp.h>
#include <easymesh.h>
#include <json-c/json.h>
#include <libubox/list.h>

#include "assoc_ctrl.h"
#include "cntlr.h"
#include "config.h"
#include "utils/debug.h"
#include "utils/utils.h"

static void assoc_ctrl_remove_client(struct json_object *arr, const uint8_t *macaddr)
{
	int len = json_object_array_length(arr);
	int i;

	for (i = 0; i < len; i++) {
		struct json_object *t = json_object_array_get_idx(arr, i);
		const char *p;
		uint8_t mac[6];

		if (!t || !json_object_is_type(t, json_type_object))
			continue;

		p = json_get_string(t, "macaddr");
		if (!p || !hwaddr_aton(p, mac))
			continue;

		if (!memcmp(mac, macaddr, 6)) {
			json_object_array_del_idx(arr, i, 1);
			return;
		}
	}
}

static void assoc_ctrl_write_client(struct json_object *arr, const uint8_t *macaddr,
		uint16_t validity, uint8_t mode)
{
	struct json_object *new;
	char macstr[18] = {0};
	char time_str[8] = {0};
	time_t now = time(NULL);
	int64_t end_time = 0;
	struct tm res;

	if (!arr || !json_object_is_type(arr, json_type_array))
		return;

	assoc_ctrl_remove_client(arr, macaddr);

	if (mode == ASSOC_CTRL_UNBLOCK)
		return;

	new = json_object_new_object();
	if (!new)
		return;

	localtime_r(&now, &res);
	snprintf(time_str, sizeof(time_str), "%02d:%02d", res.tm_hour, res.tm_min);

	hwaddr_ntoa(macaddr, macstr);
	json_object_object_add(new, "macaddr", json_object_new_string(macstr));
	json_object_object_add(new, "start_time", json_object_new_string(time_str));
	json_object_object_add(new, "duration", json_object_new_int(validity));
	json_object_object_add(new, "mode", json_object_new_int(mode));
	if (mode != ASSOC_CTRL_INDEF_BLOCK)
		end_time = (int64_t)now + validity;
	json_object_object_add(new, "end_time",
			       json_object_new_int64(end_time));

	json_object_array_add(arr, new);
}

static struct json_object *assoc_ctrl_get_or_add_bssid(struct json_object *bssids,
		const uint8_t *bssid)
{
	int len = json_object_array_length(bssids);
	struct json_object *bssid_obj;
	char bssidstr[18] = {0};
	int i;

	for (i = 0; i < len; i++) {
		struct json_object *t = json_object_array_get_idx(bssids, i);
		uint8_t cur[6];
		const char *p;

		if (!t || !json_object_is_type(t, json_type_object))
			continue;

		p = json_get_string(t, "bssid");
		if (!p || !hwaddr_aton(p, cur))
			continue;

		if (!memcmp(cur, bssid, 6))
			return t;
	}

	bssid_obj = json_object_new_object();
	if (!bssid_obj)
		return NULL;

	hwaddr_ntoa(bssid, bssidstr);
	json_object_object_add(bssid_obj, "bssid", json_object_new_string(bssidstr));
	json_object_array_add(bssids, bssid_obj);

	return bssid_obj;
}

struct assoc_ctrl_entry {
	struct list_head list;
	uint8_t bssid[6];
	uint8_t sta[6];
	uint8_t mode;
	uint32_t validity;
	struct timespec start;
};

static bool assoc_ctrl_entry_ended(struct assoc_ctrl_entry *e)
{
	return e->mode != ASSOC_CTRL_INDEF_BLOCK &&
	       timestamp_elapsed_sec(&e->start) >= e->validity;
}

static struct assoc_ctrl_entry *assoc_ctrl_entry_find(struct controller *c,
		const uint8_t *bssid, const uint8_t *sta)
{
	struct assoc_ctrl_entry *e = NULL;

	list_for_each_entry(e, &c->assoc_ctrl_list, list) {
		if (!memcmp(e->bssid, bssid, 6) && !memcmp(e->sta, sta, 6))
			return e;
	}

	return NULL;
}

static void assoc_ctrl_entry_add(struct controller *c, const uint8_t *bssid,
		const uint8_t *sta, uint8_t mode, uint32_t validity)
{
	struct assoc_ctrl_entry *e = assoc_ctrl_entry_find(c, bssid, sta);

	if (!e) {
		e = calloc(1, sizeof(*e));
		if (!e) {
			cntlr_warn(LOG_STA, "%s: -ENOMEM\n", __func__);
			return;
		}

		memcpy(e->bssid, bssid, 6);
		memcpy(e->sta, sta, 6);
		list_add_tail(&e->list, &c->assoc_ctrl_list);
	}

	e->mode = mode;
	e->validity = validity;
	timestamp_update(&e->start);
}

static void assoc_ctrl_entry_set(struct controller *c, const uint8_t *bssid,
		const uint8_t *sta, uint8_t mode, uint16_t validity)
{
	struct assoc_ctrl_entry *e;

	if (mode == ASSOC_CTRL_UNBLOCK) {
		e = assoc_ctrl_entry_find(c, bssid, sta);
		if (e) {
			list_del(&e->list);
			free(e);
		}
	} else {
		assoc_ctrl_entry_add(c, bssid, sta, mode, validity);
	}
}

bool cntlr_sta_assoc_blocked(struct controller *c, const uint8_t *sta,
		const uint8_t *bssid)
{
	struct assoc_ctrl_entry *e = NULL;

	if (!c || !sta || !bssid)
		return false;

	list_for_each_entry(e, &c->assoc_ctrl_list, list) {
		if (memcmp(e->bssid, bssid, 6))
			continue;

		/* a broadcast entry covers every sta of the bssid */
		if (memcmp(e->sta, sta, 6) && !hwaddr_is_bcast(e->sta))
			continue;

		if (!assoc_ctrl_entry_ended(e))
			return true;
	}

	return false;
}

int cntlr_update_assoc_ctrl_file(struct controller *c, uint8_t *bssid,
		uint8_t mode, uint16_t validity_period,
		uint8_t sta_count, uint8_t *stalist)
{
	const char *file;
	struct json_object *root, *bssids, *bssid_obj, *clients;
	int i, rc = -1;

	if (!c || !bssid || (sta_count > 0 && !stalist))
		return -1;

	/* a timed block of zero seconds blocks nothing */
	if (mode != ASSOC_CTRL_UNBLOCK && mode != ASSOC_CTRL_INDEF_BLOCK &&
	    !validity_period)
		return -1;

	for (i = 0; i < sta_count; i++)
		assoc_ctrl_entry_set(c, bssid, &stalist[i * 6], mode,
				     validity_period);

	file = c->cfg.assoc_ctrl_file;
	if (!file[0])
		return -1;

	root = json_object_from_file(file);
	if (!root) {
		root = json_object_new_object();
		if (!root)
			return -1;
	}

	if (!json_object_object_get_ex(root, "bssids", &bssids) ||
			!bssids || !json_object_is_type(bssids, json_type_array)) {
		bssids = json_object_new_array();
		if (!bssids)
			goto out;
		json_object_object_add(root, "bssids", bssids);
	}

	bssid_obj = assoc_ctrl_get_or_add_bssid(bssids, bssid);
	if (!bssid_obj)
		goto out;

	if (!json_object_object_get_ex(bssid_obj, "clients", &clients) ||
			!clients || !json_object_is_type(clients, json_type_array)) {
		clients = json_object_new_array();
		if (!clients)
			goto out;
		json_object_object_add(bssid_obj, "clients", clients);
	}

	for (i = 0; i < sta_count; i++)
		assoc_ctrl_write_client(clients, &stalist[i * 6], validity_period, mode);

	if (json_object_to_file_ext(file, root, JSON_C_TO_STRING_PRETTY) != 0)
		cntlr_dbg(LOG_STA, "%s: failed to write %s\n", __func__, file);
	else
		rc = 0;

out:
	json_object_put(root);
	return rc;
}

/* A timed block keeps the time it had left when the file was written. The
 * clock may have been set since, so that is never more than its full period.
 */
static uint32_t assoc_ctrl_time_left(struct json_object *client, int mode,
				     int duration)
{
	struct json_object *val;
	int64_t left;

	if (mode == ASSOC_CTRL_INDEF_BLOCK ||
	    !json_object_object_get_ex(client, "end_time", &val))
		return duration;

	left = json_object_get_int64(val) - (int64_t)time(NULL);
	if (left < 0)
		return 0;

	return left < duration ? left : duration;
}

void cntlr_assoc_ctrl_load(struct controller *c)
{
	struct json_object *root, *bssids;
	int i, len;

	if (!c->cfg.assoc_ctrl_file[0])
		return;

	root = json_object_from_file(c->cfg.assoc_ctrl_file);
	if (!root)
		return;

	if (!json_object_object_get_ex(root, "bssids", &bssids) ||
	    !json_object_is_type(bssids, json_type_array))
		goto out;

	len = json_object_array_length(bssids);
	for (i = 0; i < len; i++) {
		struct json_object *b = json_object_array_get_idx(bssids, i);
		struct json_object *clients;
		uint8_t bssid[6];
		const char *p;
		int j, clen;

		if (!b || !json_object_is_type(b, json_type_object))
			continue;

		p = json_get_string(b, "bssid");
		if (!p || !hwaddr_aton(p, bssid))
			continue;

		if (!json_object_object_get_ex(b, "clients", &clients) ||
		    !json_object_is_type(clients, json_type_array))
			continue;

		clen = json_object_array_length(clients);
		for (j = 0; j < clen; j++) {
			struct json_object *t;
			int mode, duration;
			uint32_t left;
			uint8_t sta[6];

			t = json_object_array_get_idx(clients, j);
			if (!t || !json_object_is_type(t, json_type_object))
				continue;

			p = json_get_string(t, "macaddr");
			if (!p || !hwaddr_aton(p, sta))
				continue;

			mode = json_get_int(t, "mode");
			duration = json_get_int(t, "duration");
			if (mode < 0 || mode > ASSOC_CTRL_INDEF_BLOCK ||
			    mode == ASSOC_CTRL_UNBLOCK ||
			    duration < 0 || duration > UINT16_MAX)
				continue;

			left = assoc_ctrl_time_left(t, mode, duration);
			if (mode != ASSOC_CTRL_INDEF_BLOCK && !left)
				continue;

			assoc_ctrl_entry_add(c, bssid, sta, mode, left);
		}
	}

out:
	json_object_put(root);
}

void cntlr_assoc_ctrl_free(struct controller *c)
{
	struct assoc_ctrl_entry *e = NULL, *tmp;

	list_for_each_entry_safe(e, tmp, &c->assoc_ctrl_list, list) {
		list_del(&e->list);
		free(e);
	}
}
