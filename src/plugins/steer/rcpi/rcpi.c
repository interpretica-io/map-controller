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

#include <easy/easy.h>

#include "utils.h"
#include "debug.h"
#include "steer.h"

struct rcpi_steer_control {
	uint8_t diffsnr;
	uint8_t low;
	uint8_t hysteresis;
	uint8_t rcpi_threshold;
	void *self;
};

static int rcpi_steer_init(void **priv);
static int rcpi_steer_config(void *priv, struct steer_config *cfg);
static int rcpi_steer_exit(void *priv);

int rcpi_steer(void *priv, struct steer_sta *s)
{
	struct rcpi_steer_control *p = (struct rcpi_steer_control *)priv;
	struct wifi_sta_meas_report *b;

	trace("%s: --------->\n", __func__);
	UNUSED(p);	//TODO

	s->verdict = STEER_VERDICT_UNDECIDED;
	s->reason = STEER_REASON_UNDEFINED;

	if (list_empty(s->meas_reportlist)) {
		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	s->best = list_first_entry(s->meas_reportlist, struct wifi_sta_meas_report, list);
	list_for_each_entry(b, s->meas_reportlist, list) {
		if ((b->rcpi - s->best->rcpi) > p->diffsnr) {
			dbg("%s: new best bcn from "MACFMT" with rcpi %d\n",
			    __func__, MAC2STR(b->bssid), b->rcpi);
			s->best = b;
		}
	}

	/* best bssid is a current one - no need to steer */
	if (!memcmp(s->best->bssid, s->s->bssid, 6)) {
		s->verdict = STEER_VERDICT_NOK;
		return 0;
	}

	s->reason = STEER_REASON_LOW_RCPI;
	s->verdict = STEER_VERDICT_OK;

	return 0;
}

extern struct steer_control rcpi;
struct steer_control rcpi = {
	.name = "rcpi",
	.init = rcpi_steer_init,
	.config = rcpi_steer_config,
	.exit = rcpi_steer_exit,
	.steer = rcpi_steer,
};


static int rcpi_steer_init(void **priv)
{
	struct rcpi_steer_control *p;

	p = calloc(1, sizeof(struct rcpi_steer_control));
	if (!p)
		return -1;

	*priv = p;
	p->self = &rcpi;
	p->low = 90;
	/* Initial values to be updated with steer_config */
	p->rcpi_threshold = 100;
	p->hysteresis = 5;
	p->diffsnr = 10;

	dbg("%s: ========================>\n", __func__);
	return 0;
}

static int rcpi_steer_config(void *priv, struct steer_config *cfg)
{
	struct rcpi_steer_control *p = (struct rcpi_steer_control *)priv;

	if (!p)
		return -1;

	p->rcpi_threshold = cfg->rcpi_threshold;
	p->hysteresis = cfg->rcpi_hysteresis;
	p->diffsnr = cfg->rcpi_diffsnr;

	//TODO

	dbg("%s: <========================\n", __func__);

	return 0;
}

static int rcpi_steer_exit(void *priv)
{
	struct rcpi_steer_control *p = (struct rcpi_steer_control *)priv;

	if (p)
		free(p);

	dbg("%s: <========================\n", __func__);
	return 0;
}

