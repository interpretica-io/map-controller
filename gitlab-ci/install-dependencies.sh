#!/bin/bash

echo "install dependencies"

home=$(pwd)

function exec_cmd()
{
	echo "executing $@"
	$@ >/dev/null 2>&1
	local ret=$?

	if [ "${ret}" -ne 0 ]; then
		echo "Failed to execute $@ ret (${ret})"
		exit 1
	fi
}

exec_cmd apt update
exec_cmd apt install -y iproute2
exec_cmd apt install -y libavahi-core-dev

# install easy-soc-libs (libwifi-6)
cd /opt/dev
rm -fr easy-soc-libs
mkdir -p /usr/include/easy
exec_cmd git clone -b devel https://dev.iopsys.eu/iopsys/easy-soc-libs.git
cd easy-soc-libs/libeasy
exec_cmd make CFLAGS+="-I/usr/include/libnl3"
cp libeasy*.so* /usr/lib
cp easy.h event.h utils.h debug.h /usr/include/easy/
cd ../libwifi
exec_cmd make PLATFORM="test"
cp wifi.h /usr/include/ &&
cp libwifi-6*.so* /usr/lib

# install wifimngr
cd /opt/dev
rm -fr wifimngr
exec_cmd git clone -b devel https://dev.iopsys.eu/iopsys/wifimngr.git
cd wifimngr
exec_cmd ./gitlab-ci/install-dependencies.sh
exec_cmd ./gitlab-ci/setup.sh
exec_cmd make
exec_cmd cp wifimngr /usr/sbin/

# install ieee1905
cd /opt/dev
export CFLAGS="${CFLAGS} -g -Wall -g -O0"
rm -fr ieee1905
exec_cmd git clone --depth 1 -b devel https://dev.iopsys.eu/iopsys/ieee1905.git
cd ieee1905
exec_cmd ./gitlab-ci/install-dependencies.sh
exec_cmd ./gitlab-ci/setup.sh
exec_cmd make "CONFIG_IEEE1905_ALME_OVER_UBUS=y"
exec_cmd make install
mkdir -p /usr/include/ieee1905
exec_cmd cp -a include/plugin.h /usr/include/ieee1905
exec_cmd cp -a libieee1905/include/1905_cmdus.h /usr/include/ieee1905
exec_cmd cp -a libieee1905/include/1905_tlvs.h /usr/include/ieee1905
exec_cmd cp -a ieee1905d /usr/sbin/

