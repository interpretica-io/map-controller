/*
 * cntlr_ubus.h - cntlr's ubus object header
 *
 * Copyright (C) 2019 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 */

#ifndef CNTLR_UBUS_H
#define CNTLR_UBUS_H

void cntlr_publish_object(struct controller *c);
void cntlr_remove_object(struct controller *c);

#endif /* CNTLR_UBUS_H */
