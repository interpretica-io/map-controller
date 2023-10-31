/*
 * cntlr_qos.h - QoS-related controller function definitions
 *
 * Copyright (C) 2023 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: maxim.menshikov@iopsys.eu
 *
 */

#ifndef CNTLR_QOS_H
#define CNTLR_QOS_H

#include "cntlr.h"

/**
 * Synchronize QoS-related options to a node with given @p origin.
 *
 * @param      c       Controller data
 * @param      origin  The node hardware address
 */
void cntlr_qos_sync_node(struct controller *c,
                         uint8_t *origin);

#endif
