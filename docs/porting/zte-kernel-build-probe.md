# ZTE 7.4 kernel build probe

- Base kernel: Enceka/kernel-onutik@6a8d1f0938d8a59763836833ca5e4c9eda288af7
- ZTE patch source: OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a
- Patching: total=89 applied=76 failed=13
- Patches needing manual resolution:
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
  CONMK   drivers/tty/vt/consolemap_deftbl.c
  CC      drivers/tty/vt/ucs.o
  CC      drivers/tty/vt/consolemap_deftbl.o
  AR      drivers/tty/vt/built-in.a
  AR      drivers/tty/serial/8250/built-in.a
  CC      drivers/tty/serial/serial_core.o
  AR      drivers/char/built-in.a
  CC      drivers/tty/tty_io.o
  CC      net/sched/sch_htb.o
  CC      lib/percpu_counter.o
  CC      lib/syscall.o
  CC      lib/errname.o
  CC      lib/nlattr.o
  AR      net/bpf/built-in.a
  CC      net/sched/sch_sfq.o
  CC      drivers/tty/serial/serial_base_bus.o
  AR      drivers/iommu/arm/arm-smmu/built-in.a
  AR      drivers/iommu/arm/arm-smmu-v3/built-in.a
  AR      drivers/iommu/arm/built-in.a
  AR      drivers/iommu/iommufd/built-in.a
  CC      drivers/iommu/iommu.o
  CC      drivers/tty/serial/serial_ctrl.o
  CC      lib/checksum.o
  CC      lib/atomic64_test.o
  CC      net/sched/sch_fq_codel.o
  CC      drivers/tty/serial/serial_port.o
  CC      drivers/tty/serial/earlycon.o
  CC      drivers/iommu/iommu-pages.o
  CC      lib/cpu_rmap.o
  CC      drivers/tty/serial/amba-pl011.o
  CC      net/sched/sch_cake.o
  CC      lib/dynamic_queue_limits.o
  CC      drivers/iommu/iommu-traces.o
  CC      lib/glob.o
  CC      drivers/iommu/iommu-sysfs.o
  CC      lib/strncpy_from_user.o
  CC      drivers/iommu/dma-iommu.o
  CC      drivers/tty/serial/fsl_linflexuart.o
  CC      lib/strnlen_user.o
  CC      net/sched/cls_fw.o
  CC      lib/net_utils.o
  CC      drivers/tty/serial/fsl_lpuart.o
  CC      lib/sg_pool.o
  CC      drivers/iommu/iova.o
  CC      net/sched/ematch.o
  CC      lib/stackdepot.o
  CC      drivers/iommu/of_iommu.o
  AR      net/sched/built-in.a
  CC      net/ethtool/ioctl.o
  AR      drivers/tty/serial/built-in.a
  CC      drivers/tty/n_tty.o
  CC      lib/asn1_decoder.o
  AR      drivers/iommu/built-in.a
  GEN     lib/oid_registry_data.c
  AR      net/netfilter/ros/built-in.a
  CC      net/netfilter/core.o
  CC      drivers/tty/tty_ioctl.o
  CC      net/netfilter/nf_log.o
  CC      drivers/tty/tty_ldisc.o
  CC      net/ethtool/common.o
  CC      lib/ucs2_string.o
  CC      drivers/tty/tty_buffer.o
  CC      net/netfilter/nf_queue.o
  CC      lib/sbitmap.o
  CC      drivers/tty/tty_port.o
  CC      net/ethtool/netlink.o
  CC      lib/group_cpus.o
  CC      net/netfilter/nf_sockopt.o
  CC      drivers/tty/tty_mutex.o
  CC      drivers/tty/tty_ldsem.o
  CC      lib/devmem_is_allowed.o
  CC      net/netfilter/utils.o
  CC      net/ethtool/bitset.o
  AR      lib/lib.a
  CC      drivers/tty/tty_baudrate.o
  CC      lib/oid_registry.o
  CC      drivers/tty/tty_jobctrl.o
  AR      lib/built-in.a
  AR      drivers/gpu/host1x/built-in.a
  AR      drivers/gpu/drm/tests/built-in.a
  AR      drivers/gpu/drm/arm/built-in.a
  AR      drivers/gpu/drm/clients/built-in.a
  AR      drivers/gpu/drm/display/built-in.a
  AR      drivers/gpu/drm/renesas/rcar-du/built-in.a
  AR      drivers/gpu/drm/renesas/rz-du/built-in.a
  AR      drivers/gpu/drm/renesas/built-in.a
  AR      drivers/gpu/drm/omapdrm/built-in.a
  AR      drivers/gpu/drm/tilcdc/built-in.a
  AR      drivers/gpu/drm/imx/built-in.a
  AR      drivers/gpu/drm/panel/built-in.a
  AR      drivers/gpu/drm/bridge/analogix/built-in.a
  AR      drivers/gpu/drm/bridge/cadence/built-in.a
  CC      net/netfilter/nfnetlink.o
  AR      drivers/gpu/drm/bridge/imx/built-in.a
  AR      drivers/gpu/drm/bridge/synopsys/built-in.a
  AR      drivers/gpu/drm/bridge/built-in.a
  AR      drivers/gpu/drm/hisilicon/built-in.a
  AR      drivers/gpu/drm/mxsfb/built-in.a
  AR      drivers/gpu/drm/sysfb/built-in.a
  AR      drivers/gpu/drm/tiny/built-in.a
  AR      drivers/gpu/drm/xlnx/built-in.a
  AR      drivers/gpu/drm/gud/built-in.a
  AR      drivers/gpu/drm/sitronix/built-in.a
  AR      drivers/gpu/drm/solomon/built-in.a
  AR      drivers/gpu/drm/built-in.a
  AR      drivers/gpu/vga/built-in.a
  AR      drivers/gpu/tests/built-in.a
  AR      drivers/gpu/built-in.a
  CC      net/ipv4/netfilter/nf_defrag_ipv4.o
  CC      net/ethtool/strset.o
  CC      drivers/tty/n_null.o
  CC      drivers/tty/pty.o
  CC      net/netfilter/nf_conntrack_core.o
  CC      net/ipv4/netfilter/nf_reject_ipv4.o
  CC      net/ethtool/linkinfo.o
  CC      drivers/tty/sysrq.o
  CC      net/ethtool/linkmodes.o
  CC      net/ipv4/netfilter/nf_nat_pptp.o
  AR      drivers/tty/built-in.a
  CC      drivers/base/power/sysfs.o
  CC      net/ethtool/rss.o
  CC      drivers/base/power/generic_ops.o
  CC      net/ipv4/netfilter/ip_tables.o
  CC      net/netfilter/nf_conntrack_standalone.o
  CC      drivers/base/power/common.o
  CC      drivers/base/power/qos.o
  CC      net/ethtool/linkstate.o
  CC      net/netfilter/nf_conntrack_expect.o
  CC      net/ipv4/netfilter/iptable_filter.o
  CC      net/ethtool/debug.o
  CC      drivers/base/power/runtime.o
  CC      net/netfilter/nf_conntrack_helper.o
  CC      net/ipv4/netfilter/iptable_mangle.o
  CC      net/ethtool/wol.o
  CC      drivers/base/power/wakeirq.o
  CC      net/netfilter/nf_conntrack_proto.o
  CC      net/ipv4/netfilter/iptable_nat.o
  CC      drivers/base/power/main.o
  CC      net/ethtool/features.o
  CC      net/ipv4/netfilter/iptable_raw.o
  CC      net/netfilter/nf_conntrack_proto_generic.o
  CC      net/ethtool/privflags.o
  CC      drivers/base/power/wakeup.o
  CC      net/ipv4/netfilter/ipt_REJECT.o
  CC      net/netfilter/nf_conntrack_proto_tcp.o
  CC      net/ethtool/rings.o
  CC      drivers/base/power/wakeup_stats.o
  AR      net/ipv4/netfilter/built-in.a
  CC      net/ipv4/route.o
  CC      net/ethtool/channels.o
  CC      drivers/base/power/clock_ops.o
  CC      net/netfilter/nf_conntrack_proto_udp.o
  AR      drivers/base/power/built-in.a
  CC      drivers/base/firmware_loader/builtin/main.o
  CC      net/ethtool/coalesce.o
