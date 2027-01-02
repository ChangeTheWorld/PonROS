# PonROS

**English** | [简体中文](README.zh-CN.md)

PonROS pairs a **mainline Linux 7.4** kernel with **MikroTik RouterOS 7.25.3 (ARM64)** to produce single-file RAMBoot and persistent UBI/UBIFS FIT images for **Airoha AN7581** optical / Wi-Fi 6 gateways (plus QEMU ARM64).

An experimental RAMBoot bring-up target for **STAR SG350H (ZTE ZX279133)** is also included; see [ZTE target notes](target/linux/zte/README.md) for its current verified scope and remaining work.

- **Default branch — `ros/7.4-mainline`**: Mainline Linux 7.4 kernel (`Enceka/kernel-an758x@ros/7.4-mainline`), built-in AN7581 PON/Wi-Fi/PPE/WED/NPU drivers, full L2/L3/Wi-Fi hardware offload.
- **Legacy branch — `ros/5.6.3`**: Archive of the original Linux 5.6.3 kernel port (`Enceka/kernel-an758x@ros/5.6.3`).

---

## PonROS vs. Stock RouterOS

| Area | Stock RouterOS 7.x (ARM64) | PonROS (`ros/7.4-mainline`) |
| --- | --- | --- |
| **Linux Kernel** | Vendor Linux 5.6.3 | Mainline **Linux 7.4** with `CONFIG_ROUTEROS_COMPAT` userspace compatibility layer |
| **Hardware Support** | MikroTik RouterBOARD / CHR | **Airoha AN7581** gateways (4 boards: GPY211 / EN8811H 2.5G, MT7530 1G, PNAND / SPI-NAND) + QEMU virt |
| **PON / Optical** | No AN7581 XPON support | Native **GPON / XG-PON / XGS-PON / EPON** (`airoha-xpon`, `EN7572` / `paged-bosa`, OMCI/OAM, `ponctl`, `airoha-pond`) |
| **Hardware Offload** | Software forwarding / FastTrack on unsupported SoCs | **AN7581 Dual-PPE + 98K NPU + WED + L2/L3 Offload**: IPv4/IPv6 routed (incl. PPPoE/VLAN/PON), LAN↔LAN, LAN↔Wi-Fi, and Wi-Fi↔Wi-Fi (`5G↔5G` & `2.4G↔5G`) offload at <5% CPU while keeping RouterOS connection tracking & live rate/byte accounting |
| **Wi-Fi 6 (MT7916)** | No AN7581 NPU/WED driver | Built-in **MT7916 DBDC** (`2.4G + 5G 160 MHz`, `mt76`/`mt7915e`) integrated into `/interface/wifi`, with hardened 98K NPU firmware (TDMA length guard, dual-core pipeline ordering, lock-10 enqueue serialization) and WED TX/SER recovery |
| **Web Management** | Standard WebFig | WebFig with embedded **PonROS Cockpit** tabs: **NPU Offload** (live PPE/WED/path telemetry), **PON** (optics/OMCI/VLAN), and **Firmware** (UBI OTA upgrade with `keep_config`) |
| **Boot & Storage** | RouterBOOT / CHR image | Single-file FIT: non-destructive `ramboot.itb` and persistent UBI/UBIFS `sysupgrade.itb` (compatible with PonWrt flash layout) |

---

## Supported Devices

| Target | Profile | Hardware | Status | Outputs |
| --- | --- | --- | --- | --- |
| `airoha/an7581` | `fiberhome_hg5585f-ct` | HG5585F-CT — GPY211 2.5G + 3×GE + MT7916 Wi-Fi 6 + PON (PNAND) | Tested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `fiberhome_hg5585f-cu` | HG5585F-CU — 4×GE + MT7916 Wi-Fi 6 + PON (PNAND) | Untested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `h3c_hm2004-du` | HM2004-DU — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON (SPI-NAND) | Tested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `znxt_zn515xg-d` | ZN515XG-D — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON (SPI-NAND) | Untested | `ramboot.itb`, `sysupgrade.itb` |
| `armsr/generic` | `qemu_virt` | QEMU ARM64 virt (PCI & MMIO smoke test) | Tested (CI) | `kernel.bin`, `initramfs.cpio.xz` |
| `zte/zx279133` | `star_sg350h` | STAR SG350H — ZX279133 (2× Cortex-A53), 512 MiB RAM, 256 MiB NAND, 10G PON, 1× 2.5G GPY211C + 3×GE | Experimental RAMBoot bring-up (CI build, untested on hardware) | `ramboot.itb` |

