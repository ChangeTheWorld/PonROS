# ONUTik

仓库：https://github.com/Enceka/ONUTik  ·  内核：https://github.com/Enceka/kernel-onutik

[English](README.md) | **简体中文**

ONUTik 将 **主线 Linux 7.4 内核** 与 **MikroTik RouterOS 7.25.3 (ARM64)** 结合，面向 **Airoha AN7581** 光猫/Wi-Fi 6 一体机（及 QEMU ARM64）构建单文件 RAMBoot 与 UBI/UBIFS 持久化 FIT 固件。

- **默认分支 — `ros/7.4-mainline`**：主线 Linux 7.4 内核（`Enceka/kernel-onutik@ros/7.4-mainline`），全内建 AN7581 PON/Wi-Fi/PPE/WED/NPU 驱动与完整硬件卸载。
- **旧版归档 — `ros/5.6.3`**：原 Linux 5.6.3 内核分支（`Enceka/kernel-onutik@ros/5.6.3`）。

---

## 核心特性与官方 RouterOS 区别

| 维度 | 官方 RouterOS 7.x (ARM64) | ONUTik (`ros/7.4-mainline`) |
| --- | --- | --- |
| **Linux 内核** | 厂商魔改 Linux 5.6.3 | **主线 Linux 7.4** + `CONFIG_ROUTEROS_COMPAT` 用户态兼容层 |
| **硬件平台** | MikroTik RouterBOARD / CHR | **Airoha AN7581** 光猫网关（4 款机型：GPY211 / EN8811H 2.5G、MT7530 千兆、PNAND / SPI-NAND）+ QEMU virt |
| **PON 光口支持** | 无 AN7581 XPON 支持 | 原生 **GPON / XG-PON / XGS-PON / EPON**（`airoha-xpon`、`EN7572` / `paged-bosa`、OMCI/OAM、`ponctl`、`airoha-pond`） |
| **全路径硬件卸载** | 非官方 SoC 仅能软件转发 / FastTrack | **AN7581 双 PPE + 98K NPU + WED + L2/L3 卸载**：覆盖路由 IPv4/IPv6（含 PPPoE/VLAN/PON）、有线内网、有线↔无线、纯无线同频/跨频（`5G↔5G` 与 `2.4G↔5G`）硬件加速，CPU 占用 <5%，并完整保留 RouterOS 连接跟踪与实时速率/流量统计 |
| **Wi-Fi 6 (MT7916)** | 无 AN7581 NPU/WED 驱动 | 内建 **MT7916 DBDC**（`2.4G + 5G 160 MHz`，`mt76`/`mt7915e`）接入原版 `/interface/wifi`，搭配加固 98K NPU 固件（TDMA 长度下溢保护、双核管线序、硬件锁 10 并发入队串行化）与 WED TX/SER 恢复 |
| **Web 管理面板** | 原版 WebFig | 原版 WebFig 顶栏内嵌 **ONUTik Cockpit**：**NPU Offload**（PPE/WED 实时路径监控）、**PON**（光模块/OMCI/VLAN 管理）、**Firmware**（UBI 持久化与保留配置在线 OTA 升级） |
| **引导与存储** | RouterBOOT / CHR 磁盘 | 单文件 FIT：不写闪存的 `ramboot.itb` 与持久化 UBI/UBIFS `sysupgrade.itb`（兼容 PonWrt 分区布局） |

---

## 支持机型

| TARGET | PROFILE | 硬件规格 | 状态 | 产物 |
| --- | --- | --- | --- | --- |
| `airoha/an7581` | `fiberhome_hg5585f-ct` | HG5585F-CT — GPY211 2.5G + 3×GE + MT7916 Wi-Fi 6 + PON（PNAND） | 已测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `fiberhome_hg5585f-cu` | HG5585F-CU — 4×GE + MT7916 Wi-Fi 6 + PON（PNAND） | 未经测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `h3c_hm2004-du` | HM2004-DU — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON（SPI-NAND） | 已测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `znxt_zn515xg-d` | ZN515XG-D — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON（SPI-NAND） | 未经测试 | `ramboot.itb`, `sysupgrade.itb` |
| `armsr/generic` | `qemu_virt` | QEMU ARM64 virt（PCI 与 MMIO 冒烟验证） | 已测试（CI） | `kernel.bin`, `initramfs.cpio.xz` |

