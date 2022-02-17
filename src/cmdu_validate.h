

#ifndef CMDU_VALIDATE
#define CMDU_VALIDATE

bool validate_channel_scan_report(struct cmdu_buff *cmdu, struct tlv *tv_tsp[][16],
		struct tlv *tv_scan[], int *num);


#endif	// CMDU_VALIDATE