make[7]: *** No rule to make target '/tmp/probe/kernel/firmware/zte/zx279133/mcode_intel.bin', needed by 'drivers/base/firmware_loader/builtin/zte/zx279133/mcode_intel.bin.gen.o'.  Stop.
make[7]: *** Waiting for unfinished jobs....
error: empty firmware: /tmp/probe/kernel/firmware/zte/zx279133/mcode_intel.bin
make[7]: *** [/tmp/probe/kernel/drivers/base/firmware_loader/builtin/Makefile:40: drivers/base/firmware_loader/builtin/zte/zx279133/mcode_intel.bin.gen.S] Error 1
make[6]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/base/firmware_loader/builtin] Error 2
make[5]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/base/firmware_loader] Error 2
make[4]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers/base] Error 2
make[3]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: drivers] Error 2
make[3]: *** Waiting for unfinished jobs....
  CC      net/ipv4/inetpeer.o
  CC      net/netfilter/nf_conntrack_proto_icmp.o
  CC      net/ethtool/pause.o
  CC      net/tls/tls_main.o
  CC      net/ipv4/protocol.o
  CC      net/netfilter/nf_conntrack_extend.o
  CC      net/ethtool/eee.o
  CC      net/ipv4/ip_input.o
  CC      net/netfilter/nf_conntrack_acct.o
  CC      net/tls/tls_sw.o
  CC      net/ethtool/tsinfo.o
  CC      net/netfilter/nf_conntrack_seqadj.o
  CC      net/ipv4/ip_fragment.o
  CC      net/ethtool/cabletest.o
  CC      net/netfilter/nf_conntrack_proto_icmpv6.o
  CC      net/ipv4/ip_forward.o
  CC      net/tls/tls_proc.o
  CC      net/ethtool/tunnels.o
  CC      net/netfilter/ros_assign.o
  CC      net/ipv4/ip_options.o
  CC      net/tls/trace.o
  CC      net/ethtool/fec.o
  CC      net/netfilter/nf_conntrack_timeout.o
  CC      net/tls/tls_strp.o
  CC      net/ipv4/ip_output.o
  CC      net/netfilter/nf_conntrack_ecache.o
  CC      net/ethtool/eeprom.o
  CC      net/netfilter/nf_conntrack_proto_sctp.o
  CC      net/ethtool/stats.o
  AR      net/tls/built-in.a
  CC      net/netfilter/nf_conntrack_proto_gre.o
  CC      net/ipv4/ip_sockglue.o
  CC      net/ethtool/phc_vclocks.o
  CC      net/xfrm/xfrm_policy.o
  CC      net/netfilter/nf_conntrack_netlink.o
  CC      net/ethtool/mm.o
  CC      net/ipv4/inet_hashtables.o
  CC      net/ethtool/module.o
  CC      net/netfilter/nf_conntrack_pptp.o
  CC      net/ethtool/cmis_fw_update.o
  CC      net/xfrm/xfrm_state.o
  CC      net/netfilter/nf_nat_core.o
  CC      net/ipv4/inet_timewait_sock.o
  CC      net/ethtool/cmis_cdb.o
  CC      net/netfilter/nf_nat_proto.o
  CC      net/ipv4/inet_connection_sock.o
  CC      net/ethtool/pse-pd.o
  CC      net/xfrm/xfrm_hash.o
  CC      net/ethtool/plca.o
  CC      net/netfilter/nf_nat_helper.o
  CC      net/xfrm/xfrm_input.o
  CC      net/ipv4/tcp.o
  CC      net/ethtool/phy.o
  CC      net/netfilter/nf_nat_redirect.o
  CC      net/xfrm/xfrm_output.o
  CC      net/ethtool/tsconfig.o
  CC      net/netfilter/nf_nat_masquerade.o
  CC      net/ethtool/mse.o
  CC      net/xfrm/xfrm_sysctl.o
  CC      net/netfilter/x_tables.o
  CC      net/ipv4/tcp_input.o
  CC      net/ethtool/port.o
  CC      net/xfrm/xfrm_replay.o
  AR      net/ethtool/built-in.a
  CC      net/unix/af_unix.o
  CC      net/xfrm/xfrm_device.o
  CC      net/netfilter/xt_tcpudp.o
  CC      net/xfrm/xfrm_nat_keepalive.o
  CC      net/netfilter/xt_mark.o
  CC      net/xfrm/xfrm_algo.o
  CC      net/unix/garbage.o
  CC      net/netfilter/xt_PASSTHR.o
  CC      net/ipv4/tcp_output.o
  CC      net/netfilter/xt_connmark.o
  CC      net/xfrm/xfrm_user.o
  CC      net/unix/sysctl_net_unix.o
  CC      net/netfilter/xt_nat.o
  AR      net/unix/built-in.a
  CC      net/ipv6/netfilter/ip6_tables.o
  CC      net/netfilter/xt_CT.o
  AR      net/xfrm/built-in.a
  CC      net/ipv4/tcp_timer.o
  CC      net/ipv6/netfilter/ip6table_filter.o
  CC      net/netfilter/xt_DSCP.o
  CC      net/ipv6/af_inet6.o
  CC      net/ipv4/tcp_ipv4.o
  CC      net/netfilter/xt_HL.o
  CC      net/ipv6/netfilter/ip6table_mangle.o
  CC      net/packet/af_packet.o
  CC      net/netfilter/xt_REDIRECT.o
  CC      net/ipv6/netfilter/ip6table_raw.o
  CC      net/netfilter/xt_MASQUERADE.o
  CC      net/ipv4/tcp_minisocks.o
  CC      net/ipv6/netfilter/ip6table_nat.o
  CC      net/netfilter/xt_ein.o
  CC      net/ipv6/netfilter/nf_defrag_ipv6_hooks.o
  CC      net/ipv4/tcp_cong.o
  AR      net/packet/built-in.a
  CC      net/ipv6/anycast.o
  CC      net/netfilter/xt_TCPMSS.o
  CC      net/ipv6/netfilter/nf_conntrack_reasm.o
  CC      net/ipv4/tcp_metrics.o
  CC      net/key/af_key.o
  CC      net/netfilter/xt_addrtype.o
  CC      net/ipv6/netfilter/nf_reject_ipv6.o
  CC      net/ipv4/tcp_fastopen.o
  CC      net/netfilter/xt_comment.o
  AR      net/key/built-in.a
  CC      net/ipv6/ip6_output.o
  CC      net/netfilter/xt_conntrack.o
  CC      net/ipv6/netfilter/ip6t_REJECT.o
  CC      net/ipv4/tcp_recovery.o
  CC      net/netfilter/xt_iprange.o
  AR      net/ipv6/netfilter/built-in.a
  CC      net/bridge/netfilter/ebtables.o
  CC      net/ipv4/tcp_ulp.o
  CC      net/netfilter/xt_l2tp.o
  CC      net/ipv6/ip6_input.o
  CC      net/ipv4/tcp_offload.o
  CC      net/netfilter/xt_limit.o
  CC      net/bridge/netfilter/ebtable_filter.o
  CC      net/ipv6/addrconf.o
  CC      net/netfilter/xt_mac.o
  CC      net/ipv4/tcp_plb.o
  CC      net/bridge/netfilter/ebt_arp.o
  CC      net/netfilter/xt_multiport.o
  CC      net/ipv4/datagram.o
  CC      net/bridge/netfilter/ebt_ip.o
  CC      net/bridge/netfilter/ebt_ip6.o
  CC      net/ipv4/raw.o
  CC      net/netfilter/xt_physdev.o
  CC      net/bridge/netfilter/ebt_vlan.o
  CC      net/netfilter/xt_state.o
  CC      net/ipv6/addrlabel.o
  CC      net/ipv4/udp.o
  CC      net/netfilter/xt_tls.o
  CC      net/bridge/netfilter/ebt_arpreply.o
  CC      net/ipv6/route.o
  AR      net/bridge/netfilter/built-in.a
  CC      net/bridge/br.o
  CC      net/netfilter/nf_hooks_lwtunnel.o
  AR      net/netfilter/built-in.a
  CC      net/devlink/core.o
  CC      net/bridge/br_device.o
  CC      net/ipv4/udp_offload.o
  CC      net/bridge/br_fdb.o
  CC      net/devlink/netlink.o
  CC      net/ipv4/arp.o
  CC      net/ipv6/ip6_fib.o
  CC      net/devlink/netlink_gen.o
  CC      net/bridge/br_forward.o
  CC      net/ipv4/icmp.o
  CC      net/devlink/dev.o
  CC      net/ipv6/ipv6_sockglue.o
  CC      net/bridge/br_if.o
  CC      net/ipv4/devinet.o
  CC      net/devlink/port.o
  CC      net/bridge/br_input.o
  CC      net/ipv6/ndisc.o
  CC      net/devlink/sb.o
  CC      net/bridge/br_ioctl.o
  CC      net/ipv4/af_inet.o
  CC      net/ipv6/udp.o
  CC      net/bridge/br_stp.o
  CC      net/devlink/dpipe.o
  CC      net/ipv4/igmp.o
