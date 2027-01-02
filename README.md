# ONUTik

Repository: https://github.com/Enceka/ONUTik  ·  Kernel: https://github.com/Enceka/kernel-onutik

**English** | [简体中文](README.zh-CN.md)

ONUTik combines a **mainline Linux 7.4** kernel with **MikroTik RouterOS 7.25.3 (ARM64)** to build RAMBoot and persistent upgrade images for Airoha AN7581, ZTE ZX279133, and ARM64 QEMU.

- **Default branch — `ros/7.4-mainline`**: Mainline Linux 7.4 with RouterOS compatibility, PON, Wi-Fi, PPE, WED, NPU, and QCA-WOE support.
- **Legacy branch — `ros/5.6.3`**: Archive of the original Linux 5.6.3 kernel port.

---

## ONUTik vs. Stock RouterOS

| Area | Stock RouterOS 7.x (ARM64) | ONUTik (`ros/7.4-mainline`) |
| --- | --- | --- |
| **Kernel** | Vendor Linux 5.6.3 | Mainline **Linux 7.4** + `CONFIG_ROUTEROS_COMPAT` |
| **PON / Optical** | Vendor-specific support | **Airoha AN7581** with `airoha-xpon`, EN7572, and `airoha-pond`, plus **ZTE ZX279133** with GPON / XG-PON / XGS-PON / EPON / 10G-EPON through `zte-pond`, `zte-ponctl`, and `zte-pon-calibrate` |
| **Hardware Offload** | Software forwarding or platform-specific FastTrack | **Airoha Dual-PPE + 98K NPU + WED** and **ZTE NNP + QCA-WOE** for IPv4/IPv6 routed traffic including PPPoE, VLAN, and PON, L2 bridge, LAN↔Wi-Fi, and Wi-Fi↔Wi-Fi peer offload at low CPU usage with RouterOS conntrack and live rate/byte accounting |
| **Wi-Fi** | Vendor platform support | **Airoha MT7916 Wi-Fi 6 DBDC** through `mt76`/`mt7915e` with 98K NPU/WED, and **ZTE QCN9224/QCN9274 Wi-Fi 7** through `ath12k` + QCA-WOE. Runtime calibration is loaded from the read-only `wlan` partition. |
| **Web Management** | Standard WebFig | Shared **ONUTik Cockpit** from `package/webui`, embedded in WebFig with **NPU Offload**, **PON**, and **Firmware** tabs for UBI / Split-UBI OTA with `keep_config` |
| **Boot & Storage** | RouterBOOT or vendor image | Non-destructive `ramboot.itb` plus persistent UBI/UBIFS `sysupgrade.itb` for Airoha / PonWrt, and Split-UBI `sysupgrade.bin` for ZTE / ZWRT |

---

## Supported Devices

| Target | Profile | Hardware | Status | Outputs |
| --- | --- | --- | --- | --- |
| `airoha/an7581` | `fiberhome_hg5585f-ct` | HG5585F-CT — GPY211 2.5G + 3×GE + MT7916 Wi-Fi 6 + PON (PNAND) | Tested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `fiberhome_hg5585f-cu` | HG5585F-CU — 4×GE + MT7916 Wi-Fi 6 + PON (PNAND) | Untested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `h3c_hm2004-du` | HM2004-DU — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON (SPI-NAND) | Tested | `ramboot.itb`, `sysupgrade.itb` |
| `airoha/an7581` | `znxt_zn515xg-d` | ZN515XG-D — EN8811H 2.5G + 3×GE + MT7916 Wi-Fi 6 + EN7572 PON (SPI-NAND) | Untested | `ramboot.itb`, `sysupgrade.itb` |
| `zte/zx279133` | `zte_g7715v5` | ZTE ZXHN G7715V5 — RTL8221B/ZX279201 2.5G + 3×GE + QCN9224/QCN9274 Wi-Fi 7 (`ath12k` + QCA-WOE) + ZX279133 PON (SPI-NAND) | Tested | `ramboot.itb`, `sysupgrade.bin` |
| `armsr/generic` | `qemu_virt` | QEMU ARM64 virt (PCI & MMIO smoke test) | Tested in CI | `kernel.bin`, `initramfs.cpio.xz` |

