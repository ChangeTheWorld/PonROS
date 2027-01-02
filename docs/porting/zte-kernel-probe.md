# ZTE 7.4 kernel patch probe

- Base kernel: Enceka/kernel-onutik@6a8d1f0938d8a59763836833ca5e4c9eda288af7
- ZTE patch source: OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a
- Patch files: 89
- Applied cleanly: 76
- Patches requiring manual resolution: 13

## Failed patches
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

## Reject files
- drivers/mtd/Makefile.rej: 1 rejected hunk(s)
- drivers/mtd/nand/spi/Makefile.rej: 1 rejected hunk(s)
- drivers/mtd/ubi/block.c.rej: 2 rejected hunk(s)
- drivers/net/phy/phy_device.c.rej: 1 rejected hunk(s)
- drivers/net/phy/realtek/realtek_main.c.rej: 1 rejected hunk(s)
- drivers/nvmem/layouts/Makefile.rej: 1 rejected hunk(s)
- include/linux/if_bridge.h.rej: 1 rejected hunk(s)
- include/net/netfilter/nf_flow_table.h.rej: 1 rejected hunk(s)
- net/netfilter/nf_flow_table_core.c.rej: 3 rejected hunk(s)
- net/netfilter/nf_flow_table_ip.c.rej: 2 rejected hunk(s)
- net/netfilter/nf_flow_table_offload.c.rej: 2 rejected hunk(s)
- net/netfilter/nf_flow_table_path.c.rej: 7 rejected hunk(s)
- net/netfilter/nft_flow_offload.c.rej: 3 rejected hunk(s)

## Failure details (first 100 lines per patch)
### 170-nvmem-sr1010-tags.patch
patching file Documentation/devicetree/bindings/nvmem/layouts/nvmem-layout.yaml
patching file Documentation/devicetree/bindings/nvmem/layouts/zte,sr1010-tags.yaml
patching file drivers/nvmem/layouts/Kconfig
patching file drivers/nvmem/layouts/Makefile
Hunk #1 FAILED at 8.
1 out of 1 hunk FAILED -- saving rejects to file drivers/nvmem/layouts/Makefile.rej
patching file drivers/nvmem/layouts/zte-tags.c
patching file drivers/nvmem/layouts/zte-tags.h

### 190-mtd-sr1010-spinand.patch
patching file Documentation/devicetree/bindings/mtd/spi-nand.yaml
patching file drivers/mtd/mtdcore.c
patching file drivers/mtd/mtdpart.c
patching file drivers/mtd/nand/bbt.c
patching file drivers/mtd/nand/spi/core.c
Hunk #9 succeeded at 1146 (offset 1 line).
Hunk #10 succeeded at 1233 (offset 2 lines).
Hunk #11 succeeded at 1435 (offset 3 lines).
Hunk #12 succeeded at 1702 (offset 3 lines).
Hunk #13 succeeded at 1881 (offset 3 lines).
Hunk #14 succeeded at 1940 (offset 3 lines).
Hunk #15 succeeded at 1976 (offset 3 lines).
Hunk #16 succeeded at 2075 (offset 3 lines).
Hunk #17 succeeded at 2117 (offset 3 lines).
Hunk #18 succeeded at 2141 (offset 3 lines).
Hunk #19 succeeded at 2153 (offset 3 lines).
Hunk #20 succeeded at 2186 (offset 3 lines).
Hunk #21 succeeded at 2199 (offset 2 lines).
Hunk #22 succeeded at 2213 (offset 2 lines).
patching file drivers/mtd/nand/spi/winbond.c
Hunk #3 succeeded at 825 (offset 60 lines).
Hunk #4 succeeded at 955 (offset 81 lines).
patching file include/linux/mtd/mtd.h
patching file include/linux/mtd/spinand.h
Hunk #2 succeeded at 445 (offset 1 line).
Hunk #3 succeeded at 592 (offset 1 line).
Hunk #4 succeeded at 622 (offset 1 line).
Hunk #5 succeeded at 671 (offset 1 line).
Hunk #6 succeeded at 780 (offset 1 line).
Hunk #7 succeeded at 796 (offset 1 line).
Hunk #8 succeeded at 831 (offset 1 line).
patching file drivers/mtd/nand/spi/dosilicon.c
patching file drivers/mtd/nand/spi/foresee.c
patching file drivers/mtd/nand/spi/heyangtek.c
patching file drivers/mtd/nand/spi/esmt.c
patching file drivers/mtd/nand/spi/fmsh.c
patching file drivers/mtd/nand/spi/unim.c
patching file drivers/mtd/nand/spi/Makefile
Hunk #1 FAILED at 1.
1 out of 1 hunk FAILED -- saving rejects to file drivers/mtd/nand/spi/Makefile.rej

