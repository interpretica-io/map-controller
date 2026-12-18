/*
 * assoc_ctrl.h - controller-side association control persistence
 *
 * Copyright (C) 2026 Genexis AB. All rights reserved.
 *
 */
#ifndef CNTLR_ASSOC_CTRL_H
#define CNTLR_ASSOC_CTRL_H

#include <stdint.h>
#include <stdbool.h>

struct controller;

#define CONFIG_DEFAULT_ASSOC_CTRL_FILE  "/etc/multiap/cntrl_assoc_ctrl.json"

int cntlr_update_assoc_ctrl_file(struct controller *c, uint8_t *bssid,
		uint8_t mode, uint16_t validity_period,
		uint8_t sta_count, uint8_t *stalist);

void cntlr_assoc_ctrl_load(struct controller *c);
void cntlr_assoc_ctrl_free(struct controller *c);
bool cntlr_sta_assoc_blocked(struct controller *c, const uint8_t *sta,
		const uint8_t *bssid);

#endif /* CNTLR_ASSOC_CTRL_H */
