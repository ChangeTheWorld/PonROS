#!/usr/bin/env bash
# Prepare the Linux 7.4 ZTE ZX279133 + RouterOS-compatible kernel tree.
#
# The ZTE side comes from OpenONU's Linux 7.4 port; the RouterOS side is
# already present in Enceka/kernel-onutik.  OpenONU patches are applied only
# when both a dry-run and the real patch succeed, so a conflict never leaves
# a half-patched kernel tree.
set -euo pipefail

kernel=${1:?usage: prepare-kernel.sh KERNEL_DIR DL_DIR}
dl=${2:?usage: prepare-kernel.sh KERNEL_DIR DL_DIR}
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
openonu_sha=aef5fc5599e4bac2e1719e279bd0cce956f18c8a
openonu="$dl/openonu-$openonu_sha"
stamp="$kernel/.ponros-zte-$openonu_sha"

if [ ! -f "$stamp" ]; then
	if [ ! -d "$openonu/.git" ]; then
		mkdir -p "$openonu"
		git init -q "$openonu"
		git -C "$openonu" remote add origin https://github.com/OpenONU/OpenONU.git
	fi
	git -C "$openonu" fetch --depth 1 origin "$openonu_sha"
	git -C "$openonu" checkout -q FETCH_HEAD

	cp -a "$openonu/target/linux/zte/files/." "$kernel/"
	mkdir -p "$kernel/firmware/zte/zx279133"
	cp "$openonu/package/firmware/zte/flies/zx279133-npu.bin" \
		"$kernel/firmware/zte/zx279133/mcode_intel.bin"

	# Patches known to need manual semantic merging.  Any other patch is
	# rejected by the dry-run check below and skipped as well.
	skip="170-nvmem-sr1010-tags.patch 190-mtd-sr1010-spinand.patch 264-mtd-of-concat-driver.patch 265-mtd-ubi-auto-rootfs-ubiblock.patch 266-net-phy-skip-MMD30-for-RTL8221B-when-reading-C45-IDs.patch 300-netfilter-flowtable-lifecycle.patch 316-netfilter-client-conntrack-quota.patch 317-netfilter-flowtable-sqm-learn.patch 318-netfilter-l1-l2-funnel-tuning.patch 319-netfilter-flowtable-tunnel-offload.patch 369-net-bridge-export-fdb-replay-and-stp-rcu.patch 728-net-zx279133-rtl8221b-serdes-sopc-fix.patch 736-netfilter-flowtable-stacked-tunnel-gso-sqm.patch"
	applied=0
	skipped=0
	for patch_file in "$openonu/target/linux/zte/patches-7.4"/*.patch; do
		name=$(basename "$patch_file")
		case " $skip " in
		*" $name "*)
			skipped=$((skipped + 1))
			continue
			;;
		esac
		if ! patch -d "$kernel" -p1 --dry-run --forward --batch \
			--no-backup-if-mismatch < "$patch_file" >/dev/null 2>&1; then
			skipped=$((skipped + 1))
			continue
		fi
		patch -d "$kernel" -p1 --forward --batch \
			--no-backup-if-mismatch < "$patch_file" >/dev/null
		applied=$((applied + 1))
	done
	echo "ZTE kernel: applied $applied OpenONU patches, skipped $skipped (manual merge required)"
	touch "$stamp"
fi

# Small compatibility patches carried by PonROS for the subset of OpenONU
# patches that is applied.  They are checked in both directions so retries
# against an already-prepared kernel tree are harmless.
for patch_file in "$root/target/linux/zte/patches"/*.patch; do
	[ -e "$patch_file" ] || continue
	if patch -d "$kernel" -p1 --dry-run --forward --batch \
		--no-backup-if-mismatch < "$patch_file" >/dev/null 2>&1; then
		patch -d "$kernel" -p1 --forward --batch \
			--no-backup-if-mismatch < "$patch_file" >/dev/null
	elif ! patch -d "$kernel" -p1 --dry-run --reverse --batch \
		--no-backup-if-mismatch < "$patch_file" >/dev/null 2>&1; then
		echo "ZTE compatibility patch failed: $(basename "$patch_file")" >&2
		exit 1
	fi
done

install -m 0644 "$root/target/linux/zte/zx279133/zx279133_ros_defconfig" \
	"$kernel/arch/arm64/configs/zx279133_ros_defconfig"
