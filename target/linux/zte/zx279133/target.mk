ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x80200000
BOOTARGS_PROPERTIES := bootargs zxic,bootargs
PLATFORM_BUILTINS := ARCH_ZX279133 COMMON_CLK_ZX279133 PINCTRL_ZX279133 GPIO_ZX279133 \
                     SERIAL_AMBA_PL011_CONSOLE ZX279133_WATCHDOG SENSORS_ZX279133_PVT \
                     NVMEM_ZX279133_EFUSE NVMEM_LAYOUT_ZTE_TAGS I2C_ZX279133 I2C_GPIO \
                     SPI_ZX279133_SFC SPI_ZX279133_SSP MTD_OF_PARTS MTD_SPI_NAND \
                     MTD_UBI MTD_UBI_BLOCK UBIFS_FS SQUASHFS SQUASHFS_XZ JFFS2_FS \
                     PCIE_ZX279133 USB_XHCI_PLATFORM PHY_ZX279133_UNI_SERDES \
                     PHY_ZX279133_PON_SERDES MDIO_ZX279133 PCS_XPCS_PLATFORM \
                     REALTEK_PHY MFD_ZX279201
PLATFORM_DISABLED := MTD_CMDLINE_PARTS MTD_PARTITIONED_MASTER
DRIVER_SYMBOLS := zx279133_topcrm_clk_probe zx279133_clk_probe zx279133_pinctrl_probe \
                  zx279133_gpio_probe pl011_probe zx279133_wdt_probe zx279133_pvt_probe \
                  zx279133_efuse_probe zte_tags_probe zx279133_i2c_probe i2c_gpio_probe \
                  zx_sfc_probe zx_ssp_probe spinand_probe ubi_init ubiblock_init ubifs_init \
                  init_squashfs_fs zx279133_pcie_probe zx279133_msi_probe zx279133_usb_init \
                  zx279133_uni_serdes_probe zx279133_pon_serdes_probe zx279133_mdio_probe \
                  xpcs_plat_probe rtl8221b_match_phy_device zx201_probe
