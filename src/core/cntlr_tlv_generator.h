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

uint8_t *extract_tlv_by_type(struct cmdu_cstruct *cmdu, uint8_t tlv_type);
struct tlv_default_8021q_settings *cntlr_gen_8021q_settings(struct controller *c,
		struct agent_policy *a);
struct tlv_traffic_sep_policy *cntlr_gen_traffic_sep_policy(struct controller *c,
		struct cmdu_cstruct *cmdu);
struct tlv_wsc *cntlr_gen_wsc(struct controller *c,
		struct cmdu_cstruct *cmdu, struct cmdu_cstruct *rec_cmdu,
		struct iface_credential *fh);
struct tlv_ap_radio_identifier *cntlr_gen_ap_radio_identifier(struct controller *c,
		struct cmdu_cstruct *cmdu, uint8_t *hwaddr);
struct tlv_supp_service *cntlr_gen_supp_service(struct controller *c,
		struct cmdu_cstruct *cmdu);
struct tlv_map_profile *cntlr_gen_map_profile(struct controller *c,
		struct cmdu_cstruct *cmdu);
struct tlv_steering_policy *cntlr_gen_steering_policy(struct controller *c,
		struct agent_policy *a, struct cmdu_cstruct *cmdu,
		int num_radio, uint8_t *radiolist);
struct tlv_metric_report_policy *cntlr_gen_metric_report_policy(struct controller *c,
		struct agent_policy *a, struct cmdu_cstruct *cmdu,
		int num_radio, uint8_t *radiolist);
struct tlv_ch_scan_rep_policy *cntlr_gen_ch_scan_rep_policy(struct controller *c,
		struct agent_policy *a, struct cmdu_cstruct *cmdu);
struct tlv_unsuccess_assoc_policy *cntlr_gen_unsuccess_assoc_policy(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu);
struct tlv_backhaul_bss_config *cntlr_gen_backhaul_bss_config(
		struct controller *c, struct agent_policy *a,
		struct cmdu_cstruct *cmdu, const uint8_t *bssid);
struct tlv_al_mac *cntlr_gen_al_mac(struct controller *c, uint8_t *hwaddr);
struct tlv_supported_freq_band *cntlr_gen_supported_freq_band(struct controller *c,
		uint8_t freq_band);
struct tlv_supported_role *cntlr_gen_supported_role(struct controller *c,
		uint8_t role);
struct tlv_client_info *cntlr_gen_client_info(struct controller *c,
		uint8_t *sta, uint8_t *bssid);
struct tlv_backhaul_steer_req *cntlr_gen_backhaul_steer_req(struct controller *c,
		uint8_t *bssid, uint8_t *bkhaul, uint8_t op_class,
		uint8_t channel);
struct tlv_steer_Req *cntlr_gen_client_steering_req(
		char *bss_id, uint32_t steer_timeout,
		uint32_t sta_nr, char sta_id[][18], uint32_t bssid_nr,
		char target_bbsid[][18], uint32_t request_mode);
struct tlv_profile2_steer_req *cntlr_gen_client_steering_req_pr2(
		char *bss_id, uint32_t steer_timeout,
		uint32_t sta_multi_nr, char sta_multi_id[][18], uint32_t bssid_multi_nr,
		char target_bbsid_multi[][18], uint32_t request_mode);
struct tlv_client_assoc_control_req *cntlr_gen_assoc_control_req(
		uint8_t *bss_id, uint32_t assoc_cntl_mode, uint32_t assoc_timeout,
		uint32_t sta_nr, uint8_t sta_id[][18]);
struct tlv_ap_metric_query *cntlr_gen_ap_metric_query(struct controller *c,
		uint8_t num_bss, uint8_t *bsslist);
struct tlv_sta_mac *cntlr_gen_sta_mac(struct controller *c, uint8_t *sta);
struct tlv_searched_role *cntlr_gen_searched_role(struct controller *c,
		uint8_t role);
struct tlv_autoconf_freq_band *cntlr_gen_autoconf_freq_band(struct controller *c,
		uint8_t band);
#endif
