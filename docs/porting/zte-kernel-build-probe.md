# ZTE 7.4 kernel build probe

- Base kernel: Enceka/kernel-onutik@6a8d1f0938d8a59763836833ca5e4c9eda288af7
- ZTE patch source: OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a
- Patching: total=89 applied=70 skipped=13 unexpected_failed=6
- Patches skipped (need manual resolution):
- 170-nvmem-sr1010-tags.patch
- 190-mtd-sr1010-spinand.patch
- 264-mtd-of-concat-driver.patch
- 265-mtd-ubi-auto-rootfs-ubiblock.patch
- 266-net-phy-skip-MMD30-for-RTL8221B-when-reading-C45-IDs.patch
- 300-netfilter-flowtable-lifecycle.patch
- 316-netfilter-client-conntrack-quota.patch
- 317-netfilter-flowtable-sqm-learn.patch
- 318-netfilter-l1-l2-funnel-tuning.patch
- 319-netfilter-flowtable-tunnel-offload.patch
- 369-net-bridge-export-fdb-replay-and-stp-rcu.patch
- 728-net-zx279133-rtl8221b-serdes-sopc-fix.patch
- 736-netfilter-flowtable-stacked-tunnel-gso-sqm.patch
- Unexpected failures among previously clean patches:
- 315-netfilter-skip-unused-upper-device-accounting.patch
- 321-net-wifi-npu-direct-fastpath.patch
- 724-net-zx279133-dsa-bridge-vlan-offload.patch
- 727-net-zx279133-sqm-queue-stats.patch
- 734-net-zx279133-rtl8221b-xmac0-link-fix.patch
- 737-net-zx279133-v3-zfp-debrand-phy-pon-tnl-mesh.patch
- Build exit code: 2
- Result: **build failed** (see footer)

## Config sanity check
CONFIG_ROUTEROS_COMPAT=y
CONFIG_SERIAL_EARLYCON=y
# CONFIG_SERIAL_8250 is not set
# CONFIG_SERIAL_AMBA_PL010 is not set
CONFIG_SERIAL_AMBA_PL011=y
CONFIG_SERIAL_AMBA_PL011_CONSOLE=y
# CONFIG_SERIAL_EARLYCON_SEMIHOST is not set
# CONFIG_SERIAL_MAX3100 is not set
# CONFIG_SERIAL_MAX310X is not set
# CONFIG_SERIAL_UARTLITE is not set
CONFIG_SERIAL_CORE=y
CONFIG_SERIAL_CORE_CONSOLE=y
# CONFIG_SERIAL_JSM is not set
# CONFIG_SERIAL_SIFIVE is not set
# CONFIG_SERIAL_SCCNXP is not set
# CONFIG_SERIAL_SC16IS7XX is not set
# CONFIG_SERIAL_ALTERA_JTAGUART is not set
# CONFIG_SERIAL_ALTERA_UART is not set
# CONFIG_SERIAL_XILINX_PS_UART is not set
# CONFIG_SERIAL_ARC is not set
# CONFIG_SERIAL_RP2 is not set
CONFIG_SERIAL_FSL_LPUART=y
CONFIG_SERIAL_FSL_LPUART_CONSOLE=y
CONFIG_SERIAL_FSL_LINFLEXUART=y
CONFIG_SERIAL_FSL_LINFLEXUART_CONSOLE=y
# CONFIG_SERIAL_CONEXANT_DIGICOLOR is not set
# CONFIG_SERIAL_SPRD is not set
# CONFIG_SERIAL_NONSTANDARD is not set
# CONFIG_SERIAL_DEV_BUS is not set
CONFIG_PINCTRL_ZX279133=y
CONFIG_COMMON_CLK_ZX279133=y

