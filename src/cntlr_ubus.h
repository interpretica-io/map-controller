/*
 * cntlr_ubus.h - cntlr's ubus object header
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#ifndef CNTLR_UBUS_H
#define CNTLR_UBUS_H

#include <stdint.h>

struct blob_attr;
struct blob_buf;
struct controller;
struct local_iface;
struct ubus_context;
struct ubus_request;
struct wifi_radio_opclass;


void cntlr_notify_event_raw(struct controller *c, void *ev_type,
		void *ev_data);
void cntlr_notify_event(struct controller *c, void *ev_type,
		void *ev_data);

extern int cntlr_publish_object(struct controller *c, const char *objname);
extern void cntlr_remove_object(struct controller *c);


int ubus_call_object(struct controller *c, uint32_t obj,
		     const char *method,
		     void (*response_cb)(struct ubus_request *, int, struct blob_attr *),
		     void *priv);


int cntlr_wait_for_object_timeout(struct controller *c, void *object,
				  uint32_t tmo_msecs, void *res);

struct cmdu_buff *ieee1905_ubus_buildcmdu(struct ubus_context *ubus_ctx,
					  uint16_t msg_type);

int cntlr_get_ieee1905_almac(struct controller *c, uint8_t *almacaddr);
int cntlr_get_local_ifaces(struct controller *c, struct local_iface *ifaces,
			   int max_ifaces);
void cntlr_status_add_opclass(struct blob_buf *bb, struct wifi_radio_opclass *opclass,
			      const char *name, int opclass_id);

#endif /* CNTLR_UBUS_H */
