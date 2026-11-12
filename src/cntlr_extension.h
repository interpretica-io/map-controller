#ifndef CNTLR_EXTENSION_H
#define CNTLR_EXTENSION_H

#ifdef EASYMESH_VENDOR_EXT
#include <1905_tlvs.h>

#ifndef EASYMESH_VENDOR_EXT_OUI_DEFAULT
#define EASYMESH_VENDOR_EXT_OUI_DEFAULT		0xB456FA  /* IOPSYS OUI */
#endif

#define RESET_PREPARE_DEFAULT_DELAY	10

/* Subelements of the IOPSYS vendor extension in WSC M2 */
#define WSC_VENDOR_SUBELEM_ENABLED	0x4c
#define WSC_VENDOR_SUBELEM_BRIDGE	0x4d
#define WSC_VENDOR_SUBELEM_WPS		0x4e
#define WSC_VENDOR_SUBELEM_WPS_INDEPENDENT	0x4f

/* Vendor TLV types supported by our implementation */
enum tlv_vendor_type_impl {
	TLV_VENDOR_TYPE_IMPL_UNSPEC = 0,
	TLV_VENDOR_TYPE_IMPL_PROBE_REQ = 1, /* Probe Requests */
	TLV_VENDOR_TYPE_IMPL_DISASSOCIATE_STA = 2, /* Disassociate STA */
	TLV_VENDOR_TYPE_IMPL_RELOAD_WIFI = 3, /* Reload agent's Wi-Fi subsystem */
	TLV_VENDOR_TYPE_IMPL_RESET_PREPARE = 4, /* Announce a pending MultiAP reset */
	TLV_VENDOR_TYPE_IMPL_RESET_ABORT = 5, /* Cancel a pending MultiAP reset */
};

/* Vendor TLV structure for our implementation */
struct tlv_vendor_impl {
	struct tlv_vendor_specific vendor;
	uint8_t vendor_type; /* Belongs to tlv_vendor_type_impl enumeration */
} __attribute__((packed));

struct tlv_vendor_disassociate_sta {
	struct tlv_vendor_impl vendor_impl;
	uint8_t macaddr[6];
	uint16_t reason;
} __attribute__((packed));

struct tlv_vendor_probe_req {
	struct tlv_vendor_impl vendor_impl;
	uint8_t macaddr[6];
	uint8_t bssid[6];
	uint8_t rcpi;
} __attribute__((packed));

struct tlv_vendor_reset_prepare {
	struct tlv_vendor_impl vendor_impl;
	uint16_t max_time_before_reset;
	uint8_t num_agent;
	uint8_t agent_alid[][6];
} __attribute__((packed));

struct tlv_vendor_reset_abort {
	struct tlv_vendor_impl vendor_impl;
	uint8_t num_agent;
	uint8_t agent_alid[][6];
} __attribute__((packed));

struct tlv_vendor_reload_wifi {
	struct tlv_vendor_impl vendor_impl;
} __attribute__((packed));

#ifdef PROPAGATE_PROBE_REQ
int handle_vendor_specific_probe_req(void *cntlr, struct cmdu_buff *rx_cmdu,
		struct tlv_vendor_probe_req *tlv);
#endif

int handle_vendor_extension(void *cntlr, struct cmdu_buff *rx_cmdu, struct node *n);
struct cmdu_buff *cntlr_gen_vendor_specific_disassociate_sta(struct controller *c,
		uint8_t *sta, uint16_t reason);
struct cmdu_buff *cntlr_gen_vendor_specific_reset_prepare(struct controller *c,
		uint16_t max_time_before_reset, uint8_t num_agent,
		uint8_t (*agents)[6]);
struct cmdu_buff *cntlr_gen_vendor_specific_reset_abort(struct controller *c,
		uint8_t num_agent, uint8_t (*agents)[6]);
struct cmdu_buff *cntlr_gen_vendor_specific_reload_wifi(struct controller *c);
#endif

#endif /* CNTLR_EXTENSION_H */ 
