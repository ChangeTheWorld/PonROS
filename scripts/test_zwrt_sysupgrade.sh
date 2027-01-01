#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Run ZWRT's actual image checks and nand_do_upgrade against files in a temporary directory.
# Usage: test_zwrt_sysupgrade.sh ZWRT_DIR SYSUPGRADE_BIN (fwtool and jshn on PATH)
set -eo pipefail
zwrt=$(realpath "$1")
image=$(realpath "$2")
upgrade="$zwrt/package/base-files/files/lib/upgrade"
platform="$zwrt/target/linux/zte/base-files/lib/upgrade/platform.sh"
jshn_lib="$(dirname "$(command -v jshn)")/../share/libubox/jshn.sh"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
profile=zte_g7715v5
dir=sysupgrade-$profile
devices=(zte,g7715v5 zte,zxhn-g7715v5 zte,zx279133-g7715v5)

printf '%s\n' "$dir/" "$dir/CONTROL" "$dir/kernel" "$dir/root" > "$work/expected"
tar tf "$image" | diff -u "$work/expected" -
tar xOf "$image" "$dir/CONTROL" | cmp - <(printf 'BOARD=%s\n' "$profile")
for part in kernel root; do
	tar xOf "$image" "$dir/$part" > "$work/$part"
done
kernel_size=$(stat -c %s "$work/kernel")
root_size=$(stat -c %s "$work/root")
(( kernel_size > 0 && kernel_size <= 16 * 1024 * 1024 ))
[[ $(fdtget "$work/kernel" /configurations default) == config-1 ]]
unsquashfs -no-progress -d "$work/squashfs" "$work/root" ros_disk.img >/dev/null
[[ $(stat -c %s "$work/squashfs/ros_disk.img") == 100663296 ]]
echo "PASS $dir/CONTROL, kernel FIT $kernel_size bytes, SquashFS $root_size bytes"

fwtool -q -i "$work/meta" "$image"
python3 - "$work/meta" "$profile" "${devices[@]}" <<'PY'
import json
import sys

with open(sys.argv[1]) as f:
    meta = json.load(f)
assert meta['compat_version'] == '1.0'
assert meta['version']['board'] == sys.argv[2]
assert meta['version']['target'] == 'zte/zx279133'
assert meta['supported_devices'] == sys.argv[3:]
PY

# Only expose read and extraction tools to the upgrade scripts. Redirect sysfs,
# board detection and the fwtool scratch file into the fixture.
mkdir -p "$work/bin" "$work/sysinfo" "$work/mtd/mtd6" "$work/mtd/mtd7"
for tool in cat dd grep hexdump tar wc jshn fwtool; do
	ln -s "$(command -v "$tool")" "$work/bin/$tool"
done
sed '/^\. \/lib\/functions.sh$/d' "$upgrade/nand.sh" > "$work/nand.sh"
sed 's|/tmp/|$work/|g; s|/sys/class/mtd/|$work/mtd/|g' "$platform" > "$work/platform.sh"
# Space the nested ash subshells so Bash does not parse them as arithmetic.
sed 's|/tmp/|$work/|g; s|/usr/share/libubox/jshn.sh|"$jshn_lib"|; s/if ((\[/if ( ([/' \
	"$upgrade/fwtool.sh" > "$work/fwtool.sh"

(
	PATH="$work/bin"
	# ZWRT probes file magic with short reads from pipelines.
	set +o pipefail
	. "$upgrade/common.sh"
	. "$work/nand.sh"
	. "$work/platform.sh"
	. "$work/fwtool.sh"
	v() { echo "$*"; }
	uci() { echo 1.0; }
	SAVE_CONFIG=0
	REQUIRE_IMAGE_METADATA=1
	for board in "${devices[@]}"; do
		echo "$board" > "$work/sysinfo/board_name"
		fwtool_check_image "$image" || exit 1
		echo "PASS fwtool_check_image $board"
	done
	echo "${devices[0]}" > "$work/sysinfo/board_name"
	find_mtd_index() {
		local i
		for i in "${!parts[@]}"; do
			if [[ ${parts[i]} == "$1" ]]; then echo "$i"; break; fi
		done
	}
	parts=(u-boot others parameter_tags wlan usercfg middle kernel1 kernel2 osgi1 osgi2 plugin_data)
	echo 0 > "$work/mtd/mtd6/flags"
	echo 0 > "$work/mtd/mtd7/flags"
	if platform_check_image "$image"; then exit 1; fi
	parts=(u-boot others parameter_tags wlan usercfg middle kernel ubi)
	if platform_check_image "$image"; then exit 1; fi
	echo 0x400 > "$work/mtd/mtd6/flags"
	if platform_check_image "$image"; then exit 1; fi
	echo 0x400 > "$work/mtd/mtd7/flags"
	platform_check_image "$image"
	[[ $CI_KERNPART == kernel && $CI_UBIPART == ubi ]]
	[[ $(identify_tar "$image" cat "$dir/kernel") == fit ]]
	[[ $(identify_tar "$image" cat "$dir/root") == squashfs ]]
	echo 'PASS platform_check_image, writable kernel + ubi, read-only maps rejected'

	# Let the NAND code select its write destinations and stream both members.
	sync() { :; }
	fw_printenv() { :; }
	nand_find_ubi() { [[ $1 == ubi ]] && echo ubi0; }
	nand_find_volume() {
		if [[ $1 == ubi0 && $2 == rootfs && -e $work/created ]]; then echo ubi0_3; fi
	}
	ubimkvol() {
		echo "ubimkvol $*" >> "$work/actions"
		if [[ $3 == rootfs ]]; then : > "$work/created"; fi
	}
	mtd() {
		cat > "$work/mtd6"
		echo "mtd $* $(wc -c < "$work/mtd6")" >> "$work/actions"
	}
	ubiupdatevol() {
		echo "ubiupdatevol $*" >> "$work/actions"
		cat > "$work/ubi0_3"
	}
	nand_do_upgrade_success() { exit 0; }
	nand_do_upgrade_failed() { exit 1; }
	CI_KERNPART=unset CI_UBIPART=unset
	platform_do_upgrade "$image"
)
diff -u - "$work/actions" <<EOF
mtd write - kernel 4096
ubimkvol /dev/ubi0 -N rootfs -s $root_size
ubimkvol /dev/ubi0 -N rootfs_data -m
ubiupdatevol /dev/ubi0_3 -s $root_size -
mtd write - kernel $kernel_size
EOF
cmp "$work/kernel" "$work/mtd6"
cmp "$work/root" "$work/ubi0_3"
echo 'PASS nand_do_upgrade, byte-identical mtd6 kernel and ubi0:rootfs, rootfs_data allocated'
