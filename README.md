# PonROS

PonROS 将主线 Linux 7.4（默认分支 `ros/7.4-mainline`；旧版 5.6.3 保存在 `ros/5.6.3` 分支）、RouterOS 7.25.3 arm64 NPK、静态 Stage-1 引导与 WebFig 硬件卸载/PON/固件管理面板组装为 RAMBoot 与 UBI 持久化镜像。内核仓维护主线兼容层、驱动与板级 DTS；本仓库 `target/linux` 维护设备镜像配方、固件打包与 WebUI。

| TARGET | PROFILE | 输出 |
| --- | --- | --- |
| airoha/an7581 | fiberhome_hg5585f-ct | HG5585F-CT，GPY211 2.5G + 3×GE + Wi-Fi 6 + PON，RAMBoot / sysupgrade FIT |
| airoha/an7581 | fiberhome_hg5585f-cu | HG5585F-CU，4×GE + Wi-Fi 6 + PON，RAMBoot / sysupgrade FIT |
| airoha/an7581 | znxt_zn515xg-d | ZN515XG-D，EN8811H 2.5G + 3×GE + Wi-Fi 6 + PON，RAMBoot / sysupgrade FIT |
| airoha/an7581 | h3c_hm2004-du | HM2004-DU，EN8811H 2.5G + 3×GE + Wi-Fi 6 + PON，RAMBoot / sysupgrade FIT |
| armsr/generic | qemu_virt | QEMU virt，Image 和 initramfs，支持 PCI 与 MMIO |
| airoha/an7583 | 预留 | 待添加设备 |

日常联网配置（PON 拨号与 VLAN、IPv6 与 PPE 硬件卸载、NAT4/NAT1 排查）见 [PonROS 实用配置手册](docs/manual/README.md)。

## Linux 构建

在标准 Linux 主机或 Linux 容器内，从仓库根目录运行 GNU Make。以下命令适用于
Ubuntu 24.04 的 x86_64 和 arm64 主机。两种主机均生成 arm64 镜像。

```sh
sudo apt-get update
sudo apt-get install -y build-essential git patch util-linux coreutils bc bison flex libssl-dev libelf-dev \
  rsync curl unzip xz-utils python3 python3-pyelftools squashfs-tools gdisk e2fsprogs \
  dosfstools device-tree-compiler u-boot-tools qemu-system-arm
```

x86_64 主机还需安装交叉工具链和 arm64 静态链接库。

```sh
sudo apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross
```

Make 根据宿主架构选择工具链。x86_64 默认使用 `CROSS_COMPILE=aarch64-linux-gnu-`，
arm64 默认使用 `CROSS_COMPILE=` 调用原生 GCC。两者均可在命令行覆盖，
并可用 `JOBS=8` 指定内核编译并行度。

```sh
make prereq
make list-devices
make PROFILE=fiberhome_hg5585f-ct
(cd bin/targets/airoha/an7581 && sha256sum -c sha256sums)
```

也可用预设文件构建同一设备。运行网络测试时，Make 会检查 QEMU 并自动选择
`armsr/generic` 下的 `qemu_virt`。

```sh
make CONFIG=configs/fiberhome_hg5585f-ct.config
make test-qemu
(cd bin/targets/armsr/generic && sha256sum -c sha256sums)
```

默认在仓库的 `build_dir/` 编译，产物直接写入 `bin/targets/<board>/<subtarget>/`。
可独立指定构建根目录 `BUILD_ROOT` 和输出根目录 `BIN_ROOT`。以下示例将中间文件放在外部目录。

```sh
make BUILD_ROOT=/tmp/ponros-build PROFILE=fiberhome_hg5585f-ct
```

## 内核源码与软件包

默认用 rsync 同步相邻的 `../kernel-an758x`，也可指定 `KERNEL_SRC=/path/to/linux`。
源树应保持干净，内核对象单独放在每台设备的 `obj/` 下。缺少本地源码或传入
`KERNEL_SRC=` 时按板级 Makefile 的 `KERNEL_GIT_URL` 和 `KERNEL_GIT_REV`
获取锁定提交。两个变量均可在 make 命令行覆盖。

包查找顺序为 `dl/`、`ROS_NPK_DIR`（例如 `make ROS_NPK_DIR=/path/to/ros7-pkgs`）、elseif/MikroTikPatch 对应版本的 GitHub Release。
主包直接下载，扩展包从对应的 `all_packages-<架构>-<版本>.zip` 中提取。
压缩包及各 NPK 均须匹配 `ros/sha256sums/<版本>-<架构>.sha256`。添加扩展包时先登记哈希，
再传入例如 `ROS_EXTRA_PACKAGES="option zerotier"`。QEMU 诊断使用 option 包。
镜像内的 NPK 按原始字节复制。Stage-1 把稀疏 GPT 磁盘写入 ram0、扫描分区、
按需挂载 UBI 持久化配置、设置独立固件搜索路径 `/flash/ponros/wifi/firmware`、
加载同包的 `flash-uefi.ko`，释放磁盘副本并交给原始 init。

`make clean` 清除注册目标的构建目录及产物，`make dirclean` 还清除下载缓存和
`staging_dir/`。清理时传入构建时使用的 `BUILD_ROOT` 和 `BIN_ROOT`。

## 构建门禁

1. 合并通用、板级、子目标和可选设备配置，运行 olddefconfig 并核验 ABI 必需项。
   编译 `ros_abi_compat.c` 中的结构偏移断言，检查内核版本及板级驱动符号。
2. 从 NPK 提取模块，对照 `Module.symvers` 和 RouterOS 模块导出表检查
   21 个核心与网络模块，校验 vermagic。结果写入 `*-abi.log`。
