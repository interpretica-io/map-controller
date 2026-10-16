#ifdef EASYMESH_VENDOR_EXT

#include <stdio.h>
#include <string.h>
#include <cmdu.h>
#include "cntlr.h" 
#include "cntlr_tlv.h" 
#include "cntlr_ubus.h"
#include "cntlr_extension.h"
#include "utils/debug.h"


#ifdef PROPAGATE_PROBE_REQ
int handle_vendor_specific_probe_req(void *cntlr, struct cmdu_buff *rx_cmdu,
				     struct tlv_vendor_probe_req *tlv)
{
	struct controller *c = (struct controller *) cntlr;
	char evt_data[120];

	/* process probe request from agent */
	snprintf(evt_data, sizeof(evt_data),
	    "{\"macaddr\":\"" MACFMT "\", "
	    "\"almacaddr\":\"" MACFMT "\", "
	    "\"bssid\":\"" MACFMT "\", "
	    "\"rcpi\":%" PRIu8 "}",
	    MAC2STR(tlv->macaddr),
	    MAC2STR(rx_cmdu->origin),
	    MAC2STR(tlv->bssid),
	    tlv->rcpi);
	cntlr_notify_event(c, CNTLR_EVENT_PROBE_REQ, evt_data);

	return 0;
}
#endif

static uint32_t cntlr_vendor_oui(void)
{
	uint32_t oui = EASYMESH_VENDOR_EXT_OUI_DEFAULT;

#ifdef EASYMESH_VENDOR_EXT_OUI
	oui = EASYMESH_VENDOR_EXT_OUI;
#endif

	return oui;
}

int handle_vendor_extension(void *cntlr, struct cmdu_buff *rx_cmdu, struct node *n)
{
	struct tlv *tv[1][TLV_MAXNUM] = {0};
	struct tlv_vendor_specific *tlv;
	struct tlv_vendor_impl *tlv_impl;
	uint8_t vendor_oui[3] = {0};

	if (!map_cmdu_validate_parse(rx_cmdu, tv, ARRAY_SIZE(tv), n->map_profile)) {
		err("cmdu validation: [VENDOR_SPECIFIC] failed\n");
		return -1;
	}

	if (!tv[0][0])
		return -1;

	tlv = (struct tlv_vendor_specific *)tv[0][0]->data;

	BUF_PUT_BE24(vendor_oui, cntlr_vendor_oui());

	if (memcmp(vendor_oui, tlv->oui, 3)) {
		warn("%s: unknown vendor TLV\n", __func__);
		return -1;
	}

	if (tv[0][0]->len < sizeof(struct tlv_vendor_impl)) {
		warn("%s: invalid length of vendor TLV\n", __func__);
		return -1;
	}

	tlv_impl = (struct tlv_vendor_impl *)tv[0][0]->data;

	switch (tlv_impl->vendor_type) {
#ifdef PROPAGATE_PROBE_REQ
	case TLV_VENDOR_TYPE_IMPL_PROBE_REQ:
		if (tv[0][0]->len < sizeof(struct tlv_vendor_probe_req)) {
			warn("%s: invalid length of vendor Probe Request TLV\n",
					__func__);
			return -1;
		}
		return handle_vendor_specific_probe_req(cntlr, rx_cmdu,
				(struct tlv_vendor_probe_req *)tlv_impl);
#endif
	case TLV_VENDOR_TYPE_IMPL_RESET_PREPARE:
	case TLV_VENDOR_TYPE_IMPL_RESET_ABORT:
		/* our own relayed multicast, looped back for the local Agent */
		return 0;
	default:
		warn("%s: unknown type of vendor TLV\n", __func__);
		break;
	}

	return -1;
}

static int cntlr_gen_vendor_specific_disassociate_sta_tlv(struct controller *c,
		struct cmdu_buff *frm, uint8_t *sta, uint16_t reason)
{
	struct tlv_vendor_disassociate_sta *data;
	struct tlv *t;

