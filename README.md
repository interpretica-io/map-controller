# MAP Controller

Multi-AP Controller

## uBus

```
root@iopsys:~# ubus -v list map.controller
'map.controller' @5917ca35
        "status":{}
        "ap_caps":{"agent":"String"}
        "sta_caps":{"agent":"String","sta":"String","bssid":"String"}
        "channels":{"agent":"String"}
        "bk_steer":{"agent":"String","bssid":"String","channel":"Integer","op_class":"Integer","bksta":"String"}
        "agent_policy":{"agent":"String","radiolist":"Array","bsslist":"Array"}
        "channel":{"agent":"String","radio_id":"String","class_id":"Integer","channel":"Array","preference":"Integer","transmit_power":"Integer"}
        "reconfig_ap":{"agent":"String","almac":"String","egress":"String"}
        "client_steering":{"agent":"String","src_bssid":"String","sta":"Array","target_bssid":"Array","steer_timeout":"Integer","btm_timeout":"Integer","steer_req_mode":"Boolean"}
        "client_assoc_cntlr":{"agent":"String","bssid":"String","assoc_cntl_mode":"Integer","assoc_valid_timeout":"Integer","stalist":"Array"}
        "ap_metric_query":{"agent":"String","bsslist":"Array","radiolist":"Array"}
        "scan":{"agent":"String","radio":"Array","channel":"Array"}
        "sta_metric_query":{"agent":"String","sta":"String"}
        "bk_caps":{"agent":"String"}
```