3. 带设备树的目标通过 `scripts/check_dtb.py` 校验 `ros-name` 唯一性、`bl2` 只读、
   UBI 读写模式、NPU/WED 保留内存、`nvmem-cells` 与板级 PON/PHY 接线。
4. FIT 经 `mkimage` 列出后由 `dumpimage` 提取三个组件，逐字节比对、解压核验
   Image，并复算六个 CRC32/SHA1 值。输出目录附带 `sha256sums`。

`make test-qemu` 自动选择 `qemu_virt`，分别启动两次独立的虚拟机，
检查 `ether1`、`10.0.2.15/24` 和网关 `10.0.2.2` 的三次回包，捕获内核异常。
串口日志在 `$BUILD_ROOT/armsr/generic/qemu_virt/qemu-{pci,mmio}.log`。
独立运行 `qemu_smoke.py` 默认要求永久许可证。测试目标传入
`--allow-trial-license`，接受有效试用并报告剩余时间。授权状态由 RouterOS 判定。

QEMU 启动时 RouterOS 还会尝试加载依赖实体 MTD 的 `flash.ko`，串口会记录缺失符号。
RAMBoot 使用 `flash-uefi.ko`，可在串口日志中查看其 Live 状态以及 `ram02` 挂载到
`/flash`、`ram01` 挂载到 `/flash/boot` 的记录。

## 新增机型

1. 在 `target/linux/<board>/dts/` 添加引用公共 DTSI 的板级 DTS，为各端口设置
   唯一的 `ros-name`，并保持 `bl2` 分区 `read-only;`。构建前会同步到内核副本的对应目录。
2. 在 `image/<subtarget>.mk` 参照现有 AN7581 机型定义 `Device/<profile>`，
   指定 `DEVICE_DTS`（省略扩展名）、`KERNEL_LOADADDR`、`ROS_DISK_MB`、
   `ROS_EXTRA_PACKAGES`、`DEVICE_SUPPORTED_DEVICES` 和 `IMAGES`（`ramboot.itb sysupgrade.itb`），再追加 `TARGET_DEVICES += <profile>`。
3. 按需用 `DEVICE_CONFIG` 指定仓库相对路径的增量片段。临时内核补丁放入
   `patches-5.6/*.patch`，按文件名顺序以 `-p1` 应用。添加 `configs/` 预设并补齐
   `scripts/check_dtb.py` 与 `scripts/test_sysupgrade.py` 校验条目。

## AN7581 启动与升级

### U-Boot RAMBoot（不写闪存，重启即恢复）

将 `bin/targets/airoha/an7581/` 的 `*-ramboot.itb` 放到 TFTP 根目录，通过千兆口
（`lan2`–`lan4`，对应 U-Boot `airoha-gdm1`）连接 TFTP 主机，连接串口
115200 8N1 并打断自动启动。以下以主机 `192.168.1.2`、设备 `192.168.1.1` 为例。
FIT 暂存于 U-Boot 默认 `$loadaddr`（`0x81800000`，避开 `0x84000000` NPU 保留区），
内核解压入口为 `0x8a080000`。

```text
setenv serverip 192.168.1.2
setenv ipaddr 192.168.1.1
tftpboot $loadaddr ponros-7.25.3-airoha-an7581-fiberhome_hg5585f-ct-ramboot.itb
iminfo $loadaddr
bootm $loadaddr
```

启动后检查串口的 `ros-preinit` 输出和 RouterOS 的 `/interface/ethernet/print`。
默认首次启动通过 `rw/autorun.scr` 自动将系统 identity 设为机型名，将 `ether2`–`ether4`
加入 `bridge` 并启用 `192.168.9.1/24` DHCP 服务；`ether1` 默认保留在网桥外供自行配置，
无线默认启用 `2.4G`（`PonROS`）与 `5G`（`PonROS_5G`）。

### 持久化安装与 WebFig 升级

- 兼容 PonWrt 的 `sysupgrade.itb` 可直接通过 PonWrt 系统升级刷入，或在 PonROS WebFig 顶栏 **Firmware** 页签（`http://192.168.9.1/webfig/#Firmware`）保留配置升级 PonROS，或取消保留配置刷回 PonWrt。
- WebFig 顶栏内置 **NPU Offload**（PPE/WED 硬件卸载监控）、**PON**（光模块/OMCI/VLAN 配置）与 **Firmware**（UBI 持久化与在线升级）面板。

## 许可证与第三方组件声明

- **PonROS 仓库原创代码**：默认采用 **GNU General Public License v2.0 only（`GPL-2.0-only`）**，全文见 [LICENSE](LICENSE)。
- **设备树（DTS / DTSI）**：采用 `GPL-2.0-only OR BSD-2-Clause` 双许可（见各文件 SPDX 标识）。
- **WebUI 内嵌第三方库**：`target/linux/airoha/webui/src/cJSON.{c,h}` 保留原 **MIT** 许可。
- **RouterOS 软件包（NPK）**：MikroTik RouterOS 及其全部 `.npk` 软件包为 MikroTik SIA 专有软件。本仓库**不包含也不分发任何 RouterOS 二进制包**，仅在用户本地构建时按原始字节打包用户自行提供的软件包，且不修改其授权校验机制。
- **厂商硬件固件**：Airoha EN8811H（`EthMD32.*.bin`，遵循 `LICENSE.airoha`）、AN7581 NPU / EN7572 固件及 MediaTek MT7916 固件均为各自芯片厂商专有固件，统一以独立文件形式存放在 `/flash/ponros/wifi/firmware/` 供运行时加载，**不链接进 Linux 内核镜像（`vmlinux`）**，其再分发须遵循对应厂商固件许可条款。