## Last 500 lines of build log
```text
  CC      drivers/base/transport_class.o
  CC      net/tls/tls_strp.o
  CC      drivers/base/topology.o
  CC      net/ipv4/tcp_timer.o
  CC      net/netfilter/xt_tcpudp.o
  CC      drivers/base/container.o
  CC      drivers/base/property.o
  CC      net/netfilter/xt_mark.o
  AR      net/tls/built-in.a
  CC      drivers/block/brd.o
  CC      net/ipv4/tcp_ipv4.o
  CC      net/netfilter/xt_PASSTHR.o
  CC      drivers/block/loop.o
  CC      drivers/base/cacheinfo.o
  CC      net/netfilter/xt_connmark.o
  CC      drivers/base/swnode.o
  AR      drivers/block/built-in.a
  CC      net/xfrm/xfrm_policy.o
  CC      net/ipv4/tcp_minisocks.o
  CC      net/netfilter/xt_nat.o
  CC      drivers/base/faux.o
  CC      drivers/base/devtmpfs.o
  CC      net/netfilter/xt_CT.o
  CC      net/ipv4/tcp_cong.o
  CC      drivers/base/node.o
  CC      net/netfilter/xt_DSCP.o
  CC      drivers/base/module.o
  CC      net/ipv4/tcp_metrics.o
  CC      net/xfrm/xfrm_state.o
  CC      drivers/base/soc.o
  CC      net/netfilter/xt_HL.o
  CC      drivers/base/pinctrl.o
  CC      drivers/base/platform-msi.o
  CC      net/netfilter/xt_REDIRECT.o
  CC      net/ipv4/tcp_fastopen.o
  CC      drivers/base/arch_topology.o
  CC      net/netfilter/xt_MASQUERADE.o
  CC      net/xfrm/xfrm_hash.o
  CC      net/ipv4/tcp_recovery.o
  CC      drivers/base/trace.o
  CC      net/xfrm/xfrm_input.o
  CC      net/netfilter/xt_ein.o
  AR      drivers/base/built-in.a
  AR      drivers/misc/eeprom/built-in.a
  AR      drivers/misc/cb710/built-in.a
  AR      drivers/misc/lis3lv02d/built-in.a
  AR      drivers/misc/cardreader/built-in.a
  AR      drivers/misc/keba/built-in.a
  AR      drivers/misc/amd-sbi/built-in.a
  CC      drivers/misc/ros/clock.o
  CC      net/ipv4/tcp_ulp.o
  CC      drivers/misc/ros/board.o
  CC      net/netfilter/xt_TCPMSS.o
  CC      net/xfrm/xfrm_output.o
  CC      drivers/misc/ros/logring.o
  CC      net/ipv4/tcp_offload.o
  CC      drivers/misc/ros/flash-uefi.o
  CC      net/netfilter/xt_addrtype.o
  AR      drivers/misc/ros/built-in.a
  AR      drivers/misc/built-in.a
  CC      drivers/mfd/syscon.o
  CC      net/xfrm/xfrm_sysctl.o
  AR      drivers/mfd/built-in.a
  AR      drivers/nfc/built-in.a
  AR      drivers/dax/hmem/built-in.a
  AR      drivers/dax/built-in.a
  CC      drivers/dma-buf/dma-buf.o
  CC      net/ipv4/tcp_plb.o
  CC      net/netfilter/xt_comment.o
  CC      net/xfrm/xfrm_replay.o
  CC      net/ipv4/datagram.o
  CC      net/netfilter/xt_conntrack.o
  CC      drivers/dma-buf/dma-fence.o
  CC      net/xfrm/xfrm_device.o
  CC      net/ipv4/raw.o
  CC      net/netfilter/xt_iprange.o
  CC      drivers/dma-buf/dma-fence-array.o
  CC      net/xfrm/xfrm_nat_keepalive.o
  CC      drivers/dma-buf/dma-fence-chain.o
  CC      net/netfilter/xt_l2tp.o
  CC      drivers/dma-buf/dma-fence-unwrap.o
  CC      net/ipv4/udp.o
  CC      net/xfrm/xfrm_algo.o
  CC      drivers/dma-buf/dma-resv.o
  CC      net/netfilter/xt_limit.o
  CC      net/xfrm/xfrm_user.o
  CC      drivers/dma-buf/dma-buf-mapping.o
  CC      net/netfilter/xt_mac.o
  CC      drivers/dma-buf/dma-buf-io.o
  CC      drivers/dma-buf/sync_file.o
  CC      net/netfilter/xt_multiport.o
  CC      net/ipv4/udp_offload.o
  AR      drivers/dma-buf/built-in.a
  AR      drivers/cxl/core/built-in.a
  AR      drivers/cxl/built-in.a
  AR      drivers/macintosh/built-in.a
  CC      drivers/scsi/scsi.o
  AR      net/xfrm/built-in.a
  AR      drivers/nvme/common/built-in.a
  CC      drivers/nvme/host/core.o
  CC      net/netfilter/xt_physdev.o
  CC      net/ipv4/arp.o
  CC      drivers/scsi/hosts.o
  CC      net/netfilter/xt_state.o
  CC      drivers/scsi/scsi_ioctl.o
  CC      net/netfilter/xt_tls.o
  CC      net/ipv4/icmp.o
  CC      drivers/nvme/host/ioctl.o
  CC      drivers/scsi/scsicam.o
  CC      net/netfilter/nf_hooks_lwtunnel.o
  CC      drivers/scsi/scsi_error.o
  CC      drivers/nvme/host/sysfs.o
  CC      net/ipv4/devinet.o
  AR      net/netfilter/built-in.a
  AR      drivers/nvme/target/built-in.a
  CC      drivers/spi/spi.o
  CC      drivers/nvme/host/pr.o
  CC      drivers/scsi/scsi_lib.o
  CC      drivers/nvme/host/trace.o
  CC      net/ipv4/af_inet.o
  CC      drivers/nvme/host/pci.o
  CC      drivers/spi/spi-mem.o
  CC      drivers/scsi/scsi_lib_dma.o
  CC      drivers/scsi/scsi_scan.o
  CC      net/ipv4/igmp.o
  CC      drivers/spi/spi-zx279133-sfc.o
  GEN     drivers/scsi/scsi_devinfo_tbl.c
  CC      drivers/scsi/scsi_devinfo.o
  CC      drivers/nvme/host/pci-dmabuf.o
  AR      drivers/spi/built-in.a
  CC      net/unix/af_unix.o
  CC      drivers/scsi/scsi_sysctl.o
  AR      drivers/nvme/host/built-in.a
  AR      drivers/nvme/built-in.a
  CC      net/ipv4/fib_frontend.o
  CC      net/unix/garbage.o
  CC      drivers/scsi/scsi_proc.o
  CC      drivers/scsi/scsi_trace.o
  CC      drivers/net/bonding/bond_main.o
  CC      net/unix/sysctl_net_unix.o
  CC      net/ipv4/fib_semantics.o
  CC      drivers/scsi/scsi_logging.o
  AR      net/unix/built-in.a
  CC      drivers/net/bonding/bond_3ad.o
  CC      drivers/scsi/scsi_pm.o
  CC      net/ipv4/fib_trie.o
  CC      drivers/scsi/scsi_bsg.o
  AR      drivers/firewire/built-in.a
  CC      drivers/net/wireguard/main.o
  CC      drivers/scsi/scsi_common.o
  CC      drivers/net/bonding/bond_alb.o
  CC      drivers/scsi/sd.o
  CC      drivers/net/wireguard/noise.o
  CC      net/ipv4/fib_notifier.o
  CC      drivers/net/bonding/bond_sysfs.o
  CC      drivers/net/wireguard/device.o
  CC      net/ipv4/inet_fragment.o
  CC      drivers/scsi/scsi_sysfs.o
  CC      drivers/net/bonding/bond_sysfs_slave.o
  CC      drivers/net/wireguard/peer.o
  CC      net/ipv4/ping.o
  CC      drivers/net/bonding/bond_debugfs.o
  AR      drivers/scsi/built-in.a
  CC      net/ipv6/netfilter/ip6_tables.o
  CC      drivers/net/wireguard/timers.o
  CC      drivers/net/bonding/bond_netlink.o
  CC      net/ipv4/ip_tunnel_core.o
  CC      drivers/net/wireguard/queueing.o
  CC      net/ipv6/netfilter/ip6table_filter.o
  CC      drivers/net/bonding/bond_options.o
  CC      drivers/net/wireguard/send.o
  CC      net/ipv4/gre_offload.o
  CC      net/ipv6/netfilter/ip6table_mangle.o
  CC      drivers/net/bonding/bond_procfs.o
  CC      net/ipv4/metrics.o
  CC      drivers/net/wireguard/receive.o
  CC      net/ipv6/netfilter/ip6table_raw.o
  AR      drivers/net/bonding/built-in.a
  CC      net/packet/af_packet.o
  CC      net/ipv4/netlink.o
  CC      drivers/net/wireguard/socket.o
  CC      net/ipv6/netfilter/ip6table_nat.o
  CC      net/ipv4/nexthop.o
  CC      drivers/net/wireguard/peerlookup.o
  CC      net/ipv6/netfilter/nf_defrag_ipv6_hooks.o
  CC      drivers/net/wireguard/allowedips.o
  CC      net/ipv6/netfilter/nf_conntrack_reasm.o
  AR      net/packet/built-in.a
  AR      drivers/cdrom/built-in.a
  CC      net/ipv6/af_inet6.o
  CC      net/ipv4/udp_tunnel_stub.o
  CC      drivers/net/wireguard/ratelimiter.o
  CC      net/ipv6/netfilter/nf_reject_ipv6.o
  CC      net/key/af_key.o
  CC      net/ipv4/ip_tunnel.o
  CC      drivers/net/wireguard/cookie.o
  CC      net/ipv6/netfilter/ip6t_REJECT.o
  CC      drivers/net/wireguard/netlink.o
  CC      net/ipv4/sysctl_net_ipv4.o
  AR      net/key/built-in.a
  CC      drivers/net/ovpn/bind.o
  AR      net/ipv6/netfilter/built-in.a
  CC      net/ipv6/anycast.o
  CC      drivers/net/wireguard/generated/netlink.o
  CC      drivers/net/ovpn/crypto.o
  CC      net/ipv4/proc.o
  CC      net/ipv6/ip6_output.o
  AR      drivers/net/wireguard/built-in.a
  AR      drivers/auxdisplay/built-in.a
  CC      net/bridge/netfilter/ebtables.o
  CC      drivers/net/ovpn/crypto_aead.o
  CC      net/ipv4/fib_rules.o
  CC      drivers/net/ovpn/main.o
  CC      net/ipv4/ipmr.o
  CC      net/ipv6/ip6_input.o
  CC      net/bridge/netfilter/ebtable_filter.o
  CC      drivers/net/ovpn/io.o
  CC      net/bridge/netfilter/ebt_arp.o
  CC      net/ipv6/addrconf.o
  CC      drivers/net/ovpn/netlink.o
  CC      net/bridge/netfilter/ebt_ip.o
  CC      net/ipv4/ipmr_base.o
  CC      drivers/net/ovpn/netlink-gen.o
  CC      net/bridge/netfilter/ebt_ip6.o
  CC      net/ipv4/ipip.o
  CC      drivers/net/ovpn/peer.o
  CC      net/bridge/netfilter/ebt_vlan.o
  CC      net/ipv4/gre_demux.o
  CC      net/bridge/netfilter/ebt_arpreply.o
  CC      net/ipv6/addrlabel.o
  CC      drivers/net/ovpn/pktid.o
  AR      net/bridge/netfilter/built-in.a
  CC      net/bridge/br.o
  CC      net/ipv4/ip_gre.o
  CC      drivers/net/ovpn/socket.o
  CC      net/ipv6/route.o
  CC      drivers/net/ovpn/stats.o
  CC      net/bridge/br_device.o
  CC      drivers/net/ovpn/tcp.o
  CC      net/ipv4/udp_tunnel_core.o
  CC      net/bridge/br_fdb.o
  CC      net/ipv4/udp_tunnel_nic.o
  CC      drivers/net/ovpn/udp.o
  CC      net/ipv6/ip6_fib.o
  CC      net/bridge/br_forward.o
  AR      drivers/net/ovpn/built-in.a
  CC      net/ipv4/syncookies.o
  AR      drivers/net/phy/mediatek/built-in.a
  AR      drivers/net/phy/qcom/built-in.a
  CC      drivers/net/phy/realtek/realtek_main.o
  CC      net/bridge/br_if.o
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c: In function ‘rtl822x_config_init’:
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c:2213:16: error: implicit declaration of function ‘rtl822x_zte_config_init’; did you mean ‘rtl822x_config_init’? [-Werror=implicit-function-declaration]
 2213 |         return rtl822x_zte_config_init(phydev, true);
      |                ^~~~~~~~~~~~~~~~~~~~~~~
      |                rtl822x_config_init
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c: At top level:
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c:2216:12: error: redefinition of ‘rtl822xb_config_init’
 2216 | static int rtl822xb_config_init(struct phy_device *phydev)
      |            ^~~~~~~~~~~~~~~~~~~~
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c:2175:12: note: previous definition of ‘rtl822xb_config_init’ with type ‘int(struct phy_device *)’
 2175 | static int rtl822xb_config_init(struct phy_device *phydev)
      |            ^~~~~~~~~~~~~~~~~~~~
/tmp/probe/kernel/drivers/net/phy/realtek/realtek_main.c:2175:12: warning: ‘rtl822xb_config_init’ defined but not used [-Wunused-function]
cc1: some warnings being treated as errors
make[7]: *** [/tmp/probe/kernel/scripts/Makefile.build:290: drivers/net/phy/realtek/realtek_main.o] Error 1
make[6]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/net/phy/realtek] Error 2
make[5]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/net/phy] Error 2
make[4]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/net] Error 2
make[3]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers] Error 2
make[3]: *** Waiting for unfinished jobs....
  CC      net/devlink/core.o
  CC      net/ipv4/ah4.o
  CC      net/ipv6/ipv6_sockglue.o
  CC      net/bridge/br_input.o
  CC      net/ipv4/esp4.o
  CC      net/devlink/netlink.o
  CC      net/ipv6/ndisc.o
  CC      net/bridge/br_ioctl.o
  CC      net/ipv4/tunnel4.o
  CC      net/devlink/netlink_gen.o
  CC      net/bridge/br_stp.o
  CC      net/devlink/dev.o
  CC      net/ipv4/netfilter.o
  CC      net/ipv6/udp.o
  CC      net/bridge/br_stp_bpdu.o
  CC      net/ipv4/inet_diag.o
  CC      net/devlink/port.o
  CC      net/bridge/br_stp_if.o
  CC      net/ipv6/raw.o
  CC      net/ipv4/tcp_diag.o
  CC      net/devlink/sb.o
  CC      net/bridge/br_stp_timer.o
  CC      net/ipv4/tcp_cubic.o
  CC      net/ipv6/icmp.o
  CC      net/bridge/br_netlink.o
  CC      net/devlink/dpipe.o
  CC      net/ipv4/tcp_bpf.o
  CC      net/ipv6/mcast.o
  CC      net/devlink/resource.o
  CC      net/bridge/br_netlink_tunnel.o
  CC      net/ipv4/xfrm4_policy.o
  CC      net/devlink/param.o
  CC      net/bridge/br_arp_nd_proxy.o
  CC      net/ipv4/xfrm4_state.o
  CC      net/ipv6/reassembly.o
  CC      net/ipv4/xfrm4_input.o
  CC      net/devlink/region.o
  CC      net/bridge/br_sysfs_if.o
  CC      net/ipv6/tcp_ipv6.o
  CC      net/ipv4/xfrm4_output.o
  CC      net/bridge/br_sysfs_br.o
  CC      net/devlink/health.o
  CC      net/ipv4/xfrm4_protocol.o
  CC      net/bridge/br_nf_core.o
  CC      net/ipv6/ping.o
  AR      net/ipv4/built-in.a
  CC      net/devlink/trap.o
  CC      net/dsa/stubs.o
  CC      net/bridge/br_multicast.o
  CC      net/dsa/conduit.o
  CC      net/ipv6/exthdrs.o
  CC      net/devlink/rate.o
  CC      net/dsa/devlink.o
  CC      net/ipv6/datagram.o
  CC      net/devlink/linecard.o
  CC      net/dsa/dsa.o
  CC      net/bridge/br_mdb.o
  CC      net/ipv6/ip6_flowlabel.o
  CC      net/devlink/sh_dev.o
  CC      net/dsa/netlink.o
  CC      net/ipv6/inet6_connection_sock.o
  AR      net/devlink/built-in.a
  CC      net/strparser/strparser.o
  CC      net/bridge/br_multicast_eht.o
  CC      net/dsa/port.o
  CC      net/ipv6/udp_offload.o
  AR      net/strparser/built-in.a
  CC      net/ipv6/seg6.o
  CC      net/bridge/br_vlan.o
  CC      net/l2tp/l2tp_core.o
  CC      net/dsa/switch.o
  CC      net/ipv6/fib6_notifier.o
  CC      net/ipv6/rpl.o
  CC      net/bridge/br_vlan_tunnel.o
  CC      net/dsa/tag.o
  CC      net/ipv6/ioam6.o
  CC      net/l2tp/l2tp_ppp.o
  CC      net/bridge/br_vlan_options.o
  CC      net/dsa/tag_8021q.o
  CC      net/ipv6/sysctl_net_ipv6.o
  AR      net/l2tp/built-in.a
  CC      net/8021q/vlan_core.o
  CC      net/dsa/trace.o
  CC      net/bridge/br_mst.o
  CC      net/ipv6/ip6mr.o
  CC      net/8021q/vlan.o
  CC      net/bridge/br_switchdev.o
  CC      net/dsa/user.o
  CC      net/8021q/vlan_dev.o
  CC      net/bridge/br_netfilter_hooks.o
  CC      net/ipv6/xfrm6_policy.o
  CC      net/8021q/vlan_netlink.o
  CC      net/dsa/tag_zx279133_rtl8372n.o
  CC      net/ipv6/xfrm6_state.o
  CC      net/8021q/vlanproc.o
  CC      net/bridge/br_netfilter_ipv6.o
  CC      net/ipv6/xfrm6_input.o
  AR      net/dsa/built-in.a
  AR      net/wireless/tests/built-in.a
  CC      net/wireless/core.o
  AR      net/8021q/built-in.a
  CC      net/ipv6/xfrm6_output.o
  AR      net/bridge/built-in.a
  CC      net/wireless/sysfs.o
  CC      net/ipv6/xfrm6_protocol.o
  AR      net/mac80211/tests/built-in.a
  CC      net/mac80211/main.o
  CC      net/mac80211/status.o
  CC      net/wireless/radiotap.o
  CC      net/ipv6/netfilter.o
  CC      net/wireless/util.o
  CC      net/rfkill/core.o
  CC      net/mac80211/driver-ops.o
  CC      net/ipv6/fib6_rules.o
  CC      net/rfkill/input.o
  AR      net/rfkill/built-in.a
  CC      net/switchdev/switchdev.o
  CC      net/ipv6/proc.o
  CC      net/mac80211/sta_info.o
  CC      net/wireless/reg.o
  AR      net/switchdev/built-in.a
  CC      net/l3mdev/l3mdev.o
  CC      net/ipv6/syncookies.o
  AR      net/l3mdev/built-in.a
  CC      net/mac80211/wep.o
  CC      net/ipv6/seg6_iptunnel.o
  CC      net/wireless/scan.o
  CC      net/mptcp/protocol.o
  CC      net/mac80211/aead_api.o
  CC      net/ipv6/seg6_local.o
  CC      net/mac80211/wpa.o
  CC      net/mac80211/scan.o
  CC      net/ipv6/ah6.o
  CC      net/wireless/nl80211.o
  CC      net/mptcp/subflow.o
  CC      net/ipv6/esp6.o
  CC      net/mac80211/offchannel.o
  CC      net/ipv6/addrconf_core.o
  CC      net/mptcp/options.o
  CC      net/mac80211/ht.o
  CC      net/ipv6/exthdrs_core.o
  CC      net/ipv6/ip6_checksum.o
  CC      net/mac80211/agg-tx.o
  CC      net/mptcp/token.o
  CC      net/ipv6/ip6_icmp.o
  CC      net/mptcp/crypto.o
  CC      net/mac80211/agg-rx.o
  CC      net/ipv6/output_core.o
  CC      net/mptcp/ctrl.o
  CC      net/mac80211/vht.o
  CC      net/ipv6/protocol.o
  CC      net/mptcp/pm.o
  CC      net/ipv6/ip6_offload.o
  CC      net/mac80211/he.o
  CC      net/ipv6/exthdrs_offload.o
  CC      net/mptcp/diag.o
  CC      net/mac80211/s1g.o
  CC      net/ipv6/inet6_hashtables.o
  CC      net/mptcp/mib.o
  CC      net/mac80211/ibss.o
  CC      net/wireless/mlme.o
  CC      net/ipv6/ip6_udp_tunnel.o
  CC      net/mptcp/pm_netlink.o
  CC      net/mac80211/iface.o
  CC      net/ipv6/mcast_snoop.o
  CC      net/mptcp/sockopt.o
  CC      net/wireless/ibss.o
  CC      net/ipv6/ndisc_snoop.o
  CC      net/mac80211/link.o
  CC      net/mptcp/pm_userspace.o
  AR      net/ipv6/built-in.a
  CC      net/devres.o
  CC      net/wireless/sme.o
  CC      net/mac80211/rate.o
  CC      net/mptcp/fastopen.o
  CC      net/socket.o
  CC      net/wireless/chan.o
  CC      net/mptcp/sched.o
  CC      net/mac80211/tkip.o
  CC      net/mptcp/mptcp_pm_gen.o
  CC      net/mptcp/pm_kernel.o
  CC      net/mac80211/aes_cmac.o
  CC      net/wireless/ethtool.o
  CC      net/compat.o
  CC      net/mac80211/aes_gmac.o
  CC      net/wireless/mesh.o
  CC      net/mptcp/syncookies.o
  CC      net/sysctl_net.o
  CC      net/mac80211/fils_aead.o
  CC      net/mptcp/mptcp_diag.o
  CC      net/wireless/ap.o
  CC      net/wireless/trace.o
  CC      net/mac80211/cfg.o
  AR      net/mptcp/built-in.a
  CC      net/wireless/ocb.o
  CC      net/mac80211/ethtool.o
  CC      net/mac80211/rx.o
  CC      net/wireless/michael-mic.o
  CC      net/mac80211/spectmgmt.o
  CC      net/wireless/pmsr.o
  CC      net/wireless/of.o
  CC      net/mac80211/tx.o
  CC      net/mac80211/key.o
  CC      net/wireless/ros_c2.o
  CC      net/mac80211/util.o
  GEN     net/wireless/shipped-certs.c
  CC      net/wireless/shipped-certs.o
  CC      net/mac80211/parse.o
  CC      net/mac80211/wme.o
  AR      net/wireless/built-in.a
  CC      net/mac80211/chan.o
  CC      net/mac80211/ap.o
  CC      net/mac80211/trace.o
  CC      net/mac80211/mlme.o
  CC      net/mac80211/tdls.o
  CC      net/mac80211/ocb.o
  CC      net/mac80211/airtime.o
  CC      net/mac80211/eht.o
  CC      net/mac80211/uhr.o
  CC      net/mac80211/nan.o
  CC      net/mac80211/pm.o
  CC      net/mac80211/rc80211_minstrel_ht.o
  CC      net/mac80211/wbrf.o
  AR      net/mac80211/built-in.a
  AR      net/built-in.a
make[2]: *** [/tmp/probe/kernel/Makefile:2247: .] Error 2
make[1]: *** [/tmp/probe/kernel/Makefile:248: __sub-make] Error 2
make[1]: Leaving directory '/tmp/probe/build'
make: *** [Makefile:248: __sub-make] Error 2
```