日常配置指南（PON 拨号与 VLAN、IPv6 与 PPE 硬件卸载、NAT1 / Full-Cone、纯无线硬件卸载）见 [ONUTik 实用配置手册](docs/manual/README.md)。

---

## Linux 构建

适用于 Ubuntu 24.04（`x86_64` 与原生 `arm64` 主机均可生成 `arm64` 镜像）：

```sh
sudo apt-get update
sudo apt-get install -y build-essential git patch util-linux coreutils bc bison flex libssl-dev libelf-dev \
  rsync curl unzip xz-utils python3 python3-pyelftools squashfs-tools gdisk e2fsprogs \
  dosfstools device-tree-compiler u-boot-tools qemu-system-arm gcc-riscv64-unknown-elf
# x86_64 主机另需安装 arm64 交叉工具链：
sudo apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross
```

在同级目录拉取内核仓库（或用 `KERNEL_SRC=/path/to/kernel-onutik` 指定）：

```sh
git clone -b ros/7.4-mainline https://github.com/Enceka/kernel-onutik.git ../kernel-onutik
make prereq
make list-devices
make PROFILE=fiberhome_hg5585f-ct JOBS=8
(cd bin/targets/airoha/an7581 && sha256sum -c sha256sums)
```

亦支持预设文件（`make CONFIG=configs/h3c_hm2004-du.config`）与 QEMU 双总线网络冒烟测试（`make test-qemu`）。产物输出在 `bin/targets/<board>/<subtarget>/`。

---

## 启动与升级

### U-Boot RAMBoot（不写闪存，重启即恢复）

将 `*-ramboot.itb` 放入 TFTP 根目录，通过千兆口（`lan2`–`lan4`，对应 U-Boot `airoha-gdm1`）连接 TFTP 主机，在 115200 8N1 串口打断启动后执行：

```text
setenv serverip 192.168.1.2
setenv ipaddr 192.168.1.1
tftpboot $loadaddr onutik-7.25.3-airoha-an7581-fiberhome_hg5585f-ct-ramboot.itb
iminfo $loadaddr
bootm $loadaddr
```

首次启动自动将 `ether2`–`ether4` 加入 `bridge` 并开启 `192.168.9.1/24` DHCP，`ether1`（2.5G）保留在网桥外供自行配置，无线默认启用 `2.4G`（`ONUTik`）与 `5G`（`ONUTik_5G`）。

### 持久化安装与在线升级

- 可通过 PonWrt 系统升级（`sysupgrade -n`）、U-Boot UBI `fit` 写入（`ubi_write_production`），或 ONUTik WebFig 顶栏 **Firmware** 页签（`http://192.168.9.1/webfig/#Firmware`）刷入 `*-sysupgrade.itb`（支持保留配置在线 OTA 升级，或取消保留配置刷回 PonWrt）。

---

## 许可证与第三方组件声明

- **ONUTik 仓库原创代码**：默认采用 **GNU General Public License v2.0 only（`GPL-2.0-only`）**，全文见 [LICENSE](LICENSE)。
- **设备树（DTS / DTSI）**：采用 `GPL-2.0-only OR BSD-2-Clause` 双许可（见各文件 SPDX 标识）。
- **WebUI 内嵌第三方库**：`target/linux/airoha/webui/src/cJSON.{c,h}` 保留原 **MIT** 许可。
- **RouterOS 软件包（`.npk`）**：MikroTik RouterOS 为 MikroTik SIA 专有软件。本仓库**不包含也不分发任何 RouterOS 二进制包**，仅在用户本地构建时按原始字节打包用户自行提供的软件包，且不修改授权校验机制。
- **厂商硬件固件**：Airoha EN8811H（`EthMD32.*.bin`，遵循 `LICENSE.airoha`）、AN7581 NPU / EN7572 固件及 MediaTek MT7916 固件均为厂商专有固件，运行时从 `/flash/onutik/wifi/firmware/` 加载，**不链接进 Linux 内核镜像（`vmlinux`）**。