### 264-mtd-of-concat-driver.patch
patching file drivers/mtd/Kconfig
patching file drivers/mtd/Makefile
Hunk #1 FAILED at 32.
1 out of 1 hunk FAILED -- saving rejects to file drivers/mtd/Makefile.rej
patching file drivers/mtd/mtd_of_concat.c

### 265-mtd-ubi-auto-rootfs-ubiblock.patch
patching file drivers/mtd/ubi/block.c
Hunk #1 succeeded at 40 with fuzz 2 (offset -1 lines).
Hunk #2 succeeded at 326 (offset -2 lines).
Hunk #3 FAILED at 441.
Hunk #4 FAILED at 655.
2 out of 4 hunks FAILED -- saving rejects to file drivers/mtd/ubi/block.c.rej

### 266-net-phy-skip-MMD30-for-RTL8221B-when-reading-C45-IDs.patch
patching file drivers/net/phy/phy_device.c
Hunk #1 FAILED at 811.
Hunk #2 succeeded at 820 (offset -22 lines).
1 out of 2 hunks FAILED -- saving rejects to file drivers/net/phy/phy_device.c.rej

### 300-netfilter-flowtable-lifecycle.patch
patching file include/net/flow_offload.h
patching file include/net/netfilter/nf_flow_table.h
Hunk #3 succeeded at 79 (offset 2 lines).
Hunk #4 succeeded at 91 (offset 2 lines).
Hunk #5 succeeded at 185 (offset 3 lines).
Hunk #6 succeeded at 208 (offset 3 lines).
Hunk #7 succeeded at 217 (offset 3 lines).
Hunk #8 succeeded at 248 with fuzz 2 (offset 3 lines).
Hunk #9 succeeded at 382 (offset 4 lines).
Hunk #10 succeeded at 493 (offset 4 lines).
patching file include/net/netns/flow_table.h
patching file net/netfilter/nf_flow_table_core.c
Hunk #1 FAILED at 6.
Hunk #10 succeeded at 687 with fuzz 1.
Hunk #13 succeeded at 878 (offset -5 lines).
Hunk #14 succeeded at 925 (offset -3 lines).
1 out of 14 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_core.c.rej
patching file net/netfilter/nf_flow_table_ip.c
Hunk #1 succeeded at 472 (offset 7 lines).
Hunk #2 FAILED at 537.
Hunk #3 FAILED at 1133.
2 out of 3 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_ip.c.rej
patching file net/netfilter/nf_flow_table_offload.c
Hunk #8 FAILED at 1099.
Hunk #9 succeeded at 1270 (offset 12 lines).
Hunk #10 succeeded at 1344 (offset 12 lines).
Hunk #11 succeeded at 1374 (offset 12 lines).
Hunk #12 succeeded at 1394 (offset 12 lines).
Hunk #13 succeeded at 1673 (offset 12 lines).
Hunk #14 succeeded at 1696 (offset 12 lines).
1 out of 14 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_offload.c.rej
patching file net/netfilter/nf_flow_table_procfs.c
patching file net/netfilter/nft_flow_offload.c
Hunk #1 succeeded at 136 with fuzz 2 (offset 85 lines).
Hunk #2 FAILED at 120.
Hunk #3 FAILED at 133.
2 out of 3 hunks FAILED -- saving rejects to file net/netfilter/nft_flow_offload.c.rej