	t = cmdu_reserve_tlv(frm, 32);
	if (!t) {
		err("%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_VENDOR_SPECIFIC;
	t->len = sizeof(struct tlv_vendor_disassociate_sta);
	data = (struct tlv_vendor_disassociate_sta *)t->data;

	BUF_PUT_BE24(data->vendor_impl.vendor.oui, cntlr_vendor_oui());
	data->vendor_impl.vendor_type = TLV_VENDOR_TYPE_IMPL_DISASSOCIATE_STA;

	memcpy(data->macaddr, sta, 6);
	BUF_PUT_BE16(data->reason, reason);

	if (cmdu_put_tlv(frm, t)) {
		err("%s: error: cmdu_put_tlv()\n", __func__);
		return -1;
	}

	return 0;
}

struct cmdu_buff *cntlr_gen_vendor_specific_disassociate_sta(struct controller *c,
		uint8_t *sta, uint16_t reason)
{
	struct cmdu_buff *frm;
	uint16_t mid = 0;

	frm = cmdu_alloc_simple(CMDU_TYPE_VENDOR_SPECIFIC, &mid);
	if (!frm) {
		err("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	if (cntlr_gen_vendor_specific_disassociate_sta_tlv(c, frm, sta, reason))
		goto out;

	cmdu_put_eom(frm);
	return frm;
out:
	cmdu_free(frm);
	return NULL;
}

static int cntlr_gen_vendor_specific_reset_prepare_tlv(struct controller *c,
		struct cmdu_buff *frm, uint16_t max_time_before_reset,
		uint8_t num_agent, uint8_t (*agents)[6])
{
	struct tlv_vendor_reset_prepare *data;
	struct tlv *t;
	uint16_t len;
	int i;

	len = sizeof(struct tlv_vendor_reset_prepare) + (num_agent * 6);

	t = cmdu_reserve_tlv(frm, len + 8);
	if (!t) {
		err("%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_VENDOR_SPECIFIC;
	t->len = len;
	data = (struct tlv_vendor_reset_prepare *)t->data;

	BUF_PUT_BE24(data->vendor_impl.vendor.oui, cntlr_vendor_oui());
	data->vendor_impl.vendor_type = TLV_VENDOR_TYPE_IMPL_RESET_PREPARE;

	BUF_PUT_BE16(data->max_time_before_reset, max_time_before_reset);
	data->num_agent = num_agent;

	for (i = 0; i < num_agent; i++)
		memcpy(data->agent_alid[i], agents[i], 6);

	if (cmdu_put_tlv(frm, t)) {
		err("%s: error: cmdu_put_tlv()\n", __func__);
		return -1;
	}

	return 0;
}

struct cmdu_buff *cntlr_gen_vendor_specific_reset_prepare(struct controller *c,
		uint16_t max_time_before_reset, uint8_t num_agent,
		uint8_t (*agents)[6])
{
	struct cmdu_buff *frm;
	uint16_t mid = 0;

	frm = cmdu_alloc_simple(CMDU_TYPE_VENDOR_SPECIFIC, &mid);
	if (!frm) {
		err("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	if (cntlr_gen_vendor_specific_reset_prepare_tlv(c, frm,
			max_time_before_reset, num_agent, agents))
		goto out;

	cmdu_put_eom(frm);
	return frm;
out:
	cmdu_free(frm);
	return NULL;
}

static int cntlr_gen_vendor_specific_reset_abort_tlv(struct controller *c,
		struct cmdu_buff *frm, uint8_t num_agent, uint8_t (*agents)[6])
{
	struct tlv_vendor_reset_abort *data;
	struct tlv *t;
	uint16_t len;
	int i;

	len = sizeof(struct tlv_vendor_reset_abort) + (num_agent * 6);

	t = cmdu_reserve_tlv(frm, len + 8);
	if (!t) {
		err("%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_VENDOR_SPECIFIC;
	t->len = len;
	data = (struct tlv_vendor_reset_abort *)t->data;

	BUF_PUT_BE24(data->vendor_impl.vendor.oui, cntlr_vendor_oui());
	data->vendor_impl.vendor_type = TLV_VENDOR_TYPE_IMPL_RESET_ABORT;
	data->num_agent = num_agent;

	for (i = 0; i < num_agent; i++)
		memcpy(data->agent_alid[i], agents[i], 6);

	if (cmdu_put_tlv(frm, t)) {
		err("%s: error: cmdu_put_tlv()\n", __func__);
		return -1;
	}

	return 0;
}

struct cmdu_buff *cntlr_gen_vendor_specific_reset_abort(struct controller *c,
		uint8_t num_agent, uint8_t (*agents)[6])
{
	struct cmdu_buff *frm;
	uint16_t mid = 0;

	frm = cmdu_alloc_simple(CMDU_TYPE_VENDOR_SPECIFIC, &mid);
	if (!frm) {
		err("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	if (cntlr_gen_vendor_specific_reset_abort_tlv(c, frm, num_agent, agents))
		goto out;

	cmdu_put_eom(frm);
	return frm;
out:
	cmdu_free(frm);
	return NULL;
}

static int cntlr_gen_vendor_specific_reload_wifi_tlv(struct controller *c, struct cmdu_buff *frm)
{
	struct tlv_vendor_reload_wifi *data;
	struct tlv *t;

	t = cmdu_reserve_tlv(frm, 32);
	if (!t) {
		err("%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_VENDOR_SPECIFIC;
	t->len = sizeof(struct tlv_vendor_reload_wifi);
	data = (struct tlv_vendor_reload_wifi *)t->data;

	BUF_PUT_BE24(data->vendor_impl.vendor.oui, cntlr_vendor_oui());
	data->vendor_impl.vendor_type = TLV_VENDOR_TYPE_IMPL_RELOAD_WIFI;

	if (cmdu_put_tlv(frm, t)) {
		err("%s: error: cmdu_put_tlv()\n", __func__);
		return -1;
	}

	return 0;
}

struct cmdu_buff *cntlr_gen_vendor_specific_reload_wifi(struct controller *c)
{
	struct cmdu_buff *frm;
	uint16_t mid = 0;

	frm = cmdu_alloc_simple(CMDU_TYPE_VENDOR_SPECIFIC, &mid);
	if (!frm) {
		err("%s: -ENOMEM\n", __func__);
		return NULL;
	}

	if (cntlr_gen_vendor_specific_reload_wifi_tlv(c, frm))
		goto out;

	cmdu_put_eom(frm);
	return frm;
out:
	cmdu_free(frm);
	return NULL;
}
#endif