For day-to-day configuration (PON/PPPoE/VLAN, IPv6 & hardware offload, NAT1/Full-Cone, Wi-Fi peer offload), see [ONUTik Configuration Manual (Chinese)](docs/manual/README.md).

---

## Building on Linux

Tested on Ubuntu 24.04 on `x86_64` and native `arm64` hosts. Both produce `arm64` images.

```sh
sudo apt-get update
sudo apt-get install -y build-essential git patch util-linux coreutils bc bison flex libssl-dev libelf-dev \
  rsync curl unzip xz-utils python3 python3-pyelftools squashfs-tools gdisk e2fsprogs \
  dosfstools device-tree-compiler u-boot-tools qemu-system-arm gcc-riscv64-unknown-elf
# x86_64 hosts also need the arm64 cross-toolchain:
sudo apt-get install -y gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross
```

Clone the companion kernel repository beside `ONUTik`, or set `KERNEL_SRC=/path/to/kernel-onutik`:

```sh
git clone -b ros/7.4-mainline https://github.com/Enceka/kernel-onutik.git ../kernel-onutik
make prereq
make list-devices
make CONFIG=configs/zte_g7715v5.config JOBS=8
make CONFIG=configs/h3c_hm2004-du.config JOBS=8
make CONFIG=configs/qemu_virt.config JOBS=8
make test-qemu
```

Preset configs cover the Airoha profiles, ZTE G7715V5, and QEMU. Artifacts are written under `bin/targets/<board>/<subtarget>/`.

---

## Booting & Upgrading

### U-Boot RAMBoot

Serve the Airoha `*-ramboot.itb` or ZTE `*-ramboot.itb` over TFTP, interrupt U-Boot on the serial console, then verify and boot the image:

```text
setenv serverip 192.168.1.2
setenv ipaddr 192.168.1.1
tftpboot $loadaddr <ramboot-image>.itb
iminfo $loadaddr
bootm $loadaddr
```

Airoha images use the PonWrt-compatible UBI layout. ZTE G7715V5 images use the ZWRT-compatible Split-UBI layout.

### Persistent Install & WebFig OTA

- **Airoha**: install `*-sysupgrade.itb` from PonWrt with `sysupgrade -n`, through U-Boot UBI `fit` writing, or from the WebFig **Firmware** tab. OTA supports `keep_config` and switching back to PonWrt.
- **ZTE G7715V5**: install `*-sysupgrade.bin` through ZWRT upgrade tooling or the WebFig **Firmware** tab. Split-UBI OTA supports `keep_config`.

---

## License & Third-Party Notices

- **Original ONUTik code**: **GNU General Public License v2.0 only (`GPL-2.0-only`)** — see [LICENSE](LICENSE).
- **Device Tree sources (DTS / DTSI)**: dual-licensed `GPL-2.0-only OR BSD-2-Clause` according to their SPDX headers.
- **Embedded WebUI JSON parser**: `package/webui/src/cJSON.{c,h}` retains its original **MIT** license.
- **RouterOS packages (`.npk`)**: MikroTik RouterOS is proprietary software of MikroTik SIA. This repository does not contain or redistribute RouterOS binaries.
- **Vendor hardware firmware**: Airoha EN8811H, AN7581 NPU / EN7572, MediaTek MT7916, ZTE ZX279133 NPU (`zx279133-npu.bin`), and Qualcomm `ath12k` firmware are vendor blobs loaded at runtime from `/flash/onutik/`. They are not linked into `vmlinux`, and per-unit Wi-Fi calibration remains on the router's read-only `wlan` partition.
