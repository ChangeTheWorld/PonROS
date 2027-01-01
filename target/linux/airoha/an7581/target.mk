ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x8a080000
DRIVER_SYMBOLS := en7581_clk_hw_init airoha_pinctrl_probe airoha_probe airoha_pcs_probe \
                  mtk_pcie_probe mtk_nfc_probe airoha_xpon_probe airoha_npu_probe \
                  mt7915_pci_probe ros_flow_init ubi_init ubifs_init \
                  airoha_wdt_probe routeros_group_init mpls_init passthr_init limit_mt_init \
                  pcq_qdisc_ops tls_mt_reg
PLATFORM_BUILTINS := WATCHDOG_SYSFS CRYPTO_GCM CRYPTO_LIB_GF128HASH CRYPTO_CTR CRYPTO_SEQIV \
                   CRYPTO_AUTHENC CRYPTO_ECHAINIV CRYPTO_CHACHA20 CRYPTO_LIB_POLY1305 \
                   CRYPTO_CHACHA20POLY1305 CRYPTO_SHA1 CRYPTO_SHA256 CRYPTO_SHA512 \
                   CRYPTO_MD5 CRYPTO_DES CRYPTO_HMAC CRYPTO_NULL \
                   NETFILTER_XT_MATCH_LENGTH NETFILTER_XT_MATCH_DSCP BRIDGE_EBT_T_NAT \
                   NF_NAT_PPTP MPLS_ROUTING MPLS_IPTUNNEL IPV6_GRE IPV6_SIT XFRM_INTERFACE \
                   NET_SCH_RED NET_SCH_CODEL NET_SCH_NETEM FUSE_FS OVERLAY_FS USB_NET_CDC_MBIM \
                   NET_AIROHA NET_AIROHA_NPU NET_AIROHA_SOC_WED NET_AIROHA_FLOW_STATS \
                   ROS_FLOW_OFFLOAD MT7915E AIROHA_XPON AIROHA_EN7572 AIROHA_PAGED_BOSA \
                   MTD_UBI MTD_UBI_NVMEM UBIFS_FS MTD_SPI_NAND MTD_NAND_MTK
PLATFORM_DISABLED := CFG80211_REQUIRE_SIGNED_REGDB
PPE_ARGS := ros_ppe=1 nf_conntrack.acct=1 mt7915e.wed_enable=1 mt7915e.npu_enable=1 ros_ppe_l2=1
FIT_BOOTARGS := $(PPE_ARGS)
UBI_NODE ?= /soc/nand-controller@1fa11000/nand@0/partitions/partition@20000
RAMBOOT_RO_NODES = $(UBI_NODE)
