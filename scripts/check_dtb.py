#!/usr/bin/env python3
"""Audit RAMBoot properties after phandle resolution by dtc."""
import re
import subprocess
import sys

tree = subprocess.check_output(
    ['dtc', '-q', '-I', 'dtb', '-O', 'dts', sys.argv[1]], text=True)
names = re.findall(r'^\s*ros-name\s*=\s*"([^"]+)";', tree, re.M)
if not names or len(names) != len(set(names)):
    sys.exit('Missing or duplicate ros-name')
handles = {int(h, 0) for h in re.findall(
    r'^\s*(?:linux,)?phandle = <(\w+)>;', tree, re.M)}
for prop in ('memory-region', 'nvmem-cells'):
    for value in re.findall(rf'^\s*{prop}\s*(=[^;]*);', tree, re.M):
        cells = re.fullmatch(r'=\s*<([^>]+)>', value)
        if not cells or any(int(h, 0) not in handles for h in cells[1].split()):
            sys.exit(f'Invalid {prop} {value}')
print('DTB ros-name:', ', '.join(sorted(names)))

if 'fiberhome,hg5585f-ct' in tree:
    def prop(node, name, kind='s'):
        return subprocess.check_output(
            ['fdtget', '-t', kind, sys.argv[1], node, name], text=True).strip()

    npu = '/soc/npu@1e900000'
    binary = '/reserved-memory/npu-binary@84000000'
    pkt = '/reserved-memory/npu-pkt@94000000'
    ba = '/reserved-memory/npu-ba@95000000'
    wifi = '/soc/pcie@1fc20000/pcie@0,0/wifi@0,0'
    eth = '/soc/ethernet@1fb50000'

    def handles_for(*nodes):
        return ' '.join(prop(node, 'phandle', 'x') for node in nodes)

    firmware = ' '.join(f'airoha/en7581_MT7916_npu_{part}.bin'
                        for part in ('rv32', 'data'))
    if (prop(npu, 'status') != 'okay' or
            prop(npu, 'firmware-name') != firmware or
            prop(npu, 'memory-region-names') != 'binary pkt ba' or
            prop(npu, 'memory-region', 'x') != handles_for(binary, pkt, ba) or
            prop(pkt, 'reg', 'x') != '0 94000000 0 1000000' or
            prop(ba, 'reg', 'x') != '0 95000000 0 200000' or
            any(prop(node, 'no-map', 'x') for node in (pkt, ba)) or
            prop(wifi, 'airoha,npu', 'x') != handles_for(npu) or
            prop(wifi, 'airoha,eth', 'x') != handles_for(eth) or
            prop(eth, 'airoha,wed', 'x') != handles_for(
                '/soc/wed@1fa02000', '/soc/wed@1fa03000') or
            prop(binary, 'reg', 'x') != '0 84000000 0 a00000' or
            prop(npu, 'airoha,npu-mt7916-rx', 'x')):
        sys.exit('Invalid HG5585F-CT NPU firmware or memory configuration')
    print('DTB MT7916 NPU enabled with binary, pkt, ba and PCIe1 WED links')

    partitions = '/soc/nand-controller@1fa11000/nand@0/partitions'
    bl2 = partitions + '/partition@0'
    ubi = partitions + '/partition@20000'
    factory = ubi + '/volumes/ubi-volume-factory'
    eeprom = factory + '/eeprom@1000'
    args = prop('/chosen', 'bootargs').split()
    readonly = subprocess.check_output(
        ['fdtget', '-p', sys.argv[1], ubi], text=True).split()
    if (prop(bl2, 'label') != 'bl2' or prop(bl2, 'reg', 'x') != '0 20000' or
            prop(bl2, 'read-only', 'x') or prop(ubi, 'label') != 'ubi' or
            prop(ubi, 'reg', 'x') != '20000 0' or
            ('read-only' in readonly) != ('ponros.persist=0' in args) or
            prop(factory, 'volname') != 'factory' or
            prop(eeprom, 'reg', 'x') != '1000 1000' or
            prop(wifi, 'nvmem-cells', 'x') != handles_for(eeprom) or
            prop(wifi, 'nvmem-cell-names') != 'eeprom'):
        sys.exit('Invalid BL2, UBI or factory EEPROM layout')
    print('DTB BL2 read-only, factory EEPROM OK, UBI',
          'read-only' if 'read-only' in readonly else 'writable')

    i2c = '/soc/i2c0@1fbf8000'
    bosa = i2c + '/optical-front-end@51'
    pcs = '/soc/pcs@1fa08000'
    xpon = '/soc/ethernet@1fb64000'
    gdm2 = eth + '/ethernet@2'
    calibration = factory + '/calibration@0'
    serial = factory + '/pon-serial@2010'
    mac = factory + '/mac-address@2000'
    if (any(prop(node, 'status') != 'okay'
            for node in (i2c, bosa, pcs, xpon, gdm2)) or
            prop(i2c, 'clocks', 'x') != handles_for('/soc/i2cclock') or
            prop('/soc/i2cclock', 'status') != 'okay' or
            prop(bosa, 'reg', 'x') != '51' or
            prop(bosa, 'tx-disable-gpios', 'x').split()[1:] != ['26', '0'] or
            prop(bosa, 'nvmem-cells', 'x') != handles_for(calibration) or
            prop(xpon, 'optical-front-end', 'x') != handles_for(bosa) or
            prop(xpon, 'data-path', 'x') != handles_for(gdm2) or
            prop(xpon, 'nvmem-cells', 'x') != handles_for(serial) or
            any(prop(node, 'pcs-handle', 'x') != handles_for(pcs)
                for node in (xpon, gdm2)) or
            prop(gdm2, 'airoha,pon-data-path', 'x') or
            prop(gdm2, 'ros-name') != 'pon1' or
            prop(gdm2, 'nvmem-cells', 'x') != handles_for(mac) or
            prop(calibration, 'reg', 'x') != '0 800' or
            prop(mac, 'reg', 'x') != '2000 6' or
            prop(serial, 'reg', 'x') != '2010 8'):
        sys.exit('Invalid HG5585F-CT PON wiring or factory cells')
    print('DTB PON I2C0 BOSA, PCS, xPON, GDM2 pon1 and factory cells OK')
