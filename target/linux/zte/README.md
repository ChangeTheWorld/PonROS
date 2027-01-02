# ZTE ZX279133 / STAR SG350H target

Status: **experimental RAMBoot bring-up only**.  Do not treat the current
`ramboot.itb` as a complete SG350H RouterOS port: the ZTE Ethernet/PON/NPU
offload and persistence patches have not all been merged or hardware-tested.

## How it is built

This target uses:

- `Enceka/kernel-onutik` at `ros/7.4-mainline` as the Linux 7.4 +
  RouterOS-compatible kernel;
- the Linux 7.4 ZTE patch stack from `OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a`,
  which is itself the ZWRT ZX279133 support ported to Linux 7.4.

`prepare-kernel.sh` fetches OpenONU, copies the ZX279133 DTS files and the
`zx279133-npu.bin` firmware, and applies only patches that pass a dry-run on
the current kernel tree.  In the current probe that is 54 of 89 patches; 35
patches require semantic merging (NAND/MTD/UBI, RTL8221B PHY, flowtable /
NPU offload and later board features).  The final tested kernel config is
stored as `zx279133_ros_defconfig`.

Build:

```sh
make CONFIG=configs/star_sg350h.config
```

The only image produced is `ramboot.itb`; `sysupgrade.itb` is intentionally
not enabled until the `zxboot` UBI/partition work is complete.

## CI verification

`make CONFIG=configs/star_sg350h.config` runs in the `Firmware` workflow's
`star_sg350h` matrix job.  A successful build produces
`bin/targets/zte/zx279133/ponros-7.25.3-zte-zx279133-star_sg350h-ramboot.itb`
plus the ABI log and `sha256sums`; the workflow verifies the checksums and
audits the image.  This proves compilation, FIT packaging and ABI checks only,
not that the image boots on hardware.  The tested build produces a 23,990,784
byte kernel Image and a 23,801 byte DTB.

## U-Boot RAMBoot

The ZWRT/OpenONU SG350H lane uses U-Boot TFTP load at `0x88000000` and
`bootm`.  This target sets the FIT kernel load/entry address to `0x80200000`
and a console of `ttyAMA0,115200`.  It has **not** been verified on SG350H
hardware yet.

## Not yet implemented

- ZTE NPPT Ethernet / PON netdevice and `pon1` integration for RouterOS;
- the `zte-pond` / `/dev/zte-pon` path and OMCI/OAM provisioning;
- `zxboot` `kernel1` FIT slot / `0x99999999` packaging;
- UBI `ubiconcat0` + `ubiconcat1` persistence and sysupgrade;
- the 35 unresolved ZTE patches and any resulting hardware features.

See `docs/porting/star-sg350h.md` and `docs/porting/zte-kernel-build-probe.md`
for the research and probe provenance.
