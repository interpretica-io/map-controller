
#ifndef CNTLR_MAP_H
#define CNTLR_MAP_H


extern bool is_cmdu_for_us(void *module, uint16_t type);

extern int cntlr_handle_map_event(void *module, uint16_t cmdutype, uint16_t mid,
				  char *rxif, uint8_t *src, uint8_t *tlvs,
				  int len);

void send_cmdu_cb(struct ubus_request *req, int type, struct blob_attr *msg);
uint16_t send_cmdu(struct controller *a, struct cmdu_buff *cmdu);

int cntlr_handle_map_event(void *module, uint16_t cmdutype, uint16_t mid,
		char *rxif, uint8_t *src, uint8_t *tlvs, int len);
#endif /* CNTLR_MAP_H */
