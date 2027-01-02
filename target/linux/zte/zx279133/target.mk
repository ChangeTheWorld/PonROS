ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x80200000
BOOTARGS_PROPERTIES := bootargs zxic,bootargs
FIT_BOOTARGS := ros_ppe=1 nf_conntrack.acct=1
PLATFORM_BUILTINS := ARCH_ZX279133 COMMON_CLK_ZX279133 PINCTRL_ZX279133 GPIO_ZX279133 \
                     SERIAL_AMBA_PL011_CONSOLE ZX279133_WATCHDOG SENSORS_ZX279133_PVT \
                     NVMEM_ZX279133_EFUSE NVMEM_LAYOUT_ZTE_TAGS I2C_ZX279133 I2C_GPIO \
                     SPI_ZX279133_SFC SPI_ZX279133_SSP MTD_OF_PARTS MTD_SPI_NAND \
                     MTD_UBI MTD_UBI_BLOCK UBIFS_FS SQUASHFS SQUASHFS_XZ JFFS2_FS \
                     PCIE_ZX279133 USB_XHCI_PLATFORM PHY_ZX279133_UNI_SERDES \
                     PHY_ZX279133_PON_SERDES MDIO_ZX279133 PCS_XPCS_PLATFORM \
                     REALTEK_PHY MFD_ZX279201 ZX279133_GE_PHY DEBUG_FS FW_LOADER \
                     ZTE_ZX279133_ETH ZTE_ZX279133_DIRECT_GE ZTE_ZX279133_PON \
                     ZTE_ZX279133_FNOFFLOAD NF_FLOW_TABLE_INET ROS_FLOW_OFFLOAD \
                     ATH12K ATH12K_ZTE_WOE MT7915E MT7915_ZTE_WOE
PLATFORM_DISABLED := MTD_CMDLINE_PARTS MTD_PARTITIONED_MASTER
DRIVER_SYMBOLS := zx279133_topcrm_clk_probe zx279133_clk_probe zx279133_pinctrl_probe \
                  zx279133_gpio_probe pl011_probe zx279133_wdt_probe zx279133_pvt_probe \
                  zx279133_efuse_probe zte_tags_probe zx279133_i2c_probe i2c_gpio_probe \
                  zx_sfc_probe zx_ssp_probe spinand_probe ubi_init ubiblock_init ubifs_init \
                  init_squashfs_fs zx279133_pcie_probe zx279133_msi_probe zx279133_usb_init \
                  zx279133_uni_serdes_probe zx279133_pon_serdes_probe zx279133_mdio_probe \
                  xpcs_plat_probe rtl8221b_match_phy_device rtl822x_c45_config_aneg zx201_probe \
                  zx279133_ge_config_init zx279133_eth_probe zx279133_ge_probe zx279133_pon_probe \
                  zx279133_woe_probe zx279133_qca_woe_init zte_woe_register_wifi_ops \
                  zte_nppt_woe_setup_ft zx279133_flow_block_cb zx279133_fast_stats_read \
                  zx279133_fnoffload_init ros_nppt_flowtable ros_flow_init \
                  ath12k_woe_pool_init ath12k_woe_rx_prepare ath12k_woe_tx_complete \
                  ath12k_wifi7_net_setup_tc mt7915_zte_woe_init mt7915_zte_woe_attach_queues

.PHONY: zte-firmware
zte-firmware:
	python3 "$(BOARD_DIR)/$(SUBTARGET)/firmware.py" "$(DL_DIR)/zte" "$(BUILD_DIR)/firmware"

initramfs.cpio.xz: zte-firmware
initramfs.cpio.xz: export ZTE_FIRMWARE_PAYLOAD = $(BUILD_DIR)/firmware
