ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x8a080000
DRIVER_SYMBOLS := en7523_clk_probe en7581_clk_hw_init airoha_pinctrl_probe \
                  airoha_probe airoha_pcs_probe mt7531_probe mtk_tag_rcv gpy_driver mt7531_phy \
                  airoha_pcie_phy_probe mtk_pcie_probe mtk_ecc_probe mtk_nfc_probe \
                  airoha_usb_phy_probe xhci_mtk_probe gpio_led_probe routeros_group_init
