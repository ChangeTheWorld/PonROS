# G7715V5 uses ether1 for WAN and the three 1G ports for LAN management.

/ip settings set allow-fast-path=no

:local waited 0
:while (([:len [/interface ethernet find where default-name~"ether[1-4]"]] < 4) && ($waited < 15)) do={
    :delay 1s
    :set waited ($waited + 1)
}

/interface bridge add name=bridge protocol-mode=rstp comment="defconf"
/interface bridge port add bridge=bridge interface=ether2 comment="defconf"
/interface bridge port add bridge=bridge interface=ether3 comment="defconf"
/interface bridge port add bridge=bridge interface=ether4 comment="defconf"

/ip address add address=192.168.9.1/24 interface=bridge network=192.168.9.0 comment="defconf"
/ip pool add name=default-dhcp ranges=192.168.9.10-192.168.9.254
/ip dhcp-server add name=defconf interface=bridge address-pool=default-dhcp disabled=no
/ip dhcp-server network add address=192.168.9.0/24 gateway=192.168.9.1 dns-server=192.168.9.1 comment="defconf"
/ip dns set allow-remote-requests=yes

/ip firewall filter add chain=input in-interface=ether1 connection-state=established,related action=accept comment="defconf"
/ip firewall filter add chain=input in-interface=ether1 protocol=udp src-port=67 dst-port=68 action=accept comment="defconf"
/ip firewall filter add chain=input in-interface=ether1 action=drop comment="defconf"
/ip firewall filter add chain=forward in-interface=ether1 connection-state=new connection-nat-state=!dstnat action=drop comment="defconf"
/ip firewall nat add chain=srcnat out-interface=ether1 src-address=192.168.9.0/24 action=masquerade comment="defconf"
/ip dhcp-client add interface=ether1 disabled=no comment="defconf"

/system ntp client set enabled=yes servers=ntp.aliyun.com,time.cloudflare.com,pool.ntp.org

# QCN9224 exposes one wiphy with two RouterOS radios.
:local wifiWait 0
:while (([:len [/interface wifi radio find]] < 1) && ($wifiWait < 20)) do={ :delay 1s; :set wifiWait ($wifiWait + 1) }
:local hasBridge ([:len [/interface bridge find where name="bridge"]] > 0)
:foreach r in=[/interface wifi radio find] do={
    :local ifName [/interface wifi radio get $r interface]
    :local bands [:tostr [/interface wifi radio get $r bands]]
    :local targetName ""
    :local targetSsid ""
    :local targetBand ""
    :if ($bands ~ "5ghz-") do={ :set targetName "wifi2"; :set targetSsid "PonROS_5G"; :set targetBand "5ghz-ax" } else={ :if ($bands ~ "2ghz-") do={ :set targetName "wifi1"; :set targetSsid "PonROS"; :set targetBand "2ghz-ax" } }
    :if ([:len $targetName] > 0) do={ /interface wifi set [find where name=$ifName] name=$targetName configuration.mode=ap configuration.ssid=$targetSsid configuration.country=China security.authentication-types=wpa2-psk,wpa3-psk security.passphrase="12345678" channel.band=$targetBand disabled=no; :if ($hasBridge && ([:len [/interface bridge port find where interface=$targetName]] = 0)) do={ /interface bridge port add bridge=bridge interface=$targetName comment="defconf" } }
}
