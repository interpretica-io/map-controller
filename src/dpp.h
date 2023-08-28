#ifndef DPP_H
#define DPP_H

#include <dpputils.h>

#define FRAME_DST_ENROLLEE(type) \
		((type == DPP_PA_AUTHENTICATION_REQ) || \
		 (type == DPP_PA_AUTHENTICATION_CONF))

#define DPP_URI_FILE "/etc/multiap/dpp_uris.json"

enum dpp_responder_state {
	DPP_BOOSTRAPPING,
	DPP_AUTHENTICATING,
	DPP_AUTHENTICATED
};

/* taken from dpp.h */
enum dpp_bootstrap_type {
	DPP_BOOTSTRAP_QR_CODE_WIFI,
	DPP_BOOTSTRAP_PKEX,
	DPP_BOOTSTRAP_NFC_URI,
};

struct dpp_frame {
	uint8_t type;
	uint16_t len;
	uint8_t *data;

	uint8_t proxy_almac[6];

	struct list_head list;
};

struct dpp_chirp {
	struct controller *c; /* TODO: lazy, should all be part of some dpp_ctx which can be traced back to cntlr */

	//uint8_t hashlen;
	uint8_t hash[32]; /* derived from DPP frame(s) */

	struct uloop_fd chirp_fd;
	struct list_head list;
	struct atimer timeout;
};

struct dpp_chan {
	uint8_t channel;
	uint8_t opclass;
	uint32_t freq;
};

/* TODO: this struct should be linked against a node? */
#define DPP_MAX_CH_OPCLASS 16
struct dpp_enrollee {
	struct controller *c; /* TODO: lazy, should all be part of some dpp_ctx which can be traced back to cntlr */

	uint8_t almac[6];
	uint8_t mac[6];
	char uri[128];
	uint8_t hash[32];

	bool onboarded;
	uint8_t bootstrap_id;

	enum wifi_band band;
	int num_chan;
	struct dpp_chan chan[DPP_MAX_CH_OPCLASS];
	enum dpp_bootstrap_type type;

	struct dpp_chirp *chirp;

	struct list_head framelist;
	struct list_head list;
};

struct dpp_context_wifi {
	struct list_head enrolleelist;
	struct list_head chirplist;
};

struct controller;
enum dpp_event;

const char *dpp_type2str(enum dpp_bootstrap_type type);
const char *dpp_frame_type2str(uint8_t type);
const char *dpp_state2str(enum dpp_responder_state state);

struct dpp_chirp *dpp_chirp_get(struct controller *c, uint8_t *hash);
struct dpp_chirp *dpp_chirp_alloc(struct controller *c, uint8_t *hash);


struct dpp_enrollee *dpp_enrollee_get(struct controller *c, uint8_t *mac);
struct dpp_enrollee *dpp_enrollee_get_hash(struct controller *c, uint8_t *hash);
struct dpp_enrollee *dpp_enrollee_alloc(struct controller *c, uint8_t *mac);
void dpp_enrollee_free(struct dpp_enrollee *e);

int cntlr_dpp_gen_uri(struct controller *c);
int cntlr_dpp_del_uri(struct controller *c);
int cntlr_dpp_chirp(struct controller *c);
int cntlr_dpp_listen(struct controller *c);
void dpp_sta_event_handler(void *c, struct blob_attr *msg);

int dpp_enrollee_update_hash(struct controller *c,
			     struct dpp_enrollee *e,
			     uint8_t len, uint8_t *hash);
struct dpp_frame *dpp_enrollee_get_frame(struct controller *c,
					 struct dpp_enrollee *e, uint8_t type);
struct dpp_frame *dpp_enrollee_add_frame(struct controller *c, struct dpp_enrollee *e,
			   uint8_t type, uint16_t len, uint8_t *data, uint8_t *almac);

int dpp_parse_uri_chan_list(struct controller *c, struct dpp_enrollee *e,
			    char *uri);
enum wifi_band wifi_channel_to_band(uint8_t channel);

uint16_t dpp_get_controller_tcp_port(struct controller *c, enum wifi_band band);

int dpp_append_uri_file(struct controller *c, char *uri);
struct dpp_enrollee *dpp_process_new_uri(struct controller *c, char *uri);
int dpp_cntlr_read_uris(struct controller *c);

void dpp_event_uloop_cb(struct uloop_fd *fd, unsigned int events);

int dpp_frame_handler(void *dpp, uint8_t *smac, enum dpp_event ev,
		      uint8_t *frame, size_t framelen);
#endif
