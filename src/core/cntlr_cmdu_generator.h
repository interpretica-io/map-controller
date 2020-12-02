/*
 * agent_tlv_generator.h - tlv building function declarations
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: jakob.olsson@iopsys.eu
 *
 */

#ifndef CNTLR_CMDU_GEN_H
#define CNTLR_CMDU_GEN_H

struct cmdu_cstruct *cntlr_gen_ap_autoconfig_renew(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *almac);
struct cmdu_cstruct *cntlr_gen_ap_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name);
struct cmdu_cstruct *cntlr_gen_client_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta, uint8_t *bssid);
struct cmdu_cstruct *cntlr_gen_backhaul_steer_request(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *bssid,
		uint8_t *bkhaul, uint8_t op_class, uint8_t channel);
#endif
