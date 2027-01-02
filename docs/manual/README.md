# ONUTik 实用配置手册

仓库：https://github.com/Enceka/ONUTik  ·  内核：https://github.com/Enceka/kernel-onutik

本手册面向基于 Airoha AN7581（如 HG5585F-CT）运行 ONUTik 的日常网络配置，重点涵盖 PON 拨号、IPv6 与 PPE 硬件卸载以及 NAT 类型排查（NAT4 / NAT1）。

> 硬件卸载前提：保持 RouterOS 软件 FastPath 关闭（`/ip/settings set allow-fast-path=no`），由内核 AN7581 PPE + WED/NPU 接管三层转发。

---

## 1. PON 拨号、VLAN 与 IPv4 NAT

1. 在 WebFig 顶栏进入 **PON** 页签，选择线路制式（`GPON` / `XG-PON` / `XGS-PON` / `EPON`）并填写运营商认证参数后应用，确认光路进入 `O5 Online` 且 OMCI/OAM 同步完成、`pon1` 链路为 `Up`。
2. 如运营商业务带 802.1Q VLAN，在 **PON** 页签的 VLAN 列表或 RouterOS `/interface/vlan` 中创建业务 VLAN（以下用 `<VID>` 占位，接口名示例 `pon1.<VID>`）：
   ```routeros
   /interface vlan add name=pon1.<VID> vlan-id=<VID> interface=pon1
   ```
3. 在对应 VLAN 接口（无 VLAN 时直接在 `pon1`）上创建 PPPoE Client（示例名称 `pppoe-out1`）：
   ```routeros
   /interface pppoe-client add name=pppoe-out1 interface=pon1.<VID> \
       user=<PPPOE_USER> password=<PPPOE_PASS> add-default-route=yes use-peer-dns=yes disabled=no
   ```
4. 配置 IPv4 NAT 时，`masquerade` 的 `out-interface` 必须指向 **PPPoE 接口**（而非底层 `pon1` 或 `pon1.<VID>`）：
   ```routeros
   /ip firewall nat add chain=srcnat out-interface=pppoe-out1 action=masquerade
   ```

---

## 2. IPv6 配置与开启 IPv6 PPE 硬件卸载

### 2.1 获取前缀并在局域网分发

```routeros
/ipv6 settings set accept-router-advertisements=yes

/ipv6 dhcp-client add interface=pppoe-out1 request=prefix \
    pool-name=ipv6-pool pool-prefix-length=64 prefix-hint=::/60 \
    use-peer-dns=yes add-default-route=yes disabled=no

/ipv6 address add from-pool=ipv6-pool interface=bridge advertise=yes
```

待 `/ipv6/dhcp-client` 状态变为 `bound` 后，`bridge` 下终端即可通过 SLAAC 获取 `/64` 公网 IPv6 地址。

### 2.2 激活 IPv6 连接跟踪以启用 PPE 硬件卸载

AN7581 PPE 依赖 Linux `nf_conntrack` 学习三层转发流。RouterOS 在 `/ip/firewall/connection/tracking` 为默认 `enabled=auto` 且 `/ipv6/firewall/filter` 为空时，会自动关闭 IPv6 连接跟踪（`active-ipv6=false`），导致 IPv6 流量全部走 CPU 软转发。

添加一条基础状态放行规则（或将 conntrack 显式设为 `enabled=yes`）即可立即激活 IPv6 PPE 硬件卸载：

```routeros
/ipv6 firewall filter
add chain=forward connection-state=established,related action=accept comment="enable IPv6 conntrack for PPE offload"
```

验证方法：
- `/ip/firewall/connection/tracking/print` 中 `active-ipv6` 变为 `yes`。
- 在 WebFig **NPU Offload** 页签进行 IPv6 大流量测速，`PPE hardware flows` 出现 `IPv6` `BND` 流表，CPU SoftIRQ 占用降至 1% 以下。

---

## 3. NAT1（Full Cone）配置与 NAT4 排查

仅配置单条 `action=masquerade` 时，Linux/RouterOS 默认表现为端口受限锥型（NAT3），端口冲突时会退化为对称型（NAT4）。

### 3.1 配置 NAT1（Endpoint-Independent NAT）

RouterOS 7 原生支持 `action=endpoint-independent-nat`（仅作用于 UDP，非 UDP 流量继续由后面的 `masquerade` 兜底）。保留原有的 `masquerade` 规则，在其**之前**插入一条 `dstnat` 和一条 `srcnat` 规则（将 `pppoe-out1` 替换为实际拨号接口名）：

```routeros
/ip firewall nat
add chain=dstnat protocol=udp in-interface=pppoe-out1 \
    action=endpoint-independent-nat randomise-ports=no place-before=0
add chain=srcnat protocol=udp out-interface=pppoe-out1 \
    action=endpoint-independent-nat randomise-ports=no place-before=0
```

执行 `/ip/firewall/nat/print` 确认规则顺序与状态（两条 `endpoint-independent-nat` 位于 `masquerade` 之前，且不带 `I` invalid 标志）：

```routeros
 0 chain=srcnat action=endpoint-independent-nat randomise-ports=no protocol=udp out-interface=pppoe-out1
 1 chain=dstnat action=endpoint-independent-nat randomise-ports=no protocol=udp in-interface=pppoe-out1
 2 chain=srcnat action=masquerade out-interface=pppoe-out1
```

> 若通过 WebFig 添加，也可先添加两条规则，再拖拽到 `masquerade` 规则上方。

注意事项：
- **与 AN7581 PPE 兼容**：PPE 按精确五元组绑定已双向建链的硬件流表；来自新外部对端的入站 UDP 首包未命中 FOE 时会上送内核，由 `dstnat` 的 `endpoint-independent-nat` 完成映射并转发至内网终端。
- **防火墙配合**：如果配置了严格的 `/ip/firewall/filter` `forward` 链丢弃规则，需放行 `connection-nat-state=dstnat` 的入站转发，否则外部主动回包会被拦截。
- **按需启用 UPnP**（供支持 IGD 的客户端自动映射端口）：
  ```routeros
  /ip upnp set enabled=yes
  /ip upnp interfaces add interface=pppoe-out1 type=external
  /ip upnp interfaces add interface=bridge type=internal
  ```

### 3.2 配置后仍为 NAT4 的排查

1. **检查客户端代理分流**：测试终端若开启了 TUN/透明代理，STUN 探测包可能绕过了路由器直出链路，需关闭代理或对测试流量直连后再测。
2. **检查运营商外层 CGNAT**：执行 `/ip address print where interface=pppoe-out1` 查看拨号地址。
   - 若为 `100.64.0.0/10`（CGNAT），只要运营商外层 CGNAT 本身采用全锥映射/过滤（EIM + EIF），按 3.1 配置后**同样可直接达成 NAT1**；
   - 若运营商外层 CGNAT 本身为对称型 NAT，则路由器侧完成后外网 IPv4 检测仍会表现为 NAT4，此时需向运营商申请公网 IPv4，或优先使用已下发的无 NAT 公网 IPv6。