### 316-netfilter-client-conntrack-quota.patch
patching file net/netfilter/Kconfig
patching file include/net/netfilter/nf_conntrack.h
patching file net/netfilter/nf_conntrack_core.c
Hunk #4 succeeded at 1125 (offset 40 lines).
Hunk #5 succeeded at 1314 (offset 40 lines).
Hunk #6 succeeded at 2573 (offset 44 lines).
Hunk #7 succeeded at 2823 with fuzz 2 (offset 40 lines).
patching file net/netfilter/nf_flow_table_clients.c
patching file include/net/netfilter/nf_flow_table.h
Hunk #1 succeeded at 259 (offset 3 lines).
Hunk #2 succeeded at 493 (offset 4 lines).
Hunk #3 succeeded at 516 (offset 4 lines).
patching file net/netfilter/nf_flow_table_core.c
Hunk #1 succeeded at 270 (offset -3 lines).
Hunk #2 succeeded at 339 (offset -3 lines).
patching file net/netfilter/nf_flow_table_offload.c
Hunk #1 FAILED at 1233.
1 out of 1 hunk FAILED -- saving rejects to file net/netfilter/nf_flow_table_offload.c.rej
patching file net/netfilter/nf_flow_table_procfs.c
patching file net/netfilter/nft_flow_offload.c
Hunk #1 succeeded at 136 with fuzz 2 (offset 85 lines).
Hunk #2 FAILED at 119.
Hunk #3 FAILED at 134.
2 out of 3 hunks FAILED -- saving rejects to file net/netfilter/nft_flow_offload.c.rej
patching file net/netfilter/nf_conntrack_client_quota.h

### 317-netfilter-flowtable-sqm-learn.patch
patching file include/net/netns/flow_table.h
patching file include/net/netfilter/nf_flow_table.h
Hunk #2 succeeded at 261 (offset 3 lines).
Hunk #3 succeeded at 416 (offset 4 lines).
Hunk #4 succeeded at 551 (offset 4 lines).
patching file net/netfilter/Kconfig
Hunk #1 succeeded at 739 (offset 4 lines).
patching file net/netfilter/Makefile
Hunk #1 succeeded at 254 (offset 8 lines).
patching file net/netfilter/nf_flow_table_core.c
Hunk #1 succeeded at 271 (offset -3 lines).
Hunk #2 succeeded at 340 (offset -3 lines).
Hunk #3 succeeded at 363 (offset -3 lines).
Hunk #4 succeeded at 484 (offset -3 lines).
Hunk #5 succeeded at 662 (offset -3 lines).
Hunk #6 FAILED at 677.
Hunk #7 succeeded at 714 (offset -3 lines).
Hunk #8 succeeded at 744 (offset -3 lines).
Hunk #9 succeeded at 1064 (offset -6 lines).
1 out of 9 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_core.c.rej
patching file net/netfilter/nf_flow_table_ip.c
Hunk #1 FAILED at 538.
Hunk #2 FAILED at 1136.
2 out of 2 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_ip.c.rej
patching file net/netfilter/nf_flow_table_offload.c
Hunk #2 succeeded at 749 (offset -2 lines).
Hunk #3 succeeded at 942 (offset -2 lines).
Hunk #4 succeeded at 1034 (offset -2 lines).
Hunk #5 FAILED at 1175.
Hunk #6 FAILED at 1261.
Hunk #7 FAILED at 1269.
Hunk #8 FAILED at 1280.
Hunk #9 FAILED at 1301.
Hunk #10 succeeded at 1294 with fuzz 1 (offset -122 lines).
Hunk #11 succeeded at 1319 (offset -122 lines).
Hunk #12 succeeded at 1421 (offset -122 lines).
Hunk #13 succeeded at 1441 (offset -122 lines).
Hunk #14 succeeded at 1497 (offset -122 lines).
5 out of 14 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_offload.c.rej
patching file net/netfilter/nf_flow_table_procfs.c
patching file net/netfilter/nft_flow_offload.c
Hunk #1 FAILED at 102.
1 out of 1 hunk FAILED -- saving rejects to file net/netfilter/nft_flow_offload.c.rej
patching file net/netfilter/nf_flow_table_sqm.c
patching file include/linux/skbuff.h
Hunk #1 succeeded at 1043 (offset 7 lines).
patching file include/linux/if_vlan.h
patching file net/netfilter/nf_flow_table_audit.c

