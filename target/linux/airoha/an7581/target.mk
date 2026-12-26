ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x8a000000
DRIVER_SYMBOLS := en7523_clk_probe en7581_clk_hw_init airoha_pinctrl_probe \
                  airoha_probe airoha_pcs_probe mt7531_probe mtk_tag_rcv gpy_driver mt7531_phy
