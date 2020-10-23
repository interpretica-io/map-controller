/*
 * cntlr_tlv_generator.h - tlv building function declarations
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: jakob.olsson@iopsys.eu
 *
 */

#ifndef CNTLR_TLV_GEN_H
#define CNTLR_TLV_GEN_H

struct tlv_default_8021q_settings *cntlr_gen_8021q_settings(struct controller *c,
		struct cmdu_cstruct *cmdu, struct cmdu_cstruct *rec_cmdu);
struct tlv_traffic_sep_policy *cntlr_gen_traffic_sep_policy(struct controller *c,
		struct cmdu_cstruct *cmdu);
struct tlv_wsc *cntlr_gen_wsc(struct controller *c,
		struct cmdu_cstruct *cmdu, struct cmdu_cstruct *rec_cmdu,
		struct iface_credential *fh);
struct tlv_ap_radio_identifier *cntlr_gen_radio_identifier(struct controller *c,
		struct cmdu_cstruct *cmdu, struct cmdu_cstruct *rec_cmdu);
struct tlv_supp_service *cntlr_gen_supp_service(struct controller *c,
		struct cmdu_cstruct *cmdu);
struct tlv_map_profile *cntlr_gen_map_profile(struct controller *c,
		struct cmdu_cstruct *cmdu);
#endif
