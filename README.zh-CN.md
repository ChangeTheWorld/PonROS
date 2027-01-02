# ONUTik

仓库：https://github.com/Enceka/ONUTik  ·  内核：https://github.com/Enceka/kernel-onutik

[English](README.md) | **简体中文**

ONUTik 将 **主线 Linux 7.4** 与 **MikroTik RouterOS 7.25.3 (ARM64)** 结合，为 Airoha AN7581、ZTE ZX279133 与 ARM64 QEMU 构建 RAMBoot 和持久化升级固件。

- **默认分支 — `ros/7.4-mainline`**：主线 Linux 7.4，包含 RouterOS 兼容层、PON、Wi-Fi、PPE、WED、NPU 与 QCA-WOE 支持。
- **旧版归档 — `ros/5.6.3`**：原 Linux 5.6.3 内核移植分支。

---

## ONUTik 与官方 RouterOS 对比

| 维度 | 官方 RouterOS 7.x (ARM64) | ONUTik (`ros/7.4-mainline`) |
| --- | --- | --- |
| **Linux 内核** | 厂商 Linux 5.6.3 | 主线 **Linux 7.4** + `CONFIG_ROUTEROS_COMPAT` |
| **PON / 光口** | 厂商特定支持 | **Airoha AN7581** 使用 `airoha-xpon`、EN7572 与 `airoha-pond`，以及 **ZTE ZX279133** 支持 GPON / XG-PON / XGS-PON / EPON / 10G-EPON，使用 `zte-pond`、`zte-ponctl` 与 `zte-pon-calibrate` |
| **硬件卸载** | 软件转发或平台专用 FastTrack | **Airoha 双 PPE + 98K NPU + WED** 与 **ZTE NNP + QCA-WOE** 支持 IPv4/IPv6 路由（含 PPPoE、VLAN、PON）、二层桥接、有线↔Wi-Fi、Wi-Fi↔Wi-Fi 对等卸载，低 CPU 占用并保留 RouterOS 连接跟踪和实时速率/字节统计 |
| **Wi-Fi** | 厂商平台支持 | **Airoha MT7916 Wi-Fi 6 DBDC**（`mt76`/`mt7915e` + 98K NPU/WED），以及 **ZTE QCN9224/QCN9274 Wi-Fi 7**（`ath12k` + QCA-WOE）。运行时校准数据从只读 `wlan` 分区加载。 |
| **Web 管理** | 标准 WebFig | 共享 **ONUTik Cockpit** 位于 `package/webui` 并嵌入 WebFig，提供 **NPU Offload**、**PON** 与 **Firmware** 页面，支持 UBI / Split-UBI OTA 和 `keep_config` |
| **启动与存储** | RouterBOOT 或厂商固件 | Airoha / PonWrt 使用非破坏性的 `ramboot.itb` 与持久化 UBI/UBIFS `sysupgrade.itb`，ZTE / ZWRT 使用 Split-UBI `sysupgrade.bin` |

---

## 支持平台与机型

| TARGET | PROFILE | 硬件规格 | 状态 | 产物 |
| --- | --- | --- | --- | --- |
| `airoha/an7581` | `fiberhome_hg5585f-ct` | HG5585F-CT — GPY211 2.5G + 3×GE + MT7916 Wi-Fi 6 + PON（PNAND） | 已测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `fiberhome_hg5585f-cu` | HG5585F-CU — 4×GE + MT7916 Wi-Fi 6 + PON（PNAND） | 未测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `h3c_hm2004-du` | HM2004-DU — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON（SPI-NAND） | 已测试 | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `znxt_zn515xg-d` | ZN515XG-D — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON（SPI-NAND） | 未测试 | `ramboot.itb`, `sysupgrade.itb` |
| `zte/zx279133` | `zte_g7715v5` | ZTE ZXHN G7715V5 — RTL8221B/ZX279201 2.5G + 3×GE + QCN9224/QCN9274 Wi-Fi 7（`ath12k` + QCA-WOE）+ ZX279133 PON（SPI-NAND） | 已测试 | `ramboot.itb`, `sysupgrade.bin` |
| `armsr/generic` | `qemu_virt` | QEMU ARM64 virt（PCI 与 MMIO 冒烟测试） | CI 已测试 | `kernel.bin`, `initramfs.cpio.xz` |