/tmp/probe/kernel/net/bridge/br_stp.c:89:4: warning: no previous prototype for ‘br_port_get_stp_state_rcu’ [-Wmissing-prototypes]
   89 | u8 br_port_get_stp_state_rcu(const struct net_device *dev)
      |    ^~~~~~~~~~~~~~~~~~~~~~~~~
  CC      net/bridge/br_stp_bpdu.o
  CC      net/devlink/resource.o
  CC      net/ipv6/raw.o
  CC      net/bridge/br_stp_if.o
  CC      net/devlink/param.o
  CC      net/ipv4/fib_frontend.o
  CC      net/ipv6/icmp.o
  CC      net/bridge/br_stp_timer.o
  CC      net/devlink/region.o
  CC      net/bridge/br_netlink.o
  CC      net/ipv4/fib_semantics.o
  CC      net/ipv6/mcast.o
  CC      net/devlink/health.o
  CC      net/bridge/br_netlink_tunnel.o
  CC      net/ipv4/fib_trie.o
  CC      net/devlink/trap.o
  CC      net/bridge/br_arp_nd_proxy.o
  CC      net/ipv6/reassembly.o
  CC      net/bridge/br_sysfs_if.o
  CC      net/ipv6/tcp_ipv6.o
  CC      net/devlink/rate.o
  CC      net/ipv4/fib_notifier.o
  CC      net/ipv4/inet_fragment.o
  CC      net/bridge/br_sysfs_br.o
  CC      net/devlink/linecard.o
  CC      net/ipv6/ping.o
  CC      net/bridge/br_nf_core.o
  CC      net/ipv4/ping.o
  CC      net/devlink/sh_dev.o
  CC      net/ipv6/exthdrs.o
  CC      net/bridge/br_multicast.o
  AR      net/devlink/built-in.a
  CC      net/ipv4/ip_tunnel_core.o
  CC      net/ipv6/datagram.o
  CC      net/bridge/br_mdb.o
  CC      net/ipv4/gre_offload.o
  CC      net/ipv6/ip6_flowlabel.o
