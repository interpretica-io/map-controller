/*
 * steer.h - header for defining a new steering module
 *
 * Copyright (C) 2022 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */

#ifndef STEER_H
#define STEER_H

#include <stdint.h>
#include <libubox/list.h>

#include <cmdu.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEFAULT_MAX_STEER_ATTEMPT	-1	// no limit to steer attempts

enum steer_verdict {
	STEER_VERDICT_UNDECIDED,
	STEER_VERDICT_OK,	/* steer STA */
	STEER_VERDICT_MAYBE,	/* Gray zone.. Use other methods to decide */
	STEER_VERDICT_NOK,	/* do not steer STA */
	STEER_VERDICT_EXCLUDE,	/* exclude the STA from subsequent steering */
};

enum steer_reason {
	STEER_REASON_UNDEFINED,
	STEER_REASON_LOW_RCPI,
	STEER_REASON_LOW_THPUT,
	STEER_REASON_HIGH_PER,
	STEER_REASON_OTHER,
};

enum steer_mode {
	STEER_MODE_UNDEFINED,
	STEER_MODE_BTM_REQ,
	STEER_MODE_ASSOC_CTL,
	STEER_MODE_OPPORTUNITY,
};

enum steer_result {
	STEER_RESULT_SUCCESS,
	STEER_RESULT_FAIL_RSP,       /* got BTM response frame with result != 0 */
	STEER_RESULT_FAIL_TIMEOUT,   /* no BTM response recvd within specified time */
	STEER_RESULT_FAIL_ASOC_CTRL, /* tried to assoc control an associated STA */
};

typedef enum steer_verdict steer_verdict_t;
typedef enum steer_reason steer_reason_t;
typedef enum steer_mode steer_mode_t;


/* Represent a fBSS neighbor in the network */
struct steer_sta_target_bss {
	uint8_t bssid[6];
	uint8_t opclass;	/* operating opclass */
	uint8_t channel;	/* beacon channel (20MHz) */
	uint8_t agent[6];	/* agent AL-macaddress this bss belongs to */
	struct list_head list;
};

/* Represents current BSS to which the STA is connected */
struct steer_sta_current_bss {
	uint8_t bssid[6];
	uint8_t opclass;	/* operating opclass */
	uint8_t channel;	/* beacon channel (20MHz) */
	uint8_t agent[6];	/* agent AL-macaddress this bss belongs to */

	/* following are filled-in from radio-policy of the agent node */
	uint8_t rcpi_threshold;
	uint8_t report_rcpi_threshold;
	uint8_t report_rcpi_hysteresis_margin;
	uint8_t util_threshold;
	uint8_t report_util_threshold;
};

/* Steering candiate */
struct steer_sta {
	struct wifi_sta_element *sta;
	struct steer_sta_current_bss bss;
	struct list_head *nbrlist;		/* list of struct steer_sta_target_bss */
	struct list_head *meas_reportlist;
	struct list_head *unassoc_metriclist;
	struct wifi_sta_meas_report *best;

	steer_verdict_t verdict;
	steer_reason_t reason;
};

/* STA steer plugin */
struct steer_control {
	char name[32];		/* name of the steer plugin */
	void *priv;		/* private context of the steer plugin */
	bool enabled;

	/* callbacks from controller */
	int (*init)(void **priv);
	int (*exit)(void *priv);
	int (*steer)(void *priv, struct steer_sta *candidate, uint16_t rxcmdu_type);
	int (*config)(void *priv, void *cfg);
	int (*cmdu_notifier)(void *priv, struct cmdu_buff *cmdu);

	void *handle;		/* points to dlopen()'d plugin object */
	void *controller;	/* controller context */

	/* received CMDUs that the plugin wants to be notified of */
	int num_cmdu;
	uint16_t *cmdulist;	/* array of cmdu types */

	struct list_head list;
};

#ifdef __cplusplus
}
#endif

void cntlr_check_usta_steer(struct controller *c, struct sta *s);

struct wifi_apsta_steer_history *sta_lookup_steer_attempt(
		struct sta *s, uint8_t *src, uint8_t *dst);
void cntlr_update_sta_steer_counters(struct controller *c,
				     uint8_t *sta_mac,
				     uint8_t *src_bssid,
				     uint8_t *dst_bssid,
				     uint32_t mode,
				     enum steer_trigger trigger,
				     uint8_t dst_rcpi);
void cntlr_notify_client_steer_req_evt(struct controller *c,
			uint8_t *bssid, uint32_t sta_nr, uint8_t stas[][6],
			uint32_t bssid_nr, uint8_t target_bssid[][6]);
void cntlr_notify_client_steer_result(struct controller *c,
		uint8_t *sta_mac, int result);
void cntlr_btm_req_timer_cb(atimer_t *t);

int cntlr_steer_sta(struct controller *c, struct sta *s,
			   struct wifi_sta_meas_report *to, uint32_t mode,
			   uint32_t reason);

void cntlr_inform_bsteer_modules(struct controller *c, struct sta *s, uint16_t rxcmdu_type);
void cntlr_inform_steer_modules(struct controller *c, struct sta *s, uint16_t rxcmdu_type);
int cntlr_notify_plugins(struct controller *c, struct cmdu_buff *cmdu);



void cntlr_load_steer_modules(struct controller *c);
void cntlr_unload_steer_modules(struct controller *c);
void cntlr_reorder_steer_modules(struct controller *c);

int cntlr_configure_steer_module(struct steer_control *sc, void *cfg);
int cntlr_maybe_steer_sta(struct steer_control *sc, struct steer_sta *s, uint16_t rxcmdu_type);
int cntlr_notify_steer_module(struct steer_control *sc, struct cmdu_buff *cmdu);
#endif /* STEER_H */