日常配置指南（PON 拨号与 VLAN、IPv6 与硬件卸载、NAT1 / Full-Cone、无线对等硬件卸载）见 [ONUTik 实用配置手册](docs/manual/README.md)。

---

## Linux 构建

已在 Ubuntu 24.04 的 `x86_64` 与原生 `arm64` 主机上测试，两者均生成 `arm64` 镜像。

```sh
sudo apt-get update
sudo apt-get install -y build-essential git patch util-linux coreutils bc bison flex libssl-dev libelf-dev \
  rsync curl unzip xz-utils python3 python3-pyelftools squashfs-tools gdisk e2fsprogs \
  dosfstools device-tree-compiler u-boot-tools qemu-system-arm gcc-riscv64-unknown-elf
# x86_64 主机另需安装 arm64 交叉工具链：
sudo apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross
```

在 `ONUTik` 同级目录拉取内核仓库，或设置 `KERNEL_SRC=/path/to/kernel-onutik`：

```sh
git clone -b ros/7.4-mainline https://github.com/Enceka/kernel-onutik.git ../kernel-onutik
make prereq
make list-devices
make CONFIG=configs/zte_g7715v5.config JOBS=8
make CONFIG=configs/h3c_hm2004-du.config JOBS=8
make CONFIG=configs/qemu_virt.config JOBS=8
make test-qemu
```

预设配置覆盖 Airoha 各机型、ZTE G7715V5 与 QEMU。产物输出在 `bin/targets/<board>/<subtarget>/`。

---

## 启动与升级

### U-Boot RAMBoot

将 Airoha 或 ZTE 的 `*-ramboot.itb` 放入 TFTP 根目录，在串口终端打断 U-Boot 启动，然后校验并启动：

```text
setenv serverip 192.168.1.2
setenv ipaddr 192.168.1.1
tftpboot $loadaddr <ramboot-image>.itb
iminfo $loadaddr
bootm $loadaddr
```

Airoha 镜像使用 PonWrt 兼容的 UBI 布局。ZTE G7715V5 镜像使用 ZWRT 兼容的 Split-UBI 布局。

### 持久化安装与 WebFig OTA

- **Airoha**：可在 PonWrt 中使用 `sysupgrade -n` 刷入 `*-sysupgrade.itb`，也可通过 U-Boot UBI `fit` 写入或 WebFig **Firmware** 页面升级。OTA 支持 `keep_config`，也支持切回 PonWrt。
- **ZTE G7715V5**：可通过 ZWRT 升级工具或 WebFig **Firmware** 页面刷入 `*-sysupgrade.bin`。Split-UBI OTA 支持 `keep_config`。

---

## 许可证与第三方组件声明

- **ONUTik 仓库原创代码**：采用 **GNU General Public License v2.0 only（`GPL-2.0-only`）**，全文见 [LICENSE](LICENSE)。
- **设备树（DTS / DTSI）**：根据各文件 SPDX 标识采用 `GPL-2.0-only OR BSD-2-Clause` 双许可证。
- **WebUI 内嵌第三方库**：`package/webui/src/cJSON.{c,h}` 保留原 **MIT** 许可。
- **RouterOS 软件包（`.npk`）**：MikroTik RouterOS 是 MikroTik SIA 的专有软件，本仓库不包含或分发 RouterOS 二进制文件。
- **厂商硬件固件**：Airoha EN8811H、AN7581 NPU / EN7572、MediaTek MT7916、ZTE ZX279133 NPU（`zx279133-npu.bin`）与 Qualcomm `ath12k` 固件均为厂商二进制文件，运行时从 `/flash/onutik/` 加载，不链接进 `vmlinux`。每台设备的 Wi-Fi 校准数据保留在路由器只读 `wlan` 分区中。