### 318-netfilter-l1-l2-funnel-tuning.patch
patching file include/net/netfilter/nf_conntrack.h
Hunk #1 succeeded at 138 (offset 22 lines).
Hunk #2 succeeded at 152 (offset 22 lines).
patching file net/netfilter/nf_conntrack_core.c
Hunk #1 succeeded at 2616 (offset 43 lines).
Hunk #2 succeeded at 2715 (offset 43 lines).
patching file net/netfilter/nft_flow_offload.c
Hunk #2 succeeded at 19 with fuzz 2 (offset -1 lines).
Hunk #3 succeeded at 67 (offset -91 lines).
Hunk #4 succeeded at 77 with fuzz 2 (offset -94 lines).
Hunk #5 succeeded at 90 (offset -94 lines).
Hunk #6 FAILED at 214.
1 out of 6 hunks FAILED -- saving rejects to file net/netfilter/nft_flow_offload.c.rej

### 319-netfilter-flowtable-tunnel-offload.patch
patching file include/net/flow_offload.h
patching file include/net/netfilter/nf_flow_table.h
Hunk #2 succeeded at 54 with fuzz 1.
Hunk #3 succeeded at 95 (offset 2 lines).
Hunk #4 succeeded at 141 (offset 2 lines).
Hunk #5 succeeded at 202 (offset -1 lines).
Hunk #6 succeeded at 220 (offset -1 lines).
Hunk #7 succeeded at 337 (offset -2 lines).
Hunk #8 FAILED at 348.
Hunk #9 succeeded at 444 (offset -4 lines).
Hunk #10 succeeded at 571 (offset -9 lines).
1 out of 10 hunks FAILED -- saving rejects to file include/net/netfilter/nf_flow_table.h.rej
patching file net/netfilter/nf_flow_table_core.c
Hunk #1 FAILED at 4.
Hunk #2 succeeded at 77 (offset -3 lines).
Hunk #3 succeeded at 103 (offset -3 lines).
Hunk #4 succeeded at 172 (offset -6 lines).
Hunk #5 succeeded at 725 (offset -45 lines).
Hunk #6 succeeded at 753 (offset -46 lines).
Hunk #7 succeeded at 781 (offset -46 lines).
Hunk #8 succeeded at 793 (offset -46 lines).
Hunk #9 succeeded at 817 (offset -46 lines).
Hunk #10 succeeded at 940 (offset -46 lines).
Hunk #11 succeeded at 1061 (offset -46 lines).
Hunk #12 FAILED at 1469.
Hunk #13 FAILED at 1518.
3 out of 13 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_core.c.rej
patching file net/netfilter/nf_flow_table_path.c
Hunk #3 succeeded at 19 with fuzz 2 (offset -4 lines).
Hunk #4 FAILED at 67.
Hunk #5 FAILED at 103.
Hunk #6 succeeded at 110 (offset -5 lines).
Hunk #7 FAILED at 152.
Hunk #8 succeeded at 153 (offset -9 lines).
Hunk #9 succeeded at 213 (offset -32 lines).
Hunk #10 succeeded at 269 with fuzz 2 (offset -32 lines).
Hunk #11 FAILED at 310.
Hunk #12 FAILED at 338.
Hunk #13 succeeded at 289 (offset -65 lines).
Hunk #14 succeeded at 322 with fuzz 2 (offset -68 lines).
5 out of 14 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_path.c.rej
patching file net/netfilter/nf_flow_table_ip.c
Hunk #11 succeeded at 693 (offset -10 lines).
Hunk #12 succeeded at 744 (offset -10 lines).
Hunk #13 succeeded at 858 (offset -10 lines).
Hunk #14 succeeded at 921 (offset -10 lines).
Hunk #15 succeeded at 947 (offset -10 lines).
Hunk #16 succeeded at 975 (offset -10 lines).
Hunk #17 succeeded at 1050 (offset -10 lines).
Hunk #18 succeeded at 1255 (offset -10 lines).
Hunk #19 succeeded at 1294 (offset -17 lines).
Hunk #20 succeeded at 1324 (offset -17 lines).
Hunk #21 succeeded at 1352 (offset -17 lines).
Hunk #22 succeeded at 1423 (offset -17 lines).
patching file net/netfilter/nf_flow_table_offload.c
Hunk #2 succeeded at 507 (offset -5 lines).
Hunk #3 succeeded at 548 (offset -5 lines).
Hunk #4 succeeded at 658 (offset -5 lines).
Hunk #5 succeeded at 704 (offset -5 lines).
Hunk #6 succeeded at 809 (offset -16 lines).
Hunk #7 succeeded at 849 (offset -16 lines).
Hunk #8 succeeded at 1093 (offset -16 lines).
Hunk #9 succeeded at 1478 (offset -282 lines).
Hunk #10 succeeded at 1619 (offset -282 lines).
Hunk #11 succeeded at 1665 (offset -282 lines).
patching file net/netfilter/nft_flow_offload.c
Hunk #2 FAILED at 14.
Hunk #3 succeeded at 33 (offset -1 lines).
Hunk #4 succeeded at 81 with fuzz 1 (offset -91 lines).
Hunk #5 succeeded at 101 (offset -94 lines).
Hunk #6 succeeded at 119 (offset -94 lines).
Hunk #7 FAILED at 248.
Hunk #8 FAILED at 403.
3 out of 8 hunks FAILED -- saving rejects to file net/netfilter/nft_flow_offload.c.rej