/tmp/probe/kernel/net/bridge/br_mdb.c:1736:28: warning: ‘struct br_mdb_snapshot_entry’ declared inside parameter list will not be visible outside of this definition or declaration
 1736 |                     struct br_mdb_snapshot_entry *entries,
      |                            ^~~~~~~~~~~~~~~~~~~~~
/tmp/probe/kernel/net/bridge/br_mdb.c:1735:5: warning: no previous prototype for ‘br_mdb_snapshot’ [-Wmissing-prototypes]
 1735 | int br_mdb_snapshot(const struct net_device *br_dev,
      |     ^~~~~~~~~~~~~~~
/tmp/probe/kernel/net/bridge/br_mdb.c: In function ‘br_mdb_snapshot’:
/tmp/probe/kernel/net/bridge/br_mdb.c:1758:31: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1758 |                 out = &entries[count];
      |                               ^
/tmp/probe/kernel/net/bridge/br_mdb.c:1759:38: error: invalid application of ‘sizeof’ to incomplete type ‘struct br_mdb_snapshot_entry’
 1759 |                 memset(out, 0, sizeof(*out));
      |                                      ^
/tmp/probe/kernel/net/bridge/br_mdb.c:1760:20: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1760 |                 out->addr = mp->addr;
      |                    ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1761:20: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1761 |                 out->host_joined = mp->host_joined;
      |                    ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1769:36: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1769 |                                 out->has_src_filter = true;
      |                                    ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1770:32: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1770 |                         if (out->port_count < BR_MDB_SNAPSHOT_MAX_PORTS) {
      |                                ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1770:47: error: ‘BR_MDB_SNAPSHOT_MAX_PORTS’ undeclared (first use in this function)
 1770 |                         if (out->port_count < BR_MDB_SNAPSHOT_MAX_PORTS) {
      |                                               ^~~~~~~~~~~~~~~~~~~~~~~~~
/tmp/probe/kernel/net/bridge/br_mdb.c:1770:47: note: each undeclared identifier is reported only once for each function it appears in
/tmp/probe/kernel/net/bridge/br_mdb.c:1771:43: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1771 |                                 memcpy(out->port_eth_addr[out->port_count],
      |                                           ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1771:62: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1771 |                                 memcpy(out->port_eth_addr[out->port_count],
      |                                                              ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1773:36: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1773 |                                 out->port_ifindexes[out->port_count++] =
      |                                    ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1773:56: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1773 |                                 out->port_ifindexes[out->port_count++] =
      |                                                        ^~
/tmp/probe/kernel/net/bridge/br_mdb.c:1776:36: error: invalid use of undefined type ‘struct br_mdb_snapshot_entry’
 1776 |                                 out->port_overflow = true;
      |                                    ^~
make[5]: *** [/tmp/probe/kernel/scripts/Makefile.build:290: net/bridge/br_mdb.o] Error 1
make[5]: *** Waiting for unfinished jobs....
  CC      net/dsa/stubs.o
  CC      net/ipv4/metrics.o
  CC      net/ipv6/inet6_connection_sock.o
  CC      net/dsa/conduit.o
make[4]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: net/bridge] Error 2
make[4]: *** Waiting for unfinished jobs....
  CC      net/dsa/devlink.o
  CC      net/ipv4/netlink.o
  CC      net/ipv6/udp_offload.o
  CC      net/dsa/dsa.o
  CC      net/ipv4/nexthop.o
  CC      net/ipv6/seg6.o
  CC      net/dsa/netlink.o
  CC      net/ipv6/fib6_notifier.o
  CC      net/ipv4/udp_tunnel_stub.o
  CC      net/dsa/port.o
  CC      net/ipv6/rpl.o
  CC      net/dsa/switch.o
  CC      net/ipv4/ip_tunnel.o
  CC      net/ipv6/ioam6.o
  CC      net/ipv4/sysctl_net_ipv4.o
  CC      net/dsa/tag.o
  CC      net/ipv6/sysctl_net_ipv6.o
  CC      net/ipv4/proc.o
  CC      net/dsa/tag_8021q.o
  CC      net/ipv4/fib_rules.o
  CC      net/ipv6/ip6mr.o
  CC      net/ipv4/ipmr.o
  CC      net/dsa/trace.o
  CC      net/ipv6/xfrm6_policy.o
  CC      net/dsa/user.o
  CC      net/ipv6/xfrm6_state.o
  CC      net/ipv4/ipmr_base.o
  CC      net/ipv6/xfrm6_input.o
  CC      net/dsa/tag_zx279133_rtl8372n.o
  CC      net/ipv4/ipip.o
  CC      net/ipv6/xfrm6_output.o
  CC      net/ipv6/xfrm6_protocol.o
  AR      net/dsa/built-in.a
  CC      net/ipv4/gre_demux.o
  CC      net/ipv6/netfilter.o
  CC      net/ipv6/fib6_rules.o
  CC      net/ipv6/proc.o
  CC      net/ipv4/ip_gre.o
  CC      net/ipv6/syncookies.o
  CC      net/ipv4/udp_tunnel_core.o
  CC      net/ipv6/seg6_iptunnel.o
  CC      net/ipv4/udp_tunnel_nic.o
  CC      net/ipv6/seg6_local.o
  CC      net/ipv4/syncookies.o
  CC      net/ipv4/ah4.o
  CC      net/ipv6/ah6.o
  CC      net/ipv6/esp6.o
  CC      net/ipv4/esp4.o
  CC      net/ipv6/addrconf_core.o
  CC      net/ipv4/tunnel4.o
  CC      net/ipv4/netfilter.o
  CC      net/ipv6/exthdrs_core.o
  CC      net/ipv4/inet_diag.o
  CC      net/ipv6/ip6_checksum.o
  CC      net/ipv4/tcp_diag.o
  CC      net/ipv6/ip6_icmp.o
  CC      net/ipv4/tcp_cubic.o
  CC      net/ipv4/tcp_bpf.o
  CC      net/ipv6/output_core.o
  CC      net/ipv4/xfrm4_policy.o
  CC      net/ipv6/protocol.o
  CC      net/ipv6/ip6_offload.o
  CC      net/ipv4/xfrm4_state.o
  CC      net/ipv6/exthdrs_offload.o
  CC      net/ipv4/xfrm4_input.o
  CC      net/ipv6/inet6_hashtables.o
  CC      net/ipv4/xfrm4_output.o
  CC      net/ipv6/ip6_udp_tunnel.o
  CC      net/ipv6/mcast_snoop.o
  CC      net/ipv4/xfrm4_protocol.o
  CC      net/ipv6/ndisc_snoop.o
  AR      net/ipv4/built-in.a
  AR      net/ipv6/built-in.a
make[3]: *** [/tmp/probe/kernel/scripts/Makefile.build:572: net] Error 2
make[2]: *** [/tmp/probe/kernel/Makefile:2247: .] Error 2
make[1]: *** [/tmp/probe/kernel/Makefile:248: __sub-make] Error 2
make[1]: Leaving directory '/tmp/probe/build'
make: *** [Makefile:248: __sub-make] Error 2
```
