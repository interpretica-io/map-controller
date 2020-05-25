/*
 * config.h - MAP Controller configuration header file
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#ifndef CONFIG_H
#define CONFIG_H


enum wifi_band {
	WIFI_BAND_NONE,
	WIFI_BAND_2       = 1 << 0,        /**< 0x1 for 2.4Ghz band. */
	WIFI_BAND_5       = 1 << 1,        /**< 0x2 for 5Ghz band. */
	WIFI_BAND_60      = 1 << 2,        /**< 0x4 for 60Ghz band. */
	WIFI_BAND_6       = 1 << 3,        /**< 0x8 for 6Ghz */
};

struct iface_credential {
	uint8_t band;
	uint8_t bssid[6];
	uint8_t ssid[33];
	char encryption[64];
	uint8_t key[64];
	uint16_t vlan_id;
};

enum agent_steer_policy {
	AGENT_STEER_DISALLOW,            /* agent shall not steer based on rcpi */
	AGENT_STEER_RCPI_MANDATE,        /* agent shall steer based on rcpi */
	AGENT_STEER_RCPI_ALLOW,          /* agent may steer based on rcpi */
};

struct agent_policy {
	uint8_t alid[6];                  /* ieee1905 AL macaddress */
	enum agent_steer_policy policy;   /* 0, 1, 2 - see MultiAP specs */
	uint8_t util_threshold;           /* utilization as in BSS load IE */
	uint8_t rcpi_threshold;           /* 0 - 220 */
	bool report_scan;                 /* report independent scans */
	bool report_sta_assocfails;       /* report STA assoc fails */
	uint8_t report_metric_periodic;   /* 0 = disable, else 1 - 255 in secs */
	uint8_t report_rcpi_threshold;    /* 0, or 1 - 220 */
	uint8_t report_util_threshold;    /* 0, or channel utilization value */
	bool include_sta_stats;           /* sta stats in AP metric response */
	bool include_sta_metric;          /* sta metric in AP metric response */
	uint16_t pvid;                    /* primary vlan id */
	uint8_t pcp_default;              /* default vlan pcp */
	bool disallow_bsta_p1;            /* disallow profile1 bSTA link */
	bool disallow_bsta_p2;            /* disallow profile2 bSTA link */

	struct list_head list;            /* link to next policy */
};

struct controller_config {
	bool enabled;
	uint8_t wps_supp_bands;           /* WPS registrar supported bands */

	struct iface_credential fh5;
	struct iface_credential fh2;

	struct iface_credential bk5;
	struct iface_credential bk2;

	struct list_head policylist;      /* list of struct agent_policy */
};

struct controller;

int cntlr_config_reload(const char *confname, struct controller_config *cfg);
int cntlr_config_defaults(struct controller *c, struct controller_config *cfg);
void cntlr_config_dump(struct controller_config *cfg);

int config_update(const char *confname, struct controller_config *cfg,
			const char *section, const char *option, int add,
			void *value, int len);


int config_update2(const char *confname, struct controller_config *cfg,
			const char *section_type,
			const char *match_option, const char *match_option_value,
			const char *option, int add, void *value, int len);

#endif
