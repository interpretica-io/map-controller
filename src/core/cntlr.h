/*
 * cntlr.h - MAP controller header file
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#ifndef CNTLR_H
#define CNTLR_H

#define cntlr_dbg(...)     dbg(green "CNTLR: " nocl __VA_ARGS__)
#define cntlr_warn(...)    warn(red "CNTLR: " __VA_ARGS__)
#define cntlr_info(...)    info(blue "CNTLR: " nocl __VA_ARGS__)

extern const char *ubus_socket;

typedef uint32_t object_t;
#define OBJECT_INVALID	((uint32_t)-1)

/* This struct maps to fronthaul AP-BSS interface
 * of neighboring nodes.
 */
struct netif_fhbss {
	char ifname[16];
	char ssid[33];
	uint32_t bssid_info;
	unsigned char bssid[6];
	uint8_t reg;
	uint8_t phy;
	int channel;
	int capacity;
	struct timespec tsp;
	struct list_head list;
};

/* cut-down version of what agents have */
/* TODO - refine this struct */
struct netif_link {
	char name[16];
	unsigned char hwaddr[6];
	int channel;
#define NETIF_LINK_ETH	1
#define NETIF_LINK_WIFI	2
	/* int type; */
	/* bool active; */
	int capacity;
	struct list_head list;
};

/* TODO - fill this structure */
struct netif_radio {
	char name[16];
	unsigned char hwaddr[6];
	bool isup;
	struct list_head list;
};

enum nodetype {
	NODE_WIFI_EXTENDER,
	NODE_WIFI_REPEATER,
	NODE_ETH_EXTENDER,
};


enum uplink_type {
	UL_UNSPEC,
	UL_ETH,
	UL_WIFI,
	UL_DSL,
};

struct uobj_struct {
	object_t id;
	int (*req)(int argc, char **argv);
	void (*resp)(struct ubus_request *r, int t, struct blob_attr *m);
};

struct watchnode {
	unsigned char hwaddr[6];
	struct in_addr ipaddr;
	/* char fh_ifname[16]; */
	unsigned char fh_bssid[6];
	char fh_ssid[33];
	struct timeval tv;
#define WATCHNODE_SCAN_RETRY_MAX   5
	unsigned int scan_retry;
	struct uloop_timeout scan_timer;
	struct uloop_timeout scanres_timer;
	struct controller *cntlr;
	struct list_head list;
};

/* struct node - maps to a 1905 device */
struct node {
	unsigned char hwaddr[6];
	struct in_addr ipaddr;
	enum nodetype type;
	int depth;                         /** >= 0 or -1 for unknown */
	int ul_type;                       /** uplink type */
	bool scan_supported;               /** whether scanning supported */
	struct controller *cntlr;
#define MAX_UOBJECTS	8
	object_t uobj[MAX_UOBJECTS];
	/* struct uobj_struct uobj[MAX_UOBJECTS]; */
	struct uloop_timeout refresh_timer;
	struct ubus_event_handler evh;
	struct list_head backhaul_iflist;  /** list of netif_links */
	struct list_head fronthaul_iflist; /** list of netif_fhbss */
	struct list_head stalist;
	struct list_head list;
	void *data;                        /** points to data */
	int datalen;                       /** length of data */
	unsigned char mobility_domain[2];
	unsigned char oui0[32];
	int ouis;
};

#define NODE_STATS_INTERVAL		30000       /** 30 secs */

enum cntlr_state {
	CNTLR_INIT, /* while initializing, only look for ACS answer */
	CNTLR_IDLE, /* TODO: while idle, do nothing in a loop till awakened */
	CNTLR_START /* normal */
};

struct controller {
	enum cntlr_state state;
	unsigned char almac[6];
	void *comm;
	struct ubus_object obj;
	struct ubus_context *ubus_ctx;
	/* struct ubus_event_handler ubus_ev; */  /** for local events */
	struct ubus_event_handler ubusx_ev; /** for events from remote objs */
	struct ubus_event_handler ieee1905_evh;
	struct uloop_timeout heartbeat;
	object_t topology;
	int num_nodes;
	struct list_head nodelist;
	struct list_head radiolist;  /** TODOTODO -- list of radios */
	struct list_head watchlist;
	struct uloop_timeout radar_timer;
	struct uloop_timeout discovery_timer;
	struct uloop_timeout start_timer;
	struct uloop_timeout signal_handler;
	struct hlist_head *as_table; /** active sta hash table */
	struct controller_config cfg;
	/* Autoconfig */
	uint16_t mid_5g;
	uint16_t mid_2g;

	/* i1905.map registration */
	uint32_t map_oid;
	struct ubus_subscriber sub;
	bool subscribed;
};

struct sta_channel_report {
	uint8_t opclass;
	uint8_t num_channel;
	uint8_t channel[128];
};

struct sta_error_response {
	uint8_t sta_mac[6];
	uint8_t response;
};

#define COMM_HANDLE(c)	(((struct controller *)(c))->ubus_ctx)

extern int start_controller(void);

#endif /* CNTLR_H */
