/*
 * agent_tlv_generator.c - tlv building function
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: jakob.olsson@iopsys.eu
 *
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <net/if_arp.h>
#include <pthread.h>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>

#include <map1905/map2.h>
#include <map1905/maputils.h>
#include <wsc.h>

#include <uci.h>

#include <easy/easy.h>
#include <wifi.h>

#include "map_module.h"
#include "utils.h"
#include "debug.h"
#include "liblist.h"
#include "config.h"
#include "comm.h"
#include "msgqueue.h"
#include "worker.h"
#include "cntlr.h"
#include "cntlr_tlv_generator.h"
#include "cntlr_cmdu_generator.h"

static void cmdu_defaults(struct cmdu_cstruct *cmdu, uint8_t *origin,
		char *intf_name, uint16_t type)
{
	memcpy(cmdu->origin, origin, 6);
	if (intf_name)
		strncpy(cmdu->intf_name, intf_name,
				sizeof(cmdu->intf_name) - 1);
	else
		strncpy(cmdu->intf_name, "br-lan", sizeof(cmdu->intf_name) - 1);

	cmdu->message_type = type;
}

struct cmdu_cstruct *cntlr_gen_ap_autoconfig_renew(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *almac)
{
	struct cmdu_cstruct *cmdu;
	struct tlv_al_mac *p;
	struct tlv_supported_freq_band *p1;
	struct tlv_supported_role *p2;
	int tlv_index = 0;

	cmdu = (struct cmdu_cstruct *)calloc(1,	sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name,
			CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW);

	p = cntlr_gen_al_mac(c, almac);
	if (!p)
		goto fail_cmdu;
	cmdu->num_tlvs++;

	/* Hard-code dummy 5GHz, ignored by agent according to spec */
	p1 = cntlr_gen_supported_freq_band(c, 0x01);
	if (!p1)
		goto fail_p;
	cmdu->num_tlvs++;

	/* Hard-code dummy registrar role, only valid value */
	p2 = cntlr_gen_supported_role(c, 0x00);
	if (!p2)
		goto fail_p1;
	cmdu->num_tlvs++;

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs, sizeof(uint8_t *));
	if (!cmdu->tlvs)
		goto fail_p2;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;
	cmdu->tlvs[tlv_index++] = (uint8_t *)p2;

	return cmdu;
fail_p2:
	map_free_tlv_cstruct((uint8_t *) p2);
fail_p1:
	map_free_tlv_cstruct((uint8_t *) p1);
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_ap_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name)
{
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,	sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_AP_CAPABILITY_QUERY);

	return cmdu;
}

struct cmdu_cstruct *cntlr_gen_client_capability_query(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *sta, uint8_t *bssid)
{
	struct tlv_client_info *p;
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,
			sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_CLIENT_CAPABILITY_QUERY);

	p = cntlr_gen_client_info(c, sta, bssid);
	if (!p)
		goto fail_cmdu;

	cmdu->num_tlvs = 1;
	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));

	if (!cmdu->tlvs)
		goto fail_p;

	cmdu->tlvs[0] = (uint8_t *)p;

	return cmdu;
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_backhaul_steer_request(struct controller *c,
		uint8_t *origin, char *intf_name, uint8_t *bssid,
		uint8_t *bkhaul, uint8_t op_class, uint8_t channel)
{
	struct tlv_backhaul_steer_req *p;
	struct cmdu_cstruct *cmdu;

	cmdu = (struct cmdu_cstruct *)calloc(1,
			sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_BACKHAUL_STEER_REQUEST);

	p = cntlr_gen_backhaul_steer_req(c, bkhaul, bssid, op_class, channel);
	if (!p)
		goto fail_cmdu;

	cmdu->num_tlvs = 1;
	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));

	if (!cmdu->tlvs)
		goto fail_p;

	cmdu->tlvs[0] = (uint8_t *)p;

	return cmdu;
fail_p:
	map_free_tlv_cstruct((uint8_t *) p);
fail_cmdu:
	map_free_cmdu(cmdu);
	return NULL;
}

struct cmdu_cstruct *cntlr_gen_ap_metrics_query(struct controller *c,
		uint8_t *origin, char *intf_name, int num_bss,
		uint8_t *bsslist, int num_radio, uint8_t *radiolist)
{
	int i, tlv_index = 0;
	struct cmdu_cstruct *cmdu;
	struct tlv_ap_metric_query *p1;
// #ifdef PROFILE2
	struct tlv_ap_radio_identifier *p2;
// #endif

	cmdu = (struct cmdu_cstruct *)calloc(1, sizeof(struct cmdu_cstruct));
	if (!cmdu) {
		fprintf(stderr, "failed to malloc cmdu\n");
		return NULL;
	}

	cmdu_defaults(cmdu, origin, intf_name, CMDU_AP_METRICS_QUERY);

	/* AP Metric Query TLV */
	cmdu->num_tlvs += 1;
// #ifdef PROFILE2
	/* AP Radio Identifier TLV */
	cmdu->num_tlvs += num_radio;
// #endif

	cmdu->tlvs = (uint8_t **)calloc(cmdu->num_tlvs,
			sizeof(uint8_t *));
	if (!cmdu->tlvs) {
		cmdu->num_tlvs = 0;
		goto fail_cmdu;
	}

	/* AP Metric Query TLV */
	p1 = cntlr_gen_ap_metric_query(c, num_bss, bsslist);
	if (!p1)
		goto fail_cmdu;

	cmdu->tlvs[tlv_index++] = (uint8_t *)p1;

// #ifdef PROFILE2
	/* AP Radio Identifier TLV */
	for (i = 0; i < num_radio; i++) {
		uint8_t radio_mac[6] = {0};

		memcpy(radio_mac, &radiolist[i * 6], 6);
		p2 = cntlr_gen_ap_radio_identifier(c, cmdu, radio_mac);
		if (!p2)
			goto fail_cmdu;

		cmdu->tlvs[tlv_index++] = (uint8_t *)p2;
	}
// #endif

	return cmdu;

fail_cmdu:
	map_free_cmdu(cmdu);

	return NULL;

}