### 369-net-bridge-export-fdb-replay-and-stp-rcu.patch
patching file include/linux/if_bridge.h
Hunk #3 FAILED at 219.
Hunk #4 succeeded at 261 (offset 11 lines).
1 out of 4 hunks FAILED -- saving rejects to file include/linux/if_bridge.h.rej
patching file net/bridge/br_stp.c
Hunk #1 succeeded at 85 (offset 2 lines).
patching file net/bridge/br_switchdev.c
patching file net/bridge/br_mdb.c
patching file net/bridge/br_multicast.c
Hunk #1 succeeded at 5171 (offset 4 lines).

### 728-net-zx279133-rtl8221b-serdes-sopc-fix.patch
patching file drivers/net/phy/realtek/realtek_main.c
Hunk #1 succeeded at 262 (offset 9 lines).
Hunk #2 succeeded at 2126 (offset 24 lines).
Hunk #3 succeeded at 2175 (offset 24 lines).
Hunk #4 succeeded at 2997 (offset 62 lines).
Hunk #5 FAILED at 4525.
Hunk #6 succeeded at 3475 (offset -1062 lines).
1 out of 6 hunks FAILED -- saving rejects to file drivers/net/phy/realtek/realtek_main.c.rej
patching file drivers/net/ethernet/zte/zx279133-mac.c
patching file drivers/net/ethernet/zte/zx279133.h
patching file drivers/net/ethernet/zte/zx279133-netdev.c

### 736-netfilter-flowtable-stacked-tunnel-gso-sqm.patch
patching file include/net/netfilter/nf_flow_table.h
Hunk #1 succeeded at 310 (offset 2 lines).
Hunk #2 succeeded at 518 (offset 1 line).
Hunk #3 succeeded at 543 (offset 1 line).
patching file net/netfilter/nf_flow_table_path.c
Hunk #2 succeeded at 110 (offset -20 lines).
Hunk #3 FAILED at 152.
Hunk #4 succeeded at 172 with fuzz 2 (offset -25 lines).
Hunk #5 succeeded at 206 (offset -27 lines).
Hunk #6 FAILED at 312.
Hunk #7 FAILED at 369.
Hunk #8 FAILED at 378.
Hunk #9 FAILED at 401.
Hunk #10 FAILED at 422.
Hunk #11 succeeded at 298 (offset -138 lines).
Hunk #12 FAILED at 562.
7 out of 12 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_path.c.rej
patching file net/netfilter/nf_flow_table_ip.c
Hunk #5 succeeded at 748 (offset -4 lines).
Hunk #6 succeeded at 808 (offset -4 lines).
Hunk #7 succeeded at 848 (offset -4 lines).
Hunk #8 succeeded at 1000 (offset -4 lines).
Hunk #9 succeeded at 1030 (offset -4 lines).
Hunk #10 succeeded at 1403 (offset -8 lines).
Hunk #11 succeeded at 1435 (offset -8 lines).
patching file net/netfilter/nf_flow_table_inet.c
patching file net/netfilter/nf_flow_table_offload.c
Hunk #1 succeeded at 308 (offset -2 lines).
Hunk #2 succeeded at 364 (offset -2 lines).
Hunk #3 succeeded at 796 with fuzz 2 (offset -2 lines).
Hunk #4 FAILED at 1296.
Hunk #5 FAILED at 1351.
Hunk #6 succeeded at 1651 (offset -268 lines).
2 out of 6 hunks FAILED -- saving rejects to file net/netfilter/nf_flow_table_offload.c.rej

