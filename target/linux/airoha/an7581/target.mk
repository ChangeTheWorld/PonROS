ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x8a080000
DRIVER_SYMBOLS := en7581_clk_hw_init airoha_pinctrl_probe airoha_probe airoha_pcs_probe \
                  mtk_pcie_probe mtk_nfc_probe airoha_xpon_probe airoha_npu_probe \
                  mt7915_pci_probe ros_flow_init ubi_init ubifs_init
