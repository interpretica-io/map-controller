

#ifndef CMDU_VALIDATE
#define CMDU_VALIDATE

bool validate_1905_ack(struct cmdu_buff *cmdu, struct tlv *tv[][16]);
bool validate_ap_caps_report(struct cmdu_buff *cmdu, struct tlv *tv[][16]);
bool validate_ap_metrics_response(struct cmdu_buff *cmdu, struct tlv *tv[][16]);
bool validate_channel_scan_report(struct cmdu_buff *cmdu, struct tlv *tv_tsp[][16],
		struct tlv *tv_scan[], int *num);
bool validate_topology_response(struct cmdu_buff *cmdu, struct tlv *tv_tsp[][16]);
bool validate_ap_autoconfig_wsc(struct cmdu_buff *cmdu, struct tlv *tv[][16]);
bool validate_ap_autoconfig_search(struct cmdu_buff *cmdu, struct tlv *tv[][16]);
bool validate_ap_autoconfig_response(struct cmdu_buff *cmdu, struct tlv *tv[][16]);

#endif	// CMDU_VALIDATE
