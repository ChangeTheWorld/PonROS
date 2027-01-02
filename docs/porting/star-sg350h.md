# STAR SG350H（锐捷 SG350H / ZX279133）PonROS 移植调研

状态：**实验性 RAMBoot 构建目标已接入并通过 CI 构建；尚未实机启动验证，暂不可视为可用的 RouterOS 移植**

本文记录从 [`fxfall/ZWRT`](https://github.com/fxfall/ZWRT) 的 SG350H 实现中提取的硬件与软件事实，以及 PonROS 移植到该平台需要跨越的工作。目标机型为 STAR SG350H，兼容 SG351 / SG350 v1.1。

> **2027-01-02 补充**：调研中发现 [`OpenONU/OpenONU`](https://github.com/OpenONU/OpenONU) 已经把 ZWRT 的 ZTE 支持前移到 **Linux 7.4**，并直接包含 SG350H（`star_sg350h`）profile、SG350H DTS 和 `target/linux/zte/patches-7.4`。它仍是一个 OpenWrt 固件项目而不是 RouterOS 内核，但比从 ZWRT 的 Linux 7.3 补丁起手更接近 `kernel-onutik` 的 7.4 基线。后续内核工作应优先评估 OpenONU 的 ZTE 7.4 补丁栈（见第 4 节路线 A′），而不是先做 7.3→7.4 的机械前移。
>
> **2027-01-02 实现进度**：`port/star-sg350h` 已新增实验性 `target/linux/zte`（`zx279133` / `star_sg350h`），可从 `Enceka/kernel-onutik` + OpenONU ZTE 7.4 补丁构建 `ramboot.itb`。该产物**尚未在实机启动**，网络/PON 与持久化仍未对接；详见第 9 节。

## 1. 目标硬件

以下信息来自 ZWRT 的 [`docs/flashing/ttl-flash-sg350h.md`](https://github.com/fxfall/ZWRT/blob/master/docs/flashing/ttl-flash-sg350h.md) 和 [`zx279133-star-sg350h.dts`](https://github.com/fxfall/ZWRT/blob/master/target/linux/zte/files/arch/arm64/boot/dts/zte/zx279133-star-sg350h.dts)。

| 项目 | SG350H |
| --- | --- |
| SoC | ZTE ZX279133，2× ARM Cortex-A53，ARM64 |
| 内存 | 512 MiB DDR |
| 闪存 | 256 MiB NAND，支持并行 NAND / SPI-NAND 两种启动模式 |
| 光口 | 10G XG-PON / 10G-EPON，BOSA 光模块，校准数据在 `GN25L95_datas` |
| 2.5G 口 | 1× 2.5G，外部 GPY211C，挂在 MDIO1，地址 `0x7` |
| 千兆口 | 3× 1G，内部 SMAC1..3，MDIO0 地址 `0xb/0xc/0xd` |
| USB | 2 路 USB，对应 LED `usb1` / `usb2` |
| 无线 | 无 Wi-Fi |
| 串口 | UART0，115200 8N1 |

板级 GPIO：

- PON 激光器 `txp-gpios = <&gpio0 9 GPIO_ACTIVE_LOW>`；
- PON 接收 LOS/`opsd-gpios = <&gpio2 1 GPIO_ACTIVE_LOW>`；
- 前面板 LED：power `gpio0 13`、pon `gpio3 15`、los `gpio2 2`、net `gpio1 8`、usb1 `gpio2 3`、usb2 `gpio2 6`，均为低有效；
- reset 按键 `gpio0 0`；
- 光模块管理 I2C 为 `i2c-gpio`，SCL/SDA 在 `gpio0 7/8`。

## 2. ZWRT 的 SG350H 实现概况

ZWRT 是基于 ImmortalWrt `openwrt-25.12` 的固件项目，当前主线使用 **Linux 7.3.10**。其 ZTE 支持不是一个小型设备树适配，而是一整套平台支持：

1. `target/linux/zte/patches-7.3/` 下约 **66 个 Linux 7.3 内核补丁**，覆盖 clk、pinctrl、GPIO、pwm、watchdog、SPI/SFC、并行 NAND/Denali、MTD 拼接、PCIe、MDIO、XPCS/SerDes、I2C、USB、加密、LED、netfilter flowtable 等。
2. `package/kernel/nnp/` 下的统一 ZTE NNP 内核驱动（`kmd-nnp`，当前 v3.1.0）及其微码固件，负责 NPPT 交换/路由、PON、硬件卸载等。该驱动依赖 OpenWrt nftables/flowtable 用户态与 UBI 布局。
3. `package/zte/zte-pon-tools/` 下的 `zte-pond`、`zte-ponctl`、`zte-pon-calibrate`，通过 `/dev/zte-pon` 与内核交互；这是 ZTE 自己的 PON 用户态，不是 PonROS 的 `airoha-pond`。
4. SG350H 使用 `star_sg350h` profile，定义在 `target/linux/zte/image/pon-onus.mk`；它继承 `Device/zte-xgpon-onu-zxboot-ubi`。

### 原厂引导与分区

原厂 U-Boot 的 `bootdelay=1`，无需修改环境变量：

```text
tftpboot 0x88000000 <fit-file>
bootm 0x88000000
```

原厂 `zxboot` 使用 `kernel1` 槽：

| 分区 | 偏移 | 大小 | 说明 |
| --- | ---: | ---: | --- |
| `boot` | `0x00000000` | 2 MiB | 原厂 U-Boot，只读 |
| `ubiconcat0` | `0x00200000` | 32 MiB | 回收原厂 `kernel0`，并入共享 UBI |
| `kernel1` | `0x02200000` | 32 MiB | 纯 FIT 内核槽，`conf@00080002` |
| `others` | `0x04200000` | 6 MiB | 原厂扩展参数，只读 |
| `parameter tags` | `0x04800000` | 4 MiB | MAC/SN/LOID 等出厂参数，只读 |
| `ubiconcat1` | `0x04c00000` | 179 MiB | 原厂 usercfg/middleware/wlan/... 合并的第二个 UBI 段 |
| `GN25L95_datas` | `0x0ff00000` | 1 MiB | 光模块校准表，只读 |

`ubiconcat0 + ubiconcat1` 通过 `mtd-concat` 合成一个 211 MiB 的 `ubi` 分区。并行 NAND 与 SPI-NAND 使用两套选择节点，由启动模式寄存器自动匹配。

注意：**不要把上述偏移直接用于新板或不同运营商版本**。必须以 `cat /proc/mtd`、原厂 U-Boot `printenv`/`iminfo` 和实机备份为准；ZWRT 文档也强调不同机型/批次不可照搬。

## 3. 为什么不能直接给 PonROS 加一个设备树

PonROS 当前默认分支的核心是一个针对 **Airoha AN7581** 定制的 Linux 7.4 内核和构建系统，而 SG350H 是 **ZTE ZX279133**。至少存在以下四层差异。

### 3.1 内核平台支持不同

PonROS 使用的 `Enceka/kernel-onutik`（原 `kernel-an758x`）没有 ZX279133 支持。ZWRT 的 ZTE 平台支持是针对 Linux 7.3 的 66 个补丁。两者不能通过“换一个 DTS”合并。

### 3.2 RouterOS 内核兼容层必须重建

RouterOS ARM64 用户态依赖自定义内核接口，而不是只看 ARM64 用户态 ABI。`kernel-onutik` 的 RouterOS 适配包含约 100 个提交，涉及：

- `/dev` 兼容设备与 logring/ticker/jiffies/rb/panics 等；
- RouterOS 私有 netlink、packet hook、util ioctl、设备 ID/L2 MTU 表示；
- 桥、VLAN、VXLAN、bridge、nexthop、fib、邻居表等路径的 RouterOS 语义转换；
- legacy xtables/nftables 兼容和链接计数、conntrack/flow offload 行为；
- PPP/PPPoE、WireGuard、Wi-Fi cfg80211/nl80211 等特定控制接口；
- `ROUTEROS` 符号命名空间和模块导出。

这些改动并未出现在 ZWRT 中。要在 ZX279133 内核上运行 RouterOS，需要把兼容层移植到 ZTE 内核，或者反过来把 ZTE 支持移植到 `kernel-onutik`。目前两条路都还没有完成。

对 ZWRT 66 个 `patches-7.3` 补丁和 `kernel-onutik` 104 个 RouterOS 相关提交做文件级交叉分析（2027-01-02，ZWRT `88db977a6ad0`）后可见：ZTE 补丁触碰 209 个文件，RouterOS 兼容提交触碰 200 个文件，其中 **21 个文件重叠**。重叠集中在：

- `net/netfilter/nf_flow_table_{inet,ip,offload}.c`、`nf_conntrack_{core,netlink}.c`、`include/net/netfilter/*`；
- `net/bridge/br_fdb.c`、`include/linux/if_bridge.h`；
- `net/dsa/user.c`、`include/linux/netdevice.h`、`include/linux/skbuff.h`；
- `net/ipv4/ip_gre.c`、`net/ipv6/{ip6_gre,ip6_tunnel,sit}.c`；
- `drivers/leds/{Kconfig,Makefile}`、`drivers/net/wireguard/device.c`。

这意味着两条补丁栈不能机械拼接，必须在这些文件上做语义合并；尤其是 NNP 的 flowtable 卸载与 RouterOS 的 conntrack/flow offload 兼容路径会直接相互影响。

### 3.3 构建系统写死了 Airoha

PonROS 的 `include/kernel.mk`、`include/fit.mk` 和 `target/linux/airoha/*` 假设：

- `qemu_ros_defconfig` + `an7581_ros.config` 的内核配置；
- `arch/arm64/boot/dts/airoha/<device>.dtb` 的设备树路径；
- `AN7581_BUILTINS`、Airoha Ethernet/PPE/WED/NPU 内建驱动；
- FIT 设备树节点 `/soc/nand-controller@1fa11000/...`；
- 启动参数 `ros_ppe=1`、`mt7915e.wed_enable=1` 等；
- Airoha XPON/BOSA 的 PON 用户态和 `ro` 脚本；
- 板级校验脚本 `scripts/check_dtb.py` 中的 AN7581 拓扑写死检查。

这不是不能改，但必须先把内核源、配置、DTB 目录、启动参数、UBI 节点、镜像格式和构建校验抽象出来。

### 3.4 PON/用户态不兼容

SG350H 使用 ZWRT 的 `kmod-nnp` + `zte-pond`/`/dev/zte-pon`，PonROS 使用 Airoha `airoha-pond` + `pon1` netdev + Airoha PON 驱动。二者接口、校准格式、协议栈和处理流程都不同。即使内核能启动，RouterOS 也还需要一个可用的 `pon1` 网络设备以及能配置它、维持 OMCI/OAM 注册的用户态。

## 4. 可行的移植路线

### 路线 A（建议）：先在 ZWRT 的 ZTE 内核上建立 RouterOS 兼容层

1. 以 ZWRT 的 Linux 7.3.10 + `target/linux/zte` 补丁为基础，得到验证过 SG350H 外设的树；
2. 将 `kernel-onutik` 的 RouterOS 兼容提交按依赖顺序 rebase 到这棵树上；
3. 先在最小配置下让 RouterOS 用户态能启动、串口输出、取得 shell；再逐步补 netdev、PPE/流表、PON；
4. 内核可作为独立仓库或 patch series 维护，PonROS 只负责启动壳、RouterOS 根文件系统、持久化和服务集成。

优点：最大复用 ZWRT 已实测的 ZX279133 驱动和 PON 支持。缺点：需要处理大量 netfilter/flowtable/rtnetlink 冲突，兼容层与 NNP 都改同一片网络核心。

### 路线 B：把 ZTE 支持 forward-port 到 Linux 7.4 + RouterOS compat

把 ZWRT 的 66 个 ZTE 补丁移植到 `kernel-onutik`。这样可保留 PonROS 现有的 RouterOS 兼容层，但 ZTE 补丁是围绕 7.3 的，且 NNP 与 RouterOS 在 flowtable 上存在直接冲突，风险和工作量可能更大。

### 路线 A′（优先评估）：用 OpenONU 的 Linux 7.4 ZTE 补丁栈作为基座

[`OpenONU/OpenONU`](https://github.com/OpenONU/OpenONU) 的 `target/linux/zte` 使用 `KERNEL_PATCHVER:=7.4`，包含约 90 个 ZTE 7.4 补丁；其 `target/linux/zte/files/arch/arm64/boot/dts/zte/zx279133-star-sg350h.dts` 存在，`target/linux/zte/image/pon-onus.mk` 也包含 `star_sg350h` profile。其 README 说明该栈由 ZWRT 移植到 Linux 7.4-rc6。

优势：

- 省去把 ZTE 驱动从 7.3 前移到 7.4 的大量工作；
- 与 `kernel-onutik` 同为 Linux 7.4，RouterOS 兼容提交的 API 漂移更小；
- 已包含 SG350H DTS、90 个 ZTE 平台补丁和 NNP/PON 的 7.4 版本线索。

仍需完成：

- OpenONU 是 OpenWrt 项目，未发现 `ROUTEROS_COMPAT`、`ros_ppe`、`ros-name` 等 RouterOS 兼容/命名代码；RouterOS 的 `/dev`、netlink、netfilter/flow offload 兼容层必须从 `kernel-onutik` 合入；
- OpenONU 的 NNP/PON 驱动与用户态仍是 OpenWrt/nftables 体系，需要为 RouterOS 暴露 `pon1` 等标准 netdevice 或改造用户态；
- RouterOS 兼容层和 OpenONU ZTE 补丁仍会在 flowtable/conntrack/DSA/隧道等 7.4 共有文件上产生冲突。

因此路线 A′ 只是把风险从“内核版本前移”降为“同版本两套补丁栈的语义合并”，不能绕过内核仓库工作。

OpenONU 参考快照（本次核对）：`OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a`：

- [`target/linux/zte/Makefile`](https://github.com/OpenONU/OpenONU/blob/aef5fc5599e4bac2e1719e279bd0cce956f18c8a/target/linux/zte/Makefile)（`KERNEL_PATCHVER:=7.4`）
- [`target/linux/zte/image/pon-onus.mk`](https://github.com/OpenONU/OpenONU/blob/aef5fc5599e4bac2e1719e279bd0cce956f18c8a/target/linux/zte/image/pon-onus.mk)（`star_sg350h`）
- [`zx279133-star-sg350h.dts`](https://github.com/OpenONU/OpenONU/blob/aef5fc5599e4bac2e1719e279bd0cce956f18c8a/target/linux/zte/files/arch/arm64/boot/dts/zte/zx279133-star-sg350h.dts)
- [`target/linux/zte/patches-7.4`](https://github.com/OpenONU/OpenONU/tree/aef5fc5599e4bac2e1719e279bd0cce956f18c8a/target/linux/zte/patches-7.4)

### 路线 C：只做 RAMBoot 验证（不持久化）

如果路线 A 的内核可以启动，可先用原厂 U-Boot TFTP 加载一个包含 PonROS 内核、initramfs 和 SG350H DTB 的 FIT。当前 `zxboot` 的 TFTP 启动方式与 PonROS 的 RAMBoot 思路一致，但 RouterOS 能启动的前提仍然是路线 A 的内核兼容层。此路线不写闪存，适合第一阶段验证。

## 5. 建议的分阶段实施

### 阶段 0：采集实机事实

- 通过串口/原厂 shell 保存完整启动日志；
- 保存 `printenv`、`iminfo`、`cat /proc/mtd`、`ubinfo -a`、`dmesg`；
- 备份 `boot`、`others`、`parameter tags`、`GN25L95_datas`；
- 确认实物是并行 NAND 还是 SPI-NAND，是否与 ZWRT 的 SG350H DTS 一致。

### 阶段 1：内核兼容性（当前阻塞项）

- 在内核侧建立 `ZX279133 + RouterOS compat` 分支；
- 先只验证串口、内存、定时器、中断、时钟、看门狗；
- 再验证 RouterOS 用户态能启动（哪怕还没有网口）；
- 把每次编译结果和启动日志存入移植分支的文档。

### 阶段 2：PonROS 构建与 RAMBoot

- 泛化 `include/kernel.mk`、`include/fit.mk`：每个 target 指定内核源/配置 overlay/DTB 路径/内建项/启动参数；
- 增加 `target/linux/zte`（`zx279133`），导入 SG350H DTS 和板级 profile；
- 使用 PonROS 现有 initramfs + RouterOS NPK 生成 FIT；
- 通过 TFTP 加载，验证不写闪存。

### 阶段 3：网络与 PON

- 验证 NPPT 以太网：2.5G GPY211C + 3×1G；
- 决定 PON 方案：为 RouterOS 提供 `pon1` netdev，适配 ZTE PON 驱动，或把 RouterOS 的 PON 用户态改接 `/dev/zte-pon`；
- 实现 `rc.local` 的服务启动、PON 校准读取和 OMCI/OAM 认证；
- 只有网络稳定后才考虑持久化。

### 阶段 4：持久化与升级

- 适配 `zxboot` 的 `kernel1` 纯 FIT 槽（`conf@00080002`，必要时 `0x99999999` 包装）；
- 使用 211 MiB 拼接 UBI 作为 `rootfs_data` 存储；
- 验证 RAMBoot 不会写 UBI、sysupgrade 保留/清空配置均符合预期。

## 6. 对 PonROS 代码的具体影响

未来实现至少要触及：

- `include/target.mk`：注册 ZTE target；
- `include/kernel.mk`：内核版本、defconfig、配置 overlay、DTB 目录、内建驱动不再是 Airoha 写死；
- `include/fit.mk`：启动参数和 UBI 节点按 target 配置，ZTE 的 `zxboot` FIT 规则独立；
- `include/image.mk`：`PON_DIR` / `WIFI_DIR` / `WEBUI_DIR` 变为可选，ZTE 不构建 Airoha PON 用户态；
- `target/linux/zte/`：`zx279133` 配置、DTS、板级 profile、兼容性脚本；
- `scripts/check_dtb.py`：当前硬编码了 AN7581 的 compatible、PHY、PON、NVMEM、USB、UBI 拓扑，不能直接用于 ZTE；
- `ros/files/rc.local`：需要 ZTE 服务启动逻辑；
- 文档：刷机、恢复、已知限制、实机测试记录。

为支持非 Airoha 平台，`port/star-sg350h` 分支已先把以下 target 级变量引入 `include/kernel.mk` 和 `include/fit.mk`（Airoha 默认值保持不变）：

| 变量 | 默认值 | 用途 |
| --- | --- | --- |
| `KERNEL_PLATFORM` | Airoha 自动为 `airoha`，其他为 `generic` | 控制 Airoha 专属校验/内建驱动是否启用 |
| `KERNEL_DEFCONFIG` | `qemu_ros_defconfig` | 内核 defconfig 名 |
| `KERNEL_CONFIG_TARGETS` | Airoha 为 `an7581_ros.config` | 额外的内核配置片段/目标 |
| `KERNEL_RELEASE` | `7.4.0` | 校验 `include/config/kernel.release` |
| `KERNEL_MAKE_TARGETS` | `Image modules` | 传给内核 `make` 的构建目标（ZTE 为 `Image`） |
| `KERNEL_PREPARE_SCRIPT` | 空 | 内核编译前的自定义准备脚本（ZTE 用于应用 OpenONU 补丁栈） |
| `KERNEL_DTB_DIR` | `arch/arm64/boot/dts/$(BOARD)` | DTB 输出目录 |
| `KERNEL_ALL_BUILTIN` | Airoha 为 `1` | 是否强制没有 `=m` 模块并检查 `nf_conntrack/nf_nat` helper |
| `KERNEL_DTB_CHECK` | Airoha 为 `1` | 是否运行 Airoha 专用 `scripts/check_dtb.py` |
| `KERNEL_DRIVER_SYMBOLS` | `DRIVER_SYMBOLS` | 需要出现在 `System.map` 的符号 |
| `KERNEL_BUILTINS` | 空 | 目标平台额外要求内建的配置项 |
| `FIT_BOOTARGS` | Airoha `ros_ppe...` 参数 | 追加到 FIT `/chosen/bootargs` 的平台参数 |
| `KERNEL_IMAGE_LIMIT` | `0x1000000` | `check_fit.py` 允许的最大未压缩 Image 字节数（ZTE 为 `0x1f80000`） |
| `RAMBOOT_UBI_READONLY` | `1` | 是否在 ramboot DTB 中把 UBI 节点标为只读 |

ZTE 目标将来可以通过设置自己的 `KERNEL_PLATFORM := zte`、defconfig、DTB 目录和 `FIT_BOOTARGS` 接入；`UBI_NODE`、`KERNEL_DTB_CHECK` 等需要针对 `zx279133` 的布局另行实现，不能直接复用 AN7581 的值。

## 7. 当前结论

截至调研时，**PonROS 不能在 SG350H 上启动**，原因不是缺少一个设备树，而是缺少：

1. 可用的 ZX279133 Linux 内核；
2. 该内核上的 RouterOS 兼容层；
3. 与该内核对接的 RouterOS 网络/PON 设备接口；
4. ZTE 平台的 PonROS 构建和启动配置。

ZWRT 提供了第 1 项和大量板级事实，但没有提供 2、3、4。本调研文档和 `port/star-sg350h` 分支将作为后续内核工作的基线，而不是可刷写的移植版本。

## 8. 参考资料

- [ZWRT 仓库](https://github.com/fxfall/ZWRT)
- [SG350H TTL 刷机文档](https://github.com/fxfall/ZWRT/blob/master/docs/flashing/ttl-flash-sg350h.md)
- [SG350H 设备树](https://github.com/fxfall/ZWRT/blob/master/target/linux/zte/files/arch/arm64/boot/dts/zte/zx279133-star-sg350h.dts)
- [ZX279133 XG-PON ONU 公共设备树](https://github.com/fxfall/ZWRT/blob/master/target/linux/zte/files/arch/arm64/boot/dts/zte/zx279133-xgpon-onu.dtsi)
- [ZTE target Makefile](https://github.com/fxfall/ZWRT/blob/master/target/linux/zte/Makefile)
- [PON ONU profile 定义](https://github.com/fxfall/ZWRT/blob/master/target/linux/zte/image/pon-onus.mk)
- [NNP 驱动](https://github.com/fxfall/ZWRT/tree/master/package/kernel/nnp)
- [ZTE PON 用户态](https://github.com/fxfall/ZWRT/tree/master/package/zte/zte-pon-tools)
- [PonROS](https://github.com/Enceka/PonROS)
- [kernel-onutik](https://github.com/Enceka/kernel-onutik)

## 9. 当前实现进度（2027-01-02）

`port/star-sg350h` 分支已实现实验性 RAMBoot 构建目标：

- `target/linux/zte/Makefile` 固定 `Enceka/kernel-onutik@6a8d1f0938d8a59763836833ca5e4c9eda288af7`；
- `target/linux/zte/prepare-kernel.sh` 拉取 `OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a`，复制 `zx279133-star-sg350h.dts` 等板级文件与 `zx279133-npu.bin` 固件，并且只应用 dry-run 与正式应用均成功的 ZTE 7.4 补丁；
- 探测结果：89 个 OpenONU ZTE 7.4 补丁中 54 个可完整应用，35 个需要人工语义合并（NAND/MTD/UBI、RTL8221B、flowtable/NPU 及部分后期板级功能）。详见 `docs/porting/zte-kernel-probe.md` 和 `docs/porting/zte-kernel-build-probe.md`；
- 生成的 `zx279133_ros_defconfig` 合并了 RouterOS 兼容配置（`CONFIG_ROUTEROS_COMPAT=y`、`CONFIG_PPP=y`、`CONFIG_PPPOE=y`、`CONFIG_WIREGUARD=y`）与 ZTE 7.4 平台配置；当前禁用未使用的 `CONFIG_REALTEK_PHY`；
- 构建入口：`make CONFIG=configs/star_sg350h.config`（Firmware CI 的 `star_sg350h` 矩阵任务）；产物为 `bin/targets/zte/zx279133/ponros-7.25.3-zte-zx279133-star_sg350h-ramboot.itb`，同时生成 ABI 日志与 `sha256sums`；
- 已验证的构建参数：`LOADADDR/ENTRY=0x80200000`、`FIT_BOOTARGS=console=ttyAMA0,115200`，构建出的内核 Image 为 23,990,784 字节，DTB 为 23,801 字节；仅生成 `ramboot.itb`，未启用 `sysupgrade.itb`。

**尚未完成 / 未验证**：

1. 尚未在 SG350H 实机上通过串口/TFTP 启动，没有启动日志；原厂 U-Boot 是否接受该 FIT（`tftpboot 0x88000000` + `bootm 0x88000000`）仍需实测。
2. 35 个被跳过的补丁以及 ZTE NNP/PON 驱动与 RouterOS 的对接尚未完成；RouterOS 不会仅凭当前内核自动出现 ZTE 端口。
3. `zte-pond` / `/dev/zte-pon` 与 OMCI/OAM 适配、PON 校准读取尚未完成。
4. `zxboot` 的 `kernel1` FIT 槽 / `ubiconcat0+ubiconcat1` 持久化与 sysupgrade 尚未实现。
5. 除串口、内存、时钟、中断等基础部分外，2.5G GPY211C、3×1G、USB、LED 等外设尚未实机验证。