> **Experimental SG350H target:** the `zte/zx279133` / `star_sg350h` target builds a Linux 7.4 kernel from `Enceka/kernel-onutik` plus the cleanly-applying subset of OpenONU's ZTE 7.4 patch stack. It has not been booted on SG350H hardware; ZTE Ethernet/PON userspace integration and persistent `zxboot`/UBI support are still pending. See [target/linux/zte/README.md](target/linux/zte/README.md) and [the SG350H porting notes](docs/porting/star-sg350h.md).

For day-to-day configuration (PON/PPPoE/VLAN, IPv6 & PPE offload, NAT1/Full-Cone, Wi-Fi peer offload), see [PonROS Configuration Manual (Chinese)](docs/manual/README.md).

---

## Building on Linux

Tested on Ubuntu 24.04 (`x86_64` or native `arm64`). Both hosts produce `arm64` images.

```sh
sudo apt-get update
sudo apt-get install -y build-essential git patch util-linux coreutils bc bison flex libssl-dev libelf-dev \
  rsync curl unzip xz-utils python3 python3-pyelftools squashfs-tools gdisk e2fsprogs \
  dosfstools device-tree-compiler u-boot-tools qemu-system-arm gcc-riscv64-unknown-elf
# x86_64 hosts also need the arm64 cross-toolchain:
sudo apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross
```

Clone the companion kernel repo beside `PonROS` (or override `KERNEL_SRC=/path/to/kernel-an758x`):

```sh
git clone -b ros/7.4-mainline https://github.com/Enceka/kernel-an758x.git ../kernel-an758x
make prereq
make list-devices
make PROFILE=fiberhome_hg5585f-ct JOBS=8
(cd bin/targets/airoha/an7581 && sha256sum -c sha256sums)
```

Preset configs (`make CONFIG=configs/h3c_hm2004-du.config`) and QEMU PCI/MMIO smoke tests (`make test-qemu`) are supported out of the box. Artifacts are written under `bin/targets/<board>/<subtarget>/`.

For the experimental STAR SG350H RAMBoot build, use `make CONFIG=configs/star_sg350h.config`. Its kernel tree is fetched from the pinned `Enceka/kernel-onutik` revision and prepared by `target/linux/zte/prepare-kernel.sh`; only `ramboot.itb` is produced.

---

## Booting & Upgrading

### U-Boot RAMBoot (non-destructive)

Serve `*-ramboot.itb` over TFTP on a Gigabit port (`lan2`–`lan4`, driven by U-Boot `airoha-gdm1`), break into U-Boot over 115200 8N1 serial, and boot:

```text
setenv serverip 192.168.1.2
setenv ipaddr 192.168.1.1
tftpboot $loadaddr ponros-7.25.3-airoha-an7581-fiberhome_hg5585f-ct-ramboot.itb
iminfo $loadaddr
bootm $loadaddr
```

First boot configures `ether2`–`ether4` in `bridge` (`192.168.9.1/24` with DHCP), leaves `ether1` (2.5G) unbridged for custom WAN/LAN use, and brings up `2.4G` (`PonROS`) and `5G` (`PonROS_5G`).

For the experimental SG350H target, ZWRT's notes load a FIT at `0x88000000` with `tftpboot 0x88000000 <fit-file>` then `bootm 0x88000000`. That path has not yet been verified on SG350H hardware in this project; see [the research notes](docs/porting/star-sg350h.md).

### Persistent Install & OTA Upgrade

- Flash `*-sysupgrade.itb` from PonWrt (`sysupgrade -n`), via U-Boot UBI `fit` write (`ubi_write_production`), or through the PonROS WebFig **Firmware** tab (`http://192.168.9.1/webfig/#Firmware`, supports `keep_config` OTA upgrades and switching back to PonWrt).

---

## License & Third-Party Notices

- **Original PonROS code**: **GNU General Public License v2.0 only (`GPL-2.0-only`)** — see [LICENSE](LICENSE).
- **Device Tree sources (DTS / DTSI)**: dual-licensed `GPL-2.0-only OR BSD-2-Clause` (per SPDX headers).
- **Embedded WebUI JSON parser**: `target/linux/airoha/webui/src/cJSON.{c,h}` retains its original **MIT** license.
- **RouterOS packages (`.npk`)**: MikroTik RouterOS is proprietary software of MikroTik SIA. This repository **does not contain or redistribute RouterOS binaries**; local builds package user-supplied `.npk` archives verbatim without modifying license validation.
- **Vendor hardware firmware**: Airoha EN8811H (`EthMD32.*.bin`, `LICENSE.airoha`), AN7581 NPU / EN7572 firmware, and MediaTek MT7916 firmware are proprietary vendor blobs loaded from `/flash/ponros/wifi/firmware/` at runtime and are **not linked into `vmlinux`**.