# install map-1905 (libmaputils)
cd /opt/dev
rm -fr map-1905
git clone -b devel https://dev.iopsys.eu/iopsys/map-1905.git
cd map-1905
exec_cmd make
mkdir -p /usr/lib/ieee1905
cp -r libmaputils.so /usr/lib/
mkdir -p /usr/include/map1905
cp include/*.h /usr/include/map1905/
cp -r libwifimap2.so /usr/lib/ieee1905
#cd ${home}
#mkdir -p /usr/lib/ieee1905
#mkdir -p /usr/include/map1905
#ls ./test/map/libs/
#cp ./test/map/libs/libmaputils.so /usr/lib/
#cp ./test/map/libs/libwifimap2.so /usr/lib/ieee1905/
#cp ./test/map/include/*.h /usr/include/map1905/

# install topology
cd /opt/dev
rm -fr map-topology
exec_cmd git clone -b devel https://dev.iopsys.eu/iopsys/map-topology.git
cd map-topology/src
exec_cmd make
exec_cmd cp -a topologyd /usr/sbin/

ldconfig

# install mapagent
cd /opt/dev
rm -fr map-agent
exec_cmd git clone -b devel https://dev.iopsys.eu/iopsys/map-agent.git
cd map-agent/src
exec_cmd make
exec_cmd cp mapagent /usr/sbin/

# install tap.sh library 
cd /opt/dev
rm -fr tap
exec_cmd git clone https://github.com/andrewgregory/tap.sh.git tap
cd tap
exec_cmd cp tap.sh /usr/bin/


echo "
config wifiagent
	option enabled '1'
	option debug '6'

config fh-iface
	option ifname 'test5'
	option steer 'rssi bssload'
	list exclude '00:11:22:33:44:55'
	list exclude_btm '00:aa:bb:cc:dd:ee'
	list assoc_ctrl '00:10:20:30:40:50'
	option btm_retry '3'
	option btm_retry_secs '180'
	option fallback_legacy '1'
	option steer_legacy_reassoc_secs '30'
	option steer_legacy_retry_secs '3600'
	option assoc_ctrl_secs '30'

config fh-iface
	option ifname 'test2'
	option steer 'rssi bssload'
	list exclude '00:11:22:33:44:55'
	list exclude_btm '00:aa:bb:cc:dd:ee'

#config bk-iface
#	option ifname 'apclii0'
#	option enabled '1'
#	option onboarded '0'

config steer-param 'rssi'
	option priority '0'
	option rssi_threshold '-68'
	option hysteresis '5'
	option margin '3'
	option diffsnr '8'

config steer-param 'bssload'
	option priority '0'
	option bssload_threshold '80'

### custom rules follows ###
config rule-custom
	option action steer
	option sta 'd8:32:e3:4d:35:d2'
	option bss '00:22:07:11:22:33'

config rule-custom
	option action restrict
	option sta 'd8:32:e3:4d:35:d2'
	option bss '00:22:07:11:22:33'
" > /etc/config/agent

echo "
config wificntlr
	option enabled '1'
	option registrar '5 2'	    #bands on which wps registrar supported
	option debug '6'

config fh-credentials 'map-net55'
	option band '5'
	option encryption 'psk2'
	option key '1234567890'
	option ssid 'map-net5'
	option vlan '101'
	option multi_ap '128'		# TODO: should mode 1/2/3 be added?

config fh-credentials 'map-net55'
	option band '5'
	option encryption 'psk2'
	option key '1234567890'
	option ssid 'map-net55'
	option vlan '0'               # 0 - 2 rsvd, 3 - 4094 => vlan id

config bk-credentials
	option band '5'
	option encryption 'psk2'
	option key '5555555555'
	option ssid 'map-bkhaul-5'

config bk-credentials
	option band '2'
	option encryption 'psk2'
	option key '2222222222'
	option ssid 'map-bkhaul-2'

config agent-policy
	option agent_id '00:22:07:7E:9C:D6'        # 1905al macaddress of agent
	list steer_exclude '00:11:22:33:44:55'
	list steer_exclude_btm '00:aa:bb:cc:dd:ee'
	option steer_policy '2'                    # 0, 1, 2 - see MultiAP spec
	option util_threshold '200'                # channel-util as in BSS load
	option rcpi_threshold '30'                 # 0 - 220 valid range
	option report_scan '0'                     # 0 or 1 for independent sc include_sta_metric '0'              # sta metric in AP metric resp
	option pvid '100'                          # primary vlan id
	option pcp_default '5'                     # default vlan pcp
	option disallow_bsta_p1 '0'                # 0 or 1 profile20 valid range
	option report_scan '0'                     # 0 or 1 for independent scans
	option report_sta_assocfails '1'           # 0 or 1 - stas assoc failure
	option report_metric_periodic '0'          # 0, or 1 - 255 in secs
	option report_rcpi_threshold '30'                 # 0 - 220 valid range
	option report_scan '0'                     # 0 or 1 for independent scans
	option report_sta_assocfails '1'           # 0 or 1 - stas assoc failure
	option report_metric_periodic '0'          # 0, or 1 - 255 in secs
	option report_rcpi_threshold '0'           # 0, or 1 - 220
	option report_util_threshold '0'           # 0, or  channel-util value
	option include_sta_stats '0'               # sta stats in AP metric resp
	option include_sta_metric '0'              # sta metric in AP metric resp
	option pvid '100'                          # primary vlan id
	option pcp_default '5'                     # default vlan pcp
	option disallow_bsta_p1 '0'                # 0 or 1 profile-1 bSTA
	option disallow_bsta_p2 '0'                # 0 or 1 profile-2 bSTA

config agent-policy
	option agent_id '00:00:00:00:00:00'
	list steer_exclude '00:11:22:33:44:55'
	list steer_exclude_btm '00:aa:bb:cc:dd:ee'
	option steer_policy '2'                    # 0, 1, 2 - see MultiAP spec
	option util_threshold '200'                # channel-util as in BSS load
	option rcpi_threshold '30'                 # 0 - 220 valid range
	option report_scan '0'                     # 0 or 1 for independent sc include_sta_metric '0'              # sta metric in AP metric resp
	option pvid '100'                          # primary vlan id
	option pcp_default '5'                     # default vlan pcp
	option disallow_bsta_p1 '0'                # 0 or 1 profile20 valid range
	option report_scan '0'                     # 0 or 1 for independent scans
	option report_sta_assocfails '1'           # 0 or 1 - stas assoc failure
	option report_metric_periodic '0'          # 0, or 1 - 255 in secs
	option report_rcpi_threshold '30'                 # 0 - 220 valid range
	option report_scan '0'                     # 0 or 1 for independent scans
	option report_sta_assocfails '1'           # 0 or 1 - stas assoc failure
	option report_metric_periodic '0'          # 0, or 1 - 255 in secs
	option report_rcpi_threshold '0'           # 0, or 1 - 220
	option report_util_threshold '0'           # 0, or  channel-util value
	option include_sta_stats '0'               # sta stats in AP metric resp
	option include_sta_metric '0'              # sta metric in AP metric resp
	option pvid '100'                          # primary vlan id
	option pcp_default '5'                     # default vlan pcp
	option disallow_bsta_p1 '0'                # 0 or 1 profile-1 bSTA
	option disallow_bsta_p2 '0'                # 0 or 1 profile-2 bSTA

config agent-policy
	option agent_id '00:22:07:6A:1C:3A'    # 1905al macaddress of agent
	list steer_exclude '00:11:22:33:44:55'
	list steer_exclude_btm '00:aa:bb:cc:dd:ee'
	option steer_policy '2'                    # 0, 1, 2 - see MultiAP spec
	option util_threshold '200'                # channel-util as in BSS load
	option report_metric_periodic '0'          # 0, or 1 - 255 in secs
	option report_rcpi_threshold '0'           # 0, or 1 - 220
	option report_util_threshold '0'           # 0, or  channel-util value
	option include_sta_stats '0'               # sta stats in 3:4d:35:d2'
	option bss '00:22:07:11:22:33'

config rule-custom
	option action restrict
	option sta 'd8:32:e3:4d:35:d2'
	option bss '00:22:07:11:22:33'
" > /etc/config/controller
