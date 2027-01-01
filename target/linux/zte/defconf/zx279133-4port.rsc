# G7715V5: bridge the three 1G LAN ports. Reserve the 2.5G ether1 and pon1 for uplinks.

/ip settings set allow-fast-path=no

:local waited 0
:while (([:len [/interface ethernet find where default-name~"ether[2-4]"]] < 3) && ($waited < 15)) do={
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

/system ntp client set enabled=yes servers=ntp.aliyun.com,time.cloudflare.com,pool.ntp.org
