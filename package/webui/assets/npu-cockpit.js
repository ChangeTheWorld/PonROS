(() => {
  "use strict";
  const hash = "#NPU_Offload";
  const root = document.createElement("div");
  root.id = "npu-cockpit-root";
  root.hidden = true;
  const $ = (selector) => root.querySelector(selector);
  const esc = (value) =>
    String(value ?? "").replace(
      /[&<>"']/g,
      (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c],
    );
  const fmt = (n, d = 1) =>
    Number.isFinite(n)
      ? n.toLocaleString("en-US", { minimumFractionDigits: d, maximumFractionDigits: d })
      : "—";
  const pct = (used, total) => (total ? (100 * used) / total : null);
  const mbps = (n) => `${fmt(n)} Mbps`;
  const chip = `<svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.7" aria-hidden="true"><rect x="5" y="5" width="14" height="14" rx="3"/><path d="M9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3M9 9h6v6H9z"/></svg>`;
  let active = false,
    standalone = false,
    interval = 3,
    timer,
    controller,
    auth = "",
    pending,
    busy = false;
  let status = {},
    data = {},
    flows = { entries: [] },
    history = [],
    selected = "",
    selectedLabel = "",
    mode = "clients",
    mergeDevices = (() => {
      try {
        return localStorage.getItem("npu-merge-devices") !== "0";
      } catch {
        return true;
      }
    })(),
    metric = 0;
  const metrics = [
    ["Total", "Hardware", "Mbps"],
    ["Total", "Hardware", "Kpps"],
    ["PSE", "CPU", "%"],
  ];
  const segments = (name, labels) =>
    `<div class="segments" data-group="${name}">${labels.map((label, i) => `<button aria-pressed="${i === 0}">${label}</button>`).join("")}</div>`;
  const switches = [
    ["npu-enable", "PPE Hardware Offload", "offload_enable", "set_offload"],
    ["npu-wifi-enable", "Wi-Fi Offload", "wifi_offload_enable", "set_wifi_offload"],
    ["npu-l2-enable", "L2 Bridge Offload", "l2_offload_enable", "set_l2_offload"],
    ["npu-peer-enable", "Wi-Fi Peer Offload", "wifi_peer_enable", "set_wifi_peer_offload"],
  ];
  function init() {
    root.innerHTML = `<div class="npu-wrap">
 <div class="titlebar"><div class="brand">${chip}<strong>NPU Offload</strong><span id="npu-device"></span></div>
 <div class="tools"><span id="npu-live" role="status">Connecting…</span>
 <select aria-label="Polling interval" id="npu-poll"><option value="2">2s</option><option value="3" selected>3s</option><option value="5">5s</option><option value="10">10s</option><option value="0">Pause</option></select>
 ${standalone ? '<a href="/webfig/">Open WebFig ↗</a>' : '<a class="d-lg-none" href="#WebFig">Open WebFig</a>'}</div></div>
 <div class="npu-panel controls"><div id="npu-system"></div><div class="tools">
 ${switches.map(([id, label]) => `<button id="${id}" role="switch" aria-checked="false" disabled><i></i>${label}</button>`).join("")}
 <label>Min Pkts <select id="npu-min" disabled>${[1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1000].map((n) => `<option>${n}</option>`).join("")}</select></label>
 <button id="npu-flush" disabled>Flush Flow Table</button></div></div>
 <div id="npu-message" role="alert"></div>
 <div class="kpis"></div>
 <div class="plots">
 <section class="npu-panel"><div class="npu-row"><h2>Forwarding paths</h2><div class="tools"><button id="npu-merge" type="button" aria-pressed="${mergeDevices}" title="Merge IPv4, IPv6 and L2B entries of the same device">Merge devices</button>${segments("mode", ["Clients", "SoC ports"])}</div></div><div class="diagram"></div></section>
 <section class="npu-panel"><div class="npu-row"><h2>Live trend</h2><select id="npu-metric" aria-label="Trend metric"><option>Throughput (Mbps)</option><option>Packet rate (Kpps)</option><option>Buffer & CPU (%)</option></select></div>
 <div class="trend"></div></section></div>
 <section class="npu-panel"><div class="npu-row"><h2 id="npu-matrix-title">PSE queues</h2><small id="npu-matrix-sub">Input / Output · Drops</small></div><div class="matrix"></div><div class="radios"></div></section>
 <section class="npu-panel"><div class="npu-row"><div><h2 id="npu-flows-title">PPE hardware flows</h2> <small class="counts"></small></div><div class="tools">
 <button class="clear" hidden></button><input id="npu-search" type="search" placeholder="Search flows" aria-label="Search flows">${segments("filter", ["BND only", "All"])}</div></div>
 <div class="npu-scroll"><table><thead><tr>${["State", "Protocol", "Source → Destination", "NAT rewrite", "Egress", "Mbps", "Packets / Bytes"].map((h) => `<th>${h}</th>`).join("")}</tr></thead><tbody></tbody></table></div></section>
 </div><dialog aria-labelledby="npu-auth-title"><form><h2 id="npu-auth-title">RouterOS admin</h2><p role="alert"></p>
 <label>Username<input name="user" value="admin" autocomplete="username" required></label>
 <label>Password<input type="password" name="password" autocomplete="current-password" autofocus></label>
 <div class="tools"><button type="button">Cancel</button><button type="submit">Sign in & apply</button></div></form></dialog>`;
    $("#npu-poll").onchange = (e) => {
      interval = Number(e.target.value);
      restart();
    };
    $("#npu-metric").onchange = (e) => {
      metric = e.target.selectedIndex;
      chart();
    };
    $("#npu-search").oninput = table;
    for (const [id, , field, action] of switches)
      $("#" + id).onclick = () => control({ action, enabled: !status[field] });
    $("#npu-flush").onclick = () => control({ action: "flush" });
    $("#npu-min").onchange = (e) => control({ action: "set_min_pkts", value: Number(e.target.value) });
    $(".clear").onclick = () => select("");
    $("#npu-merge").onclick = () => {
      mergeDevices = !mergeDevices;
      $("#npu-merge").setAttribute("aria-pressed", String(mergeDevices));
      try {
        localStorage.setItem("npu-merge-devices", mergeDevices ? "1" : "0");
      } catch {}
      selected = "";
      selectedLabel = "";
      topology();
      table();
    };
    root.querySelectorAll(".segments").forEach(
      (group) =>
        (group.onclick = (e) => {
          if (e.target.tagName !== "BUTTON") return;
          [...group.children].forEach((b) => b.setAttribute("aria-pressed", String(b === e.target)));
          if (group.dataset.group === "mode") {
            mode = e.target === group.firstChild ? "clients" : "soc";
            $("#npu-merge").hidden = mode === "soc";
            topology();
          } else table();
        }),
    );
    const dialog = $("dialog");
    $("dialog button").onclick = () => dialog.close();
    dialog.onclose = () => {
      if (dialog.open) return;
      $("form").reset();
      pending = null;
      controls();
    };
    $("form").onsubmit = (e) => {
      e.preventDefault();
      const fields = new FormData(e.target);
      auth =
        "Basic " +
        btoa(
          String.fromCharCode(...new TextEncoder().encode(fields.get("user") + ":" + fields.get("password"))),
        );
      const retry = pending;
      dialog.close();
      retry?.();
    };
    render();
  }

  async function api(path, signal, action) {
    const headers = {};
    if (auth || action) headers.Authorization = auth || "Basic " + btoa("admin:");
    if (action) headers["Content-Type"] = "application/json";
    const response = await fetch(`http://${location.hostname}:8088/api/${path}`, {
      method: action ? "POST" : "GET",
      signal,
      headers,
      body: JSON.stringify(action),
      cache: "no-store",
    });
    if (!response.ok) throw new Error(String(response.status));
    return response.json();
  }
  function controls() {
    const isZte = status.platform === "zte" || data.platform === "zte";
    const min = $("#npu-min");
    for (const [id, label, field] of switches) {
      const button = $("#" + id);
      const showLabel = isZte && id === "npu-enable" ? "NNP Hardware Offload" : label;
      if (button.textContent !== showLabel) button.innerHTML = `<i></i>${showLabel}`;
      button.hidden = isZte && status[field] == null;
      button.setAttribute("aria-checked", String(!!status[field]));
      const ro = isZte && id === "npu-enable" && status.offload_writable === false;
      button.disabled = busy || status[field] == null || ro;
    }
    const flush = $("#npu-flush");
    const flushRo = isZte && status.offload_writable === false;
    flush.hidden = flushRo;
    flush.disabled = busy || status.offload_enable == null || flushRo;
    min.parentElement.hidden = isZte && status.offload_min_pkts == null;
    min.disabled = busy || status.offload_min_pkts == null;
    if (status.offload_min_pkts != null) {
      const v = String(status.offload_min_pkts);
      if (![...min.options].some((o) => o.value === v)) min.add(new Option(v, v));
      min.value = v;
    }
  }
  async function control(action) {
    if (busy || !action) return;
    busy = true;
    controls();
    const dialog = $("dialog");
    $("#npu-message").textContent = "";
    try {
      const updated = await api("control", undefined, action);
      Object.assign(status, updated);
      dialog.close();
      restart();
    } catch (error) {
      if (error.message === "401" && active) {
        if (!firmware && !pon) promptLogin(() => control(action));
      } else {
        dialog.close();
        $("#npu-message").textContent =
          "PPE update failed. Check the router connection and debugfs controls.";
      }
    } finally {
      busy = false;
      controls();
    }
  }
  function restart() {
    clearTimeout(timer);
    controller?.abort();
    controller = null;
    if (!active || document.hidden) return;
    if (pon) return pollPon();
    if (firmware) return refreshFirmware();
    if (!interval) {
      $("#npu-live").textContent = "Paused";
      return;
    }
    poll();
  }
  async function poll() {
    const current = (controller = new AbortController());
    const timeout = setTimeout(() => current.abort(), 12000);
    try {
      const results = await Promise.all(
        ["status", "telemetry", "flows"].map((path) => api(path, current.signal)),
      );
      if (current !== controller || current.signal.aborted) return;
      [status, data, flows] = results;
      const cpu = data.cpu?.[0]?.busy;
      const hasTotal = data.mmio || data.platform === "zte";
      if (history.at(-1)?.time > data.timestamp_ms) history = [];
      if (history.at(-1)?.time !== data.timestamp_ms) {
        history.push({
          time: data.timestamp_ms,
          pairs: [
            [hasTotal ? data.mbps : null, data.ppe?.hw_bytes == null ? null : data.hw_mbps],
            [hasTotal ? data.kpps : null, data.ppe?.hw_packets == null ? null : data.hw_kpps],
            [watermark(), cpu],
          ],
        });
        if (history.length > 60) history.shift();
      }
      render();
      $("#npu-live").textContent = "Live · " + new Date().toLocaleTimeString();
    } catch {
      if (current === controller) $("#npu-live").textContent = "Disconnected";
    } finally {
      clearTimeout(timeout);
      if (current === controller && active && interval && !document.hidden)
        timer = setTimeout(poll, interval * 1000);
    }
  }
  function watermark() {
    if (data.platform === "zte" && data.ppe?.zcam_used != null) return pct(data.ppe.zcam_used, 4096);
    return data.pse ? pct(data.pse.used, data.pse.used + data.pse.free) : null;
  }
  const bar = (n) => `<div class="npu-bar"><i style="width:${Math.min(n || 0, 100)}%"></i></div>`;
  function render() {
    const s = status,
      t = data,
      p = t.ppe || {},
      isZte = s.platform === "zte" || t.platform === "zte",
      hasTotal = t.mmio || isZte,
      cpu = t.cpu?.[0],
      ports = t.pse?.ports || [];
    const stalled = ports[7]?.iq >= 120 && ports[7].oq === 0;
    $("#npu-device").textContent = [s.identity || s.hostname, s.soc, s.model].filter(Boolean).join(" · ");
    const accounting = p.ifc_total == null ? "" :
      " · IFC " + p.ifc_used + "/" + p.ifc_total + " · TDMA uncounted " + p.tdma_uncounted;
    const rawSensors = (t.temperatures || s.temperatures || []).filter((sensor) => sensor.temp_mc != null);
    const nameTotals = new Map();
    for (const sensor of rawSensors) nameTotals.set(sensor.name, (nameTotals.get(sensor.name) || 0) + 1);
    const nameSeen = new Map();
    const sensors = rawSensors.map((sensor) => {
      const total = nameTotals.get(sensor.name) || 1;
      const idx = (nameSeen.get(sensor.name) || 0) + 1;
      nameSeen.set(sensor.name, idx);
      const label = total > 1 ? `${sensor.name} #${idx}` : sensor.name;
      return esc(label) + " " + fmt(sensor.temp_mc / 1000) + " °C";
    });
    if (!sensors.length && s.temp_mc != null) sensors.push(fmt(s.temp_mc / 1000) + " °C");
    const woeBadge = s.wifi_woe?.lease ? " · Wi-Fi WOE" : "";
    const npuBadge = isZte
      ? `<b class="${s.nnp ? "green" : "amber"}">NNP ${s.nnp ? "Online" + woeBadge : "offline"}</b>`
      : `<b class="${s.npu && s.wdt_cores === 8 ? "green" : "amber"}">NPU ${s.npu ? `${s.wdt_cores}/8 RV32` : "offline"}</b>`;
    const metaParts = [
      ...sensors,
      ...(s.cpu_khz ? [fmt(s.cpu_khz / 1000, 0) + " MHz"] : []),
      ...(s.fastpath != null ? ["FastPath " + (s.fastpath ? "on" : "off")] : []),
    ];
    $("#npu-system").innerHTML = `${npuBadge}
 ${s.sha256 ? `<code title="${esc(s.firmware)}">SHA-256 ${esc(s.sha256)}</code>` : ""}
 ${metaParts.join(" · ")}`;
    $("#npu-matrix-title").textContent = isZte ? "NNP subsystems" : "PSE queues";
    $("#npu-matrix-sub").textContent = isZte ? "ZCAM · L2BR · WOE · PPPoE" : "Input / Output · Drops";
    $("#npu-flows-title").textContent = isZte ? "NNP hardware flows" : "PPE hardware flows";
    controls();
    const drops = t.mmio
      ? ports.reduce((n, q) => n + (q.drops || 0), 0) + (t.gdm || []).reduce((n, g) => n + g.rx_drop + g.tx_drop, 0)
      : null;
    const card = (color, title, value, unit, line, sub, progress) =>
      `<section class="npu-panel ${color}"><h2>${title}</h2><div class="value">${value} <small>${unit}</small></div><div>${line}</div>${bar(progress)}<small>${sub}</small></section>`;
    const qdma = (t.qdma || [])
      .map((q, i) => (q?.total ? `Q${i} ${fmt(pct(q.used, q.total))}% · WRED ${q.wred ? "on" : "off"}` : ""))
      .filter(Boolean);
    const woe = t.wifi_woe || s.wifi_woe || {};
    const l2br = t.l2br || s.l2br || {};
    $(".kpis").innerHTML = [
      card(
        "green",
        "Total throughput",
        fmt(hasTotal ? t.mbps : null),
        "Mbps",
        `${fmt(t.ratio)}% offloaded`,
        `Hardware · ${mbps(p.hw_bytes == null ? null : t.hw_mbps)}`,
        t.ratio,
      ),
      card(
        "blue",
        isZte ? "NNP bound flows" : "PPE bound flows",
        fmt(p.bound_flows, 0),
        "BND",
        `IPv4 ${fmt(p.ipv4_flows ?? flows.ipv4, 0)} · IPv6 ${fmt(p.ipv6_flows ?? flows.ipv6, 0)} · Wi-Fi ${fmt(p.wifi_flows ?? flows.wifi, 0)}<br>L2B ${fmt(p.l2_flows ?? s.l2_flows ?? flows.l2, 0)} · Wi-Fi Peer ${fmt(p.wifi_peer_flows ?? s.wifi_peer_flows ?? flows.wifi_peer, 0)}`,
        isZte
          ? `ZCAM ${fmt(p.zcam_used, 0)} · Up ${fmt(p.up_flows, 0)} · Down ${fmt(p.down_flows, 0)} · PPPoE ${fmt(p.pppoe_flows, 0)}`
          : `+${fmt(p.offload_adds, 0)} adds · −${fmt(p.offload_dels, 0)} dels · <span class="${p.offload_errs ? "rose" : ""}">${fmt(p.offload_errs, 0)} errors</span>${accounting}`,
        isZte ? pct(p.bound_flows, Math.max(p.bound_flows || 0, 1)) : pct(p.bound_flows, p.bound_flows + flows.unbound),
      ),
      isZte
        ? card(
            woe.tx_fault ? "rose" : "blue",
            "NNP tables & WOE",
            fmt(p.zcam_used, 0),
            "ZCAM",
            `VID key ${l2br.vid_key_active ? "on" : "off"} · L2BR ${fmt(l2br.fdb_hw, 0)} FDB · WOE ${woe.tx_on ? "on" : "off"}`,
            `${esc(woe.mode || "direct")} · ${fmt(woe.aps, 0)} APs · ${fmt(woe.stas, 0)} STAs`,
            pct(p.zcam_used, 4096),
          )
        : card(
            stalled ? "rose" : "blue",
            "PSE & QDMA SRAM",
            fmt(watermark()),
            "%",
            `${fmt(t.pse?.free, 0)} free pages · P7 ${stalled ? "stalled" : ports.length ? "clear" : "—"}`,
            qdma.join(" / ") || "QDMA unavailable",
            watermark(),
          ),
      card(
        "amber",
        "CPU load",
        fmt(cpu?.busy),
        "%",
        `<b class="${cpu?.softirq < 1 ? "green" : ""}">SoftIRQ ${fmt(cpu?.softirq, 2)}%</b>`,
        isZte
          ? `WOE ${fmt(woe.tx_reclaimed, 0)} reclaimed · <span class="${woe.tx_fault ? "rose" : ""}">${fmt(woe.tx_fault, 0)} faults</span>`
          : `<span class="${drops ? "rose" : ""}">${fmt(drops, 0)} hardware drops</span>`,
        cpu?.busy,
      ),
    ].join("");
    $(".matrix").innerHTML = isZte
      ? [
          ["ZCAM", "Flow table", `${fmt(p.zcam_used, 0)} / 4,096`, pct(p.zcam_used, 4096), `Up ${fmt(p.up_flows, 0)} · Down ${fmt(p.down_flows, 0)}`, "blue"],
          ["L2BR", "Hardware bridge", `${fmt(l2br.fdb_hw, 0)} FDB`, l2br.ppu_armed ? 100 : 0, `VID key ${l2br.vid_key_active ? "on" : "off"} · WAN P${l2br.active_wan_port ?? "—"}`, "blue"],
          ["WOE", "Wi-Fi offload", woe.lease ? "Armed" : "Idle", woe.tx_on ? 100 : 0, `${fmt(woe.aps, 0)} APs · ${fmt(woe.stas, 0)} STAs`, woe.tx_fault ? "rose" : "blue"],
          ["PPPoE", "WAN encap", `${fmt(p.pppoe_flows, 0)} flows`, p.pppoe_flows ? 100 : 0, `${fmt(t.nnp?.pending, 0)} sync pending`, t.nnp?.error ? "rose" : "blue"],
        ]
          .map(
            ([tag, sub, val, prog, foot, cls]) =>
              `<div class="${cls}"><b>${tag}</b> <small>${sub}</small><div>${val}</div>${bar(prog)}<small>${foot}</small></div>`,
          )
          .join("")
      : ports
          .map(
            ({ iq, oq, drops }, i) =>
              `<div class="${(i === 7 && stalled) || drops ? "rose" : iq + oq > 100 ? "amber" : "blue"}"><b>P${i}</b> <small>${["CDM1", "GDM1", "GDM2", "GDM3", "PPE1", "CDM2", "CDM3", "CDM4", "PPE2", "GDM4"][i]}</small><div>${iq} / ${oq}</div>${bar((iq + oq) / 1.28)}<small>${i === 7 ? (stalled ? "Stalled" : "Recycling") : fmt(drops, 0) + " drops"}</small></div>`,
          )
          .join("") || "<small>FE counters unavailable</small>";
    const radioDetails = (r) => {
      const details = [...(r.netdevs || [])];
      if (r.npu_rx?.authorized != null) details.push(r.npu_rx.authorized + " authorized");
      if (r.npu_rx?.ppe_learn != null) details.push(fmt(r.npu_rx.ppe_learn, 0) + " PPE learns");
      return details.length ? " · " + esc(details.join(" · ")) : "";
    };
    $(".radios").innerHTML = (t.radios || [])
      .map(
        (r) =>
          `<div><b>${esc(r.band || (r.frequency_mhz ? (r.frequency_mhz < 3000 ? "2.4 GHz" : r.frequency_mhz < 5925 ? "5 GHz" : "6 GHz") : r.name))}</b> ${esc([r.channel && "Ch " + r.channel, r.width].filter(Boolean).join(" · "))} <small>${r.station_count ?? r.clients ?? "—"} clients · ${fmt(r.aqm_drops, 0)} AQM drops${radioDetails(r)}</small></div>`,
      )
      .join("");
    topology();
    chart();
    table();
  }

  function select(key, label = "") {
    selected = key;
    selectedLabel = key ? label || key : "";
    topology();
    table();
  }
  function stripPort(ep) {
    return String(ep || "")
      .replace(/^\[([^\]]+)\].*$/, "$1")
      .replace(/^((?:[0-9a-fA-F]{1,4}:){7}[0-9a-fA-F]{1,4}):\d+$/, "$1")
      .replace(/^(\d+\.\d+\.\d+\.\d+):\d+$/, "$1");
  }
  function clientAddr(f) {
    if (f.client_ip) return f.client_ip;
    const natParts = (f.nat || "").split("->");
    const snat = natParts[0] && natParts[0] !== f.src;
    const dnat = natParts[1] && natParts[1] !== f.dst;
    const endpoint = snat || f.pse_port === "GDM2" ? f.src : dnat ? natParts[1] : f.pse_port === "GDM4" ? f.src : f.dst;
    return stripPort(endpoint) || f.client_mac || "";
  }
  function deviceId(f) {
    if (f.hostname) return "host:" + f.hostname.toLowerCase();
    if (f.client_mac) return "mac:" + f.client_mac.toLowerCase();
    const ip = clientAddr(f);
    return ip ? "ip:" + ip.toLowerCase() : "";
  }
  function client(f) {
    const id = deviceId(f);
    if (!id) return "";
    if (mergeDevices) return id;
    const fam = f.family || "Other";
    return `${id}|${fam}`;
  }
  function flowClients(f) {
    if (f.family !== "L2B") return [f];
    return ["src", "dst"].map((side) => ({
      family: f.family,
      hostname: f[side + "_hostname"],
      client_mac: f[side + "_mac"],
      client_ip: f[side],
    }));
  }
  function stackBadge(families) {
    const v4 = families.has("IPv4"),
      v6 = families.has("IPv6");
    const ip = v4 && v6 ? "v4+v6" : v6 ? "IPv6" : v4 ? "IPv4" : "";
    if (families.has("L2B")) return { text: ip ? ip + "·L2B" : "L2B", cls: "l2b" };
    return ip ? { text: ip, cls: v4 && v6 ? "dual" : v6 ? "v6" : "v4" } : null;
  }
  function topology() {
    const compact = matchMedia("(max-width: 650px)").matches;
    const soc = mode === "soc",
      t = data;
    $("#npu-merge").hidden = soc;
    const wifiActive = (t.ppe?.wifi_flows ?? flows.wifi) > 0;
    const hasWifi = wifiActive || t.radios?.length;
    const clients = new Map();
    let wifiRate = 0;
    for (const f of flows.entries) {
      const rate = (f.rate_bps ?? 0) / 1e6;
      const wireless = f.wifi ?? (f.band || f.egress === "Wi-Fi");
      const lane = f.state !== "BND" ? 2 : wireless ? 1 : 0;
      if (lane === 1) wifiRate += rate;
      const seen = new Set();
      for (const endpoint of flowClients(f)) {
        if (f.state !== "BND" && !endpoint.hostname && !endpoint.client_ip) continue;
        const key = client(endpoint);
        if (!key || seen.has(key)) continue;
        seen.add(key);
        if (!clients.has(key))
          clients.set(key, {
            key,
            label: endpoint.hostname || clientAddr(endpoint),
            rate: 0,
            count: 0,
            families: new Set(),
            paths: [null, null, null],
          });
        const item = clients.get(key);
        if (endpoint.hostname) item.label = endpoint.hostname;
        item.families.add(f.family);
        item.count++;
        item.rate += rate;
        item.paths[lane] += rate;
      }
    }
    const activeClients = [...clients.values()]
      .sort((a, b) => Number(b.key === selected) - Number(a.key === selected) || b.rate - a.rate || b.count - a.count)
      .slice(0, 5);
    const isZte = status.platform === "zte" || t.platform === "zte";
    const hasTotal = t.mmio || isZte;
    const lanes = [
      t.ppe?.hw_bytes != null ? t.hw_mbps : null,
      wifiRate,
      hasTotal ? Math.max(0, t.mbps - (t.hw_mbps || 0)) : null,
    ];
    const rate = (i) => (t.gdm?.[i] ? t.gdm[i].rx_mbps + t.gdm[i].tx_mbps : null);
    const { gdm1 = [], gdm2, gdm4 } = status.ethernet ?? {};
    const firstPort = Number(gdm1[0]?.slice(5));
    const switchPorts = gdm1.length > 1 && gdm1.every((name, i) => name === "ether" + (firstPort + i))
      ? gdm1[0] + "–" + (firstPort + gdm1.length - 1)
      : gdm1.join(", ");
    const left = soc
      ? isZte
        ? [
            ["PON1", "XG-PON · eth1", t.mbps],
            ["LAN", "ether1–ether4", t.mbps],
          ]
        : [
            ["GDM1", switchPorts ? "Switch · " + switchPorts : "Switch", rate(0)],
            ...(gdm2 || t.gdm?.[1]?.rx || t.gdm?.[1]?.tx ? [["GDM2", "PON · pon1", rate(1)]] : []),
            ...(gdm4 ? [["GDM4", "2.5G · " + gdm4, rate(3)]] : []),
          ]
      : [[flows.entries.some((f) => f.family === "L2B") ? "LAN / WAN" : "WAN", mbps(hasTotal ? t.mbps : null), t.mbps]];
    const center = soc
      ? isZte
        ? [
            ["NNP ZCAM", mbps(lanes[0])],
            ["L2 Bridge", `${fmt(t.l2br?.fdb_hw, 0)} FDB`],
            ["Wi-Fi WOE", t.wifi_woe?.lease ? "Armed" : "Idle"],
          ]
        : [
            ["PPE1 + PPE2", mbps(lanes[0])],
            ["PSE + QDMA", fmt(watermark()) + "% used"],
            ["RV32 NPU", `${status.wdt_cores ?? "—"} / 8 cores`],
          ]
      : [
          [isZte ? "NNP fast path" : "PPE fast path", mbps(lanes[0])],
          [isZte ? "Wi-Fi WOE" : "Wi-Fi NPU", hasWifi ? mbps(lanes[1]) : "No radio"],
          ["CPU slow path", mbps(lanes[2])],
        ];
    const wifiPort = flows.entries.find(
      (f) => f.wifi && (f.pse_port === "GDM3" || f.pse_port === "CDM4"),
    )?.pse_port;
    const wifiNode =
      wifiPort === "CDM4"
        ? ["CDM4", "P7 · Wi-Fi"]
        : wifiPort === "GDM3"
          ? ["GDM3", "P3 · WED Wi-Fi"]
          : [isZte ? "Wi-Fi WOE" : "Wi-Fi NPU", wifiActive ? mbps(lanes[1]) : "Idle"];
    const right = soc
      ? isZte
        ? [
            ["NNP", `${fmt(t.ppe?.bound_flows, 0)} flows`],
            ["CPU", fmt(t.cpu?.[0]?.busy) + "% load"],
            ...(hasWifi || t.wifi_woe?.lease ? [wifiNode] : []),
          ]
        : [
            ["CDM1", "P0"],
            ["CPU", fmt(t.cpu?.[0]?.busy) + "% load"],
            ["CDM2", "P5"],
            ...(hasWifi ? [wifiNode] : []),
          ]
      : activeClients.map((c) => [c.label, mbps(c.rate), c.key, stackBadge(c.families), c.count]);
    const colors = soc ? ["green", "blue", "blue"] : ["green", "blue", "amber"];
    const paths = [],
      nodes = [];
    const gap = compact ? 34 : 80;
    const step = 144 + gap;
    const height = compact ? 382 : 280;
    const y = (i, n) => height / 2 + (i - (n - 1) / 2) * Math.min(compact ? 116 : 84, (height - 16) / n);
    function link(x, a, b, color, speed, dim) {
      const d = `M${x} ${a} C${x + gap / 2} ${a} ${x + gap / 2} ${b} ${x + gap} ${b}`;
      paths.push(
        `<g class="${color}" opacity="${dim ? 0.12 : 1}"><path d="${d}" class="wire"/>${speed > 0 ? `<path d="${d}" class="stream" style="animation-duration:${2.2 / (1 + Math.log10(1 + speed))}s"/>` : ""}</g>`,
      );
    }
    left.forEach((l, i) =>
      center.forEach((_, j) => {
        if (soc && j === 2 && !hasWifi) return;
        const chosen = clients.get(selected);
        link(
          144,
          y(i, left.length),
          y(j, 3),
          colors[j],
          soc ? Math.min(l[2], [lanes[0], l[2], lanes[1]][j]) : chosen ? chosen.paths[j] : lanes[j],
          !soc && chosen && chosen.paths[j] == null,
        );
      }),
    );
    right.forEach((r, i) => {
      if (soc) {
        if (i !== 1)
          link(
            step + 144,
            y(0, 3),
            y(i, right.length),
            colors[0],
            Math.min(lanes[0], [rate(0), 0, rate(3), lanes[1]][i]),
          );
        const j = [1, 1, 1, 2][i];
        link(step + 144, y(j, 3), y(i, right.length), colors[j], [rate(0), lanes[2], rate(3), lanes[1]][i]);
      } else {
        const c = clients.get(r[2]);
        c.paths.forEach((v, j) => {
          if (v != null)
            link(step + 144, y(j, 3), y(i, right.length), colors[j], v, selected && selected !== c.key);
        });
      }
    });
    if (!right.length) right.push(["No active clients", ""]);
    [left, center, right].forEach((list, col) =>
      list.forEach(([label, sub, key, badge, count], i) => {
        const clickable = !soc && col === 2 && key;
        const highlight = wifiActive && (soc ? col === 2 && i === 3 : col === 1 && i === 1);
        const full = String(label);
        const tip = badge ? `${full} (${badge.text}, ${count} flows)` : full;
        const pickLabel = badge && !mergeDevices ? `${full} · ${badge.text}` : full;
        const tagWidth = badge?.text.length > 5 ? 63 : 38;
        const subMarkup = badge
          ? `<rect class="tag-bg tag-${badge.cls}" x="8" y="25" rx="4" width="${tagWidth}" height="14"/><text class="tag-txt tag-${badge.cls}" x="${8 + tagWidth / 2}" y="35">${esc(badge.text)}</text><text class="caption right" x="134" y="35">${esc(sub)}</text>`
          : `<text class="caption" x="72" y="35">${esc(sub)}</text>`;
        nodes.push(
          `<g transform="translate(${col * step} ${y(i, list.length) - 23})" class="${col === 1 ? colors[i] : ""} ${highlight || (clickable && key === selected) ? "picked" : ""}" ${clickable ? `role="button" tabindex="0" data-client="${esc(key)}" data-label="${esc(pickLabel)}"` : ""}><title>${esc(tip)}</title><rect x="1" y="1" rx="7" width="142" height="44"/><text x="72" y="18">${esc(full.length > 17 ? full.slice(0, 16) + "…" : full)}</text>${subMarkup}</g>`,
        );
      }),
    );
    $(".diagram").innerHTML =
      `<svg viewBox="0 0 ${2 * step + 144} ${height}" aria-label="Forwarding topology">${paths.join("")}${nodes.join("")}</svg>`;
    $(".diagram")
      .querySelectorAll("[data-client]")
      .forEach((el) => {
        el.onclick = () =>
          select(el.dataset.client === selected ? "" : el.dataset.client, el.dataset.label || "");
        el.onkeydown = (e) => {
          if (["Enter", " "].includes(e.key)) {
            e.preventDefault();
            el.onclick();
          }
        };
      });
  }

  function chart() {
    const rows = history.map((h) => h.pairs[metric]);
    const max = metric === 2 ? 100 : Math.max(1, Math.ceil(Math.max(0, ...rows.flat()) * 1.1));
    const [a, b, unit] = metrics[metric];
    let svg = "";
    for (let i = 0; i <= 4; i++) {
      const y = 16 + i * 46;
      svg += `<path class="gridline" d="M52 ${y}H510"/><text x="44" y="${y + 4}" text-anchor="end">${fmt((max * (4 - i)) / 4, max < 10 ? 2 : 0)}</text>`;
    }
    for (let j = 0; j < 2; j++) {
      const color = j === 0 ? "blue" : metric === 2 ? "amber" : "green";
      let d = "",
        first,
        prev;
      rows.forEach((r, i) => {
        if (r[j] == null) return;
        const x = 52 + (458 * i) / 59,
          y = 200 - (184 * r[j]) / max;
        if (!prev) {
          first = x;
          d = `M${x} ${y}`;
        } else {
          const mid = (prev.x + x) / 2;
          d += `C${mid} ${prev.y} ${mid} ${y} ${x} ${y}`;
        }
        prev = { x, y };
      });
      if (prev)
        svg += `<g class="${color}"><defs><linearGradient id="npu-fill${j}" x2="0" y2="1"><stop stop-color="currentColor" stop-opacity=".22"/><stop offset="1" stop-color="currentColor" stop-opacity=".01"/></linearGradient></defs><path d="${d}V200H${first}Z" fill="url(#npu-fill${j})"/><path d="${d}" stroke="currentColor" stroke-width="2.5" fill="none"/><circle cx="${prev.x}" cy="${prev.y}" r="3" fill="currentColor"/></g>`;
    }
    $(".trend").innerHTML =
      `<div class="npu-row"><b class="blue">${a} · ${fmt(rows.at(-1)?.[0])} ${unit}</b><b class="${metric === 2 ? "amber" : "green"}">${b} · ${fmt(rows.at(-1)?.[1])} ${unit}</b></div><svg viewBox="0 0 520 230">${svg}<text x="52" y="224">${rows.length} / 60 samples</text><text x="510" y="224" text-anchor="end">${rows.length > 1 ? fmt((history.at(-1).time - history[0].time) / 1000, 0) + " s elapsed" : ""}</text></svg>`;
  }

  function flowCells(f) {
    if (f.family === "L2B") {
      const endpoints = flowClients(f).map(({ hostname, client_ip, client_mac }) => {
        const name = hostname ? `<b class="blue">${esc(hostname)}</b> ` : "";
        return `<span title="${esc(client_mac)}">${name}${esc(client_ip || client_mac)}</span>`;
      });
      const tags = f.vlan.filter(Boolean).map((tci) => tci & 4095);
      const vlan = tags.length ? `<small>VLAN ${tags.join(" / ")}</small>` : "";
      return `<td><b class="l2b">L2B</b>${vlan}</td><td>${endpoints.join(" → ")}</td>`;
    }
    const name = f.hostname ? `<b class="blue">${esc(f.hostname)} </b>` : "";
    const kind = f.wifi_peer ? "Wi-Fi peer" : f.l2 ? "L2 bridge" : f.proto;
    const signal = [f.band, f.rssi && f.rssi + " dBm"].filter(Boolean).join(" ");
    return `<td>${esc(kind)} <small>${esc(f.family)}</small></td><td>${name}${esc(f.src)} → ${esc(f.dst)}<small>${esc(signal)}</small></td>`;
  }
  function table() {
    const bnd = $('[data-group="filter"] button').getAttribute("aria-pressed") === "true";
    const query = $("#npu-search").value.trim().toLowerCase();
    const rows = flows.entries.filter(
      (f) =>
        (!bnd || f.state === "BND") &&
        (!selected || flowClients(f).some((ep) => client(ep) === selected)) &&
        Object.values(f).join(" ").toLowerCase().includes(query),
    );
    $(".counts").textContent =
      `${rows.length} shown · ${flows.bound ?? "—"} BND · ${flows.unbound ?? "—"} UNB`;
    $(".clear").hidden = !selected;
    $(".clear").textContent = (selectedLabel || selected) + " ×";
    $("tbody").innerHTML =
      rows
        .map(
          (f) =>
            `<tr><td><b class="${f.state === "BND" ? "green" : "amber"}">${esc(f.state)}</b></td>${flowCells(f)}<td>${esc(f.nat || "—")}</td><td title="${esc(f.pse_port)} · Q${f.nbq}">${esc(f.egress)}</td><td class="green">${f.accounted === false ? "—" : fmt(f.rate_bps / 1e6, 3)}</td><td>${fmt(f.packets, 0)} / ${fmt(f.bytes, 0)}</td></tr>`,
        )
        .join("") ||
      `<tr><td colspan="7">${flows.available === false ? "PPE flow table unavailable" : "No matching flows"}</td></tr>`;
  }

  const fiber =
    '<svg width="21" height="21" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" aria-hidden="true"><path d="M4 21v-6a6 6 0 0 1 6-6h4m-3-3 3 3-3 3m6-7a6 6 0 0 1 0 8m3-11a10 10 0 0 1 0 14M1 18h6"/></svg>';
  let pon = false,
    ponView = "Overview",
    ponConfig,
    ponSaving = false;
  const ponModes = {
    "": "Disabled",
    disabled: "Disabled",
    gpon: "GPON",
    xgpon: "XG-PON",
    xgspon: "XGS-PON",
    epon: "EPON",
    "10gepon": "10G-EPON",
    "epon-10g-1g": "10G-EPON · 10G/1G",
    "epon-10g-10g": "10G-EPON · 10G/10G",
  };
  const ponModeOptions = {
    airoha: {
      "": ponModes[""],
      xgpon: ponModes.xgpon,
      xgspon: ponModes.xgspon,
      "epon-10g-1g": ponModes["epon-10g-1g"],
      "epon-10g-10g": ponModes["epon-10g-10g"],
    },
    zte: {
      "": ponModes[""],
      gpon: ponModes.gpon,
      xgpon: ponModes.xgpon,
      xgspon: ponModes.xgspon,
      epon: ponModes.epon,
      "epon-10g-1g": ponModes["epon-10g-1g"],
      "epon-10g-10g": ponModes["epon-10g-10g"],
    },
  };
  let ponPlatform = "airoha";
  const normalizedPonMode = (mode) => (mode === "disabled" ? "" : mode);
  const isEponMode = (mode) => mode === "10gepon" || mode.startsWith("epon");
  const ponOptions = (map) =>
    Object.entries(map)
      .map(([v, label]) => `<option value="${v}">${label}</option>`)
      .join("");
  function refreshPonModeOptions(platform, selected) {
    const select = $("#xpon-mode");
    if (!select) return;
    const nextPlatform = platform === "zte" ? "zte" : "airoha";
    const rebuilt = select.dataset.platform !== nextPlatform;
    ponPlatform = nextPlatform;
    const value = normalizedPonMode(selected ?? select.value);
    if (rebuilt) {
      select.innerHTML = ponOptions(ponModeOptions[ponPlatform]);
      select.dataset.platform = nextPlatform;
    }
    if (rebuilt || selected !== undefined)
      select.value = Object.prototype.hasOwnProperty.call(ponModeOptions[ponPlatform], value) ? value : "";
  }
  const ponTable = (
    heads,
    rows,
    empty,
  ) => `<div class="npu-scroll"><table><thead><tr>${heads.map((h) => `<th>${h}</th>`).join("")}</tr></thead>
      <tbody>${
        rows.map((row) => `<tr>${row.map((v) => `<td>${v ?? "—"}</td>`).join("")}</tr>`).join("") ||
        `<tr><td colspan="${heads.length}">${empty}</td></tr>`
      }</tbody></table></div>`;
  const ponFacts = (pairs) =>
    `<div class="pon-facts">${pairs.map(([k, v]) => `<div><small>${k}</small><b>${esc(v ?? "—")}</b></div>`).join("")}</div>`;
  function ponGauge(label, value, unit, min, max, detail) {
    const position = Math.min(100, Math.max(0, (100 * (value - min)) / (max - min)));
    return `<section class="npu-panel"><small>${label}</small><div class="value">${fmt(value)} <small>${unit}</small></div>
        <div class="pon-scale ${min === -30 ? "pon-rx" : ""}">${value == null ? "" : `<i style="left:${position}%"></i>`}</div>
        <div class="npu-row"><small>${min}</small><small>${detail}</small><small>${max}</small></div></section>`;
  }
  function ponPath({ agent: a, datapath: d }) {
    const ep = a.protocol === "oam";
    return `<section class="npu-panel"><div class="npu-row"><h2>Protocol &amp; datapath</h2><b class="${a.synced ? "green" : "amber"}">${esc(a.protocol.toUpperCase())} · ${a.synced ? "Synced" : a.running ? "Waiting" : "Stopped"}</b></div>
        ${ponFacts([["Agent", a.connected ? "Connected" : a.running ? "Listening" : "Stopped"], ep ? ["CTC version", a.ctc_version] : ["Managed entities", a.me_count], ["PPE flows", d.ppe_pon_flows], ["pon1 RX", mbps(d.pon1_rx_mbps)], ["pon1 TX", mbps(d.pon1_tx_mbps)]])}
        ${ponTable(
          [
            ...(ep ? ["LLID", "Channel"] : ["GEM port", "T-CONT", "Alloc-ID"]),
            "VLAN",
            "P-bit",
            "Direction",
            "RX packets",
            "TX packets",
          ],
          d.gems.map((g) =>
            [
              ...(ep ? [g.llid, g.channel] : [g.gem_id, g.tcont, g.alloc_id]),
              g.vlan,
              g.pbit,
              g.direction,
              g.rx_pkts,
              g.tx_pkts,
            ].map((v) => esc(v ?? "—")),
          ),
          "No active services",
        )}</section>`;
  }
  function ponOverview(s, vlans) {
    const { line: l, optical: o } = s;
    const los = l.optical_signal === false && !!l.mode;
    const isO5 = /^O5(?:\b|\s)/.test(String(l.state || ""));
    const online = isO5 || l.state === "MPCP Registered";
    const badge = los
      ? "LOS"
      : isO5
        ? "O5 Online"
        : l.state === "MPCP Registered"
          ? l.state
          : String(l.state || "").startsWith("O")
            ? l.state + " Ranging"
            : l.state;
    $("#pon-overview").innerHTML = `<section class="npu-panel pon-hero">
        <div class="npu-row"><div class="brand"><span class="pon-dot ${los ? "rose" : online ? "green" : l.mode ? "amber" : ""}">● ${esc(badge)}</span>
        <small>${esc(l.mode ? ponModes[l.mode] : "Laser off")}</small></div><div class="tools"><b>pon1 · ${s.datapath.pon1_link ? "Up" : "Down"}</b>
        ${vlans.map((v) => `<span class="pon-tag">${esc(v.name)} · VID ${v.vlan_id}</span>`).join("")}</div></div>
        ${ponFacts([
          ["Line mode", ponModes[l.mode]],
          l.llid != null ? ["LLID", "0x" + l.llid.toString(16).padStart(4, "0")] : ["ONU-ID", l.onu_id],
          ["Optical signal", l.optical_signal == null ? "Unknown" : los ? "Lost" : "Present"],
          ["Active SN", l.serial_number || "—"],
          ["Uptime", Math.floor(l.uptime_s / 60) + "m " + (l.uptime_s % 60) + "s"],
        ])}</section>
        <div class="pon-gauges">${ponGauge("RX Power", o.rx_power_dbm, "dBm", -30, 0, "−27 to −8")}
        ${ponGauge("TX Power", o.tx_power_dbm, "dBm", -5, 10, o.frontend_model)}
        ${ponGauge("Temperature", o.temperature_c, "°C", 0, 95, "Module")}
        ${ponGauge("Bias Current &amp; Voltage", o.bias_ma, "mA", 0, 60, fmt(o.voltage_v, 2) + " V")}</div>${ponPath(s)}`;
  }
  function ponFields(group, keys) {
    const labels = {
      mode: "Line Mode",
      serial_number: "Serial Number",
      registration_id: "Registration-ID",
      loid: "LOID",
      loid_password: "LOID Password",
      vendor_id: "Vendor ID",
      equipment_id: "Equipment ID",
      hardware_version: "Hardware Version",
      software_version: "Software Version",
      operator_id: "Operator ID",
      omcc_version: "OMCC Version",
      disable_enhanced_security: "Disable Enhanced Security (Class 332)",
      alloc_id_timeout: "Alloc-ID Timeout (s)",
      operator: "OAM Profile",
      ctc_oui: "CTC OUI",
      ctc_versions: "CTC Versions",
      model: "Model",
      firmware_version: "Firmware Version",
      chipset_id: "Chipset ID",
      ge_ports: "GE Ports",
    };
    const opts = {
      mode: ponModeOptions[ponPlatform],
      operator: { ctc: "CTC", ieee: "IEEE" },
      omcc_version: Object.fromEntries(
        Array.from({ length: 53 }, (_, i) => {
          const v = "0x" + (128 + i).toString(16);
          return [v, v];
        }),
      ),
    };
    const attrs = {
      serial_number: 'placeholder="VEND12345678 or 16 hex" pattern="[A-Z0-9]{4}[a-fA-F0-9]{8}|[a-fA-F0-9]{16}"',
      registration_id: 'placeholder="text:… or hex:…" pattern="text:[ -~]{1,36}|hex:[a-fA-F0-9]{1,72}"',
      ctc_oui: 'required pattern="[a-fA-F0-9]{6}"',
      chipset_id: 'pattern="[a-fA-F0-9]{16}"',
      ge_ports: 'type="number" min="1" max="16" required',
      alloc_id_timeout: 'type="number" min="0" max="4294967295" required',
      loid_password: 'type="password" autocomplete="new-password"',
    };
    return keys
      .split(" ")
      .map((k) => {
        const name = group + "." + k;
        if (k === "disable_enhanced_security")
          return `<label class="pon-check"><input type="checkbox" name="${name}">${labels[k]}</label>`;
        const field = opts[k]
          ? `<select name="${name}">${ponOptions(opts[k])}</select>`
          : `<input name="${name}" maxlength="128" ${attrs[k] || ""}>`;
        return `<div><label for="${group}-${k}">${labels[k]}</label><div class="pon-input">${field.replace("name=", `id="${group}-${k}" name=`)}
          ${k === "loid_password" ? '<button type="button" data-reveal>Show</button>' : ""}</div></div>`;
      })
      .join("");
  }
  function protocolTab(oam) {
    $("#pon-omci").hidden = oam;
    $("#pon-oam").hidden = !oam;
    for (const b of $("#pon-protocol").children)
      b.setAttribute("aria-pressed", String((b.textContent === "EPON OAM") === oam));
  }
  function initPon() {
    root.insertAdjacentHTML(
      "beforeend",
      `<div id="pon-page" class="npu-wrap" hidden>
        <div class="titlebar"><div class="brand">${fiber}<strong>PON</strong><span id="pon-sim" class="pon-tag amber" hidden>Simulation Mode</span></div>
        <div class="tools"><small id="pon-updated"></small><label>Refresh<select id="pon-poll"><option value="3">3s</option><option value="5">5s</option><option value="0">Pause</option></select></label></div></div>
        <div class="tools">${segments("pon", ["Overview", "Configuration", "Diagnostics"])}<span role="status" id="pon-message"></span></div>
        <div id="pon-overview" class="pon-stack"></div>
        <div id="pon-configuration" class="pon-stack" hidden>
          <form id="pon-form" class="pon-stack" autocomplete="off">
            <section class="npu-panel"><h2>Line &amp; Authentication</h2><div class="pon-fields">${ponFields("xpon", "mode serial_number registration_id")}</div></section>
            <section class="npu-panel"><div class="npu-row"><div class="segments" id="pon-protocol"><button type="button">OMCI</button><button type="button">EPON OAM</button></div>
            <button type="submit">Save &amp; Apply</button></div>
            <div class="pon-fields" id="pon-omci">${ponFields("omci", "loid loid_password vendor_id equipment_id hardware_version software_version operator_id omcc_version alloc_id_timeout disable_enhanced_security")}</div>
            <div class="pon-fields" id="pon-oam" hidden>${ponFields("oam", "operator ctc_oui ctc_versions loid loid_password vendor_id model equipment_id hardware_version software_version firmware_version chipset_id ge_ports")}</div></section>
          </form>
          <section class="npu-panel"><h2>WAN VLAN (802.1Q) on pon1</h2><div id="pon-vlans"></div>
          <form id="pon-add" class="tools"><label>VLAN ID<input id="pon-vid" type="number" placeholder="1–4094" min="1" max="4094" required></label>
          <label>Interface name<input id="pon-name" maxlength="63" placeholder="pon1.<VID>" pattern="[A-Za-z0-9_.\\-]+"></label><button type="submit">Add VLAN</button></form>
          <small>Created VLANs appear natively in RouterOS <code>/interface/vlan</code> — select <code>pon1.&lt;VID&gt;</code> in PPPoE Client / DHCP Client for WAN dial-up with PPE hardware offload.</small></section>
        </div>
        <div id="pon-diagnostics" class="pon-stack" hidden>
          <div class="tools" id="pon-actions"><button data-action="retrain">Retrain Line</button><button data-action="restart_agent">Restart Agent</button><button data-action="clear_events">Clear Log</button>
          <label hidden id="pon-scenarios">Simulation Scenario<select id="pon-scenario">${ponOptions({ "": "Choose scenario", o5_online: "O5 Online", o2_ranging: "O2/O3 Ranging", los_alarm: "LOS Alarm", epon_registered: "10G-EPON Registered", disabled: "Disabled" })}</select></label></div>
          <div class="pon-stack" id="pon-detail"></div>
        </div></div>`,
    );
    $("#pon-poll").onchange = restart;
    $('[data-group="pon"]').onclick = (e) => {
      if (e.target.tagName !== "BUTTON") return;
      ponView = e.target.textContent;
      for (const b of e.currentTarget.children) {
        b.setAttribute("aria-pressed", String(b === e.target));
        $("#pon-" + b.textContent.toLowerCase()).hidden = b !== e.target;
      }
      $("#pon-message").textContent = "";
      restart();
    };
    $("#pon-protocol").onclick = (e) => {
      if (e.target.tagName === "BUTTON") protocolTab(e.target.textContent === "EPON OAM");
    };
    $("#xpon-mode").onchange = (e) => protocolTab(isEponMode(e.target.value));
    $("#pon-form").onclick = (e) => {
      if (!e.target.hasAttribute("data-reveal")) return;
      const input = e.target.previousElementSibling;
      input.type = input.type === "password" ? "text" : "password";
      e.target.textContent = input.type === "password" ? "Show" : "Hide";
    };
    $("#pon-form").onsubmit = (e) => {
      e.preventDefault();
      if (!ponConfig) return promptLogin(restart);
      const cfg = JSON.parse(JSON.stringify(ponConfig));
      for (const input of e.target.elements) {
        if (!input.name) continue;
        const [group, key] = input.name.split(".");
        cfg[group][key] = input.type === "checkbox" ? String(Number(input.checked)) : input.value;
      }
      ponWrite("config", cfg, "Configuration saved and applied");
    };
    $("#pon-vid").oninput = (e) => ($("#pon-name").value = e.target.value ? "pon1." + e.target.value : "");
    $("#pon-add").onsubmit = (e) => {
      e.preventDefault();
      ponWrite("vlans", { vlan_id: Number($("#pon-vid").value), name: $("#pon-name").value }, "VLAN added");
    };
    $("#pon-vlans").onclick = (e) => {
      if (e.target.dataset.id) ponWrite("vlans", { action: "delete", id: e.target.dataset.id }, "VLAN deleted");
    };
    $("#pon-actions").onclick = (e) => {
      if (e.target.dataset.action) ponWrite("action", { action: e.target.dataset.action }, "Action complete");
    };
    $("#pon-scenario").onchange = (e) => {
      if (e.target.value)
        ponWrite("action", { action: "sim_scenario", scenario: e.target.value }, "Scenario applied");
    };
  }

  function ponNotice(text, error = false) {
    $("#pon-message").textContent = text;
    $("#pon-message").className = error ? "rose" : "green";
  }
  async function ponWrite(path, body, message) {
    if (ponSaving) return;
    if (!auth) return promptLogin(() => ponWrite(path, body, message));
    ponSaving = true;
    ponNotice("Applying…");
    try {
      const saved = await api("pon/" + path, undefined, body);
      if (!active || !pon) return;
      if (path === "config") {
        ponConfig = saved;
        $("#pon-scenario").value = "";
      }
      if (path === "vlans") $("#pon-add").reset();
      ponNotice(message);
      restart();
    } catch (e) {
      if (!active || !pon) return;
      if (e.message === "401") promptLogin(() => ponWrite(path, body, message));
      else
        ponNotice(
          {
            400: "Invalid values. Check field formats and remove quotes or control characters.",
            409: "VLAN ID or name already exists.",
          }[e.message] || "Apply failed. Check the PON service and RouterOS permissions.",
          true,
        );
    } finally {
      ponSaving = false;
    }
  }
  async function pollPon() {
    const request = (controller = new AbortController());
    const read = (path) => api("pon/" + path, request.signal);
    const config = ponView === "Configuration",
      diag = ponView === "Diagnostics";
    try {
      const s = await read(diag ? "diagnostics" : "status");
      if (request !== controller) return;
      refreshPonModeOptions(s.platform, $("#xpon-mode")?.value);
      $("#pon-sim").hidden = $("#pon-scenarios").hidden = !s.sim_mode;
      $("#pon-updated").textContent = s.available ? new Date().toLocaleTimeString() : "PON unavailable";
      if (diag) {
        const hw = s.hardware;
        $("#pon-detail").innerHTML =
          `<section class="npu-panel"><div class="npu-row"><h2>Event log</h2><b class="${s.line.state_desc === "LOS" ? "rose" : "blue"}">${esc(s.line.state)} · ${esc(s.line.state_desc)}</b></div>
            ${ponTable(
              ["Sequence", "Time", "Protocol", "Level", "Message"],
              (s.events || [])
                .slice()
                .reverse()
                .map((e) =>
                  [e.seq, new Date(e.ts * 1000).toLocaleTimeString(), e.proto, e.level, e.message].map(esc),
                ),
              "Log cleared",
            )}</section>
            ${ponPath(s)}<section class="npu-panel"><h2>Factory Hardware Identity</h2>
            ${ponFacts([
              ["Front end", hw.frontend],
              ["Factory SN", hw.factory_sn || "—"],
              ["Base MAC", hw.base_mac || "—"],
              [
                "BOSA calibration",
                hw.bosa_calibration_ok == null
                  ? "Unknown"
                  : hw.bosa_calibration_ok
                    ? "Valid"
                    : "Check calibration",
              ],
            ])}</section>`;
        return;
      }
      if (!config) {
        const rows = await read("vlans").catch(() => ({ vlans: [] }));
        if (request === controller) ponOverview(s, rows.vlans);
        return;
      }
      if (!ponConfig) {
        const cfg = await read("config");
        if (request !== controller) return;
        ponConfig = cfg;
        refreshPonModeOptions(ponPlatform, cfg.xpon.mode);
        for (const input of $("#pon-form").elements) {
          if (!input.name) continue;
          const [group, key] = input.name.split(".");
          if (input.type === "checkbox") input.checked = cfg[group][key] === "1";
          else input.value = key === "mode" ? normalizedPonMode(cfg[group][key]) : cfg[group][key];
        }
        protocolTab(isEponMode(cfg.xpon.mode));
      }
      const { vlans } = await read("vlans");
      if (request === controller)
        $("#pon-vlans").innerHTML = ponTable(
          ["Name", "VLAN ID", "Status", ""],
          vlans.map((v) => [
            esc(v.name),
            v.vlan_id,
            v.disabled ? "Disabled" : v.running ? "Running" : "Down",
            `<button class="rose" data-id="${esc(v.id)}">Delete</button>`,
          ]),
          "No VLAN interfaces on pon1",
        );
    } catch (e) {
      if (request !== controller) return;
      if (e.message === "401") {
        promptLogin(restart);
        controller = null;
      } else ponNotice("Could not load PON data. Check the service.", true);
    } finally {
      const seconds = Number($("#pon-poll").value);
      if (seconds && request === controller) timer = setTimeout(pollPon, seconds * 1000);
    }
  }
  const firmwareHash = "#Firmware";
  const uploadIcon =
    '<svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 15V3m-5 5 5-5 5 5M4 13v6a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-6"/></svg>';
  const custom = (route) => route === hash || route === "#PON" || route === firmwareHash;
  const firmwareUrl = `http://${location.hostname}:8088/api/firmware`;
  const mib = (n) => (Number.isFinite(n) ? fmt(n / 1048576) + " MiB" : "—");
  let firmware = false,
    working = false,
    image = null,
    persistent = false,
    readOnly = true,
    reconnecting = false;

  function initFirmware() {
    root.insertAdjacentHTML(
      "beforeend",
      `<div id="fw-page" class="npu-wrap" hidden>
      <div class="titlebar"><div class="brand">${uploadIcon}<strong>Firmware</strong></div>
      ${standalone ? '<a href="/webfig/">Open WebFig ↗</a>' : '<a class="d-lg-none" href="#WebFig">Open WebFig</a>'}</div>
      <div class="kpis">
        <section class="npu-panel"><h2>Firmware</h2><div id="fw-version"></div></section>
        <section class="npu-panel"><h2>Storage Mode</h2><div id="fw-mode"></div><button id="fw-sync" hidden>Sync Now</button></section>
        <section class="npu-panel"><h2>Last Sync</h2><div id="fw-last"></div></section>
        <section class="npu-panel"><h2>NAND UBI Layout</h2><div id="fw-ubi"></div></section>
      </div>
      <div id="fw-banner" role="status" hidden></div>
      <section class="npu-panel fw-stack"><h2>Firmware Upgrade</h2>
          <label id="fw-drop">${uploadIcon}<strong>Drop a firmware image here</strong>
          <input id="fw-file" type="file" accept=".itb,.bin" aria-label="Choose firmware image"></label>
        <progress id="fw-progress" max="100" value="0" hidden></progress>
        <div id="fw-verify" class="fw-stack" hidden>
          <div class="npu-row"><h2>Image Verification</h2><strong id="fw-badge"></strong></div>
          <div id="fw-details"></div>
          <label id="fw-option"><input id="fw-keep" type="checkbox">Keep RouterOS configuration</label>
          <div class="tools"><button id="fw-flash" disabled>Flash &amp; Reboot</button><button id="fw-clear">Clear</button></div>
        </div>
      </section>
      <section class="npu-panel npu-row"><h2>Maintenance</h2>
        <button id="fw-reset" class="rose" disabled>Factory Reset (Wipe Persistent Config)</button>
      </section>
      <dialog id="fw-confirm" aria-labelledby="fw-reset-title"><h2 id="fw-reset-title">Reset router?</h2>
        <p>This permanently erases the saved RouterOS configuration and reboots the router.</p>
        <div class="tools"><button id="fw-cancel" autofocus>Cancel</button><button id="fw-wipe" class="rose">Erase &amp; Reboot</button></div>
      </dialog></div>`,
    );
    $("#fw-file").onchange = (e) => stage(e.target.files[0]);
    const drop = $("#fw-drop");
    drop.ondragover = (e) => {
      e.preventDefault();
      drop.classList.add("over");
    };
    drop.ondragleave = () => drop.classList.remove("over");
    drop.ondrop = (e) => {
      e.preventDefault();
      drop.classList.remove("over");
      stage(e.dataTransfer.files[0]);
    };
    $("#fw-sync").onclick = () => perform("sync");
    $("#fw-clear").onclick = () => {
      if (image) perform("clear", { sha256: image.sha256 });
      else {
        showImage(null);
        banner("");
      }
    };
    $("#fw-flash").onclick = () =>
      perform("flash", { sha256: image.sha256, keep_config: $("#fw-keep").checked });
    $("#fw-reset").onclick = () => $("#fw-confirm").showModal();
    $("#fw-cancel").onclick = () => $("#fw-confirm").close();
    $("#fw-wipe").onclick = () => {
      $("#fw-confirm").close();
      perform("factory-reset");
    };
  }

  function banner(text, failed = false) {
    const el = $("#fw-banner");
    delete el.dataset.offline;
    el.hidden = !text;
    el.className = failed ? "rose" : "blue";
    el.textContent = text;
  }

  function fwButtons() {
    for (const selector of ["#fw-sync", "#fw-clear", "#fw-file", "#fw-keep"]) $(selector).disabled = working || readOnly;
    $("#fw-flash").disabled = working || readOnly || !image?.valid || !image.compatible_match || !image.enough_space;
    $("#fw-reset").disabled = working || readOnly || !persistent;
  }

  function showImage(info, error) {
    image = info;
    $("#fw-file").value = "";
    $("#fw-verify").hidden = !info && !error;
    $("#fw-option").hidden = !info;
    $("#fw-badge").className = error ? "rose" : "green";
    $("#fw-badge").textContent = error || "Verified & Compatible";
    $("#fw-details").replaceChildren();
    if (info) {
      const onutik = ["onutik", "ponros"].includes(info.dist.toLowerCase());
      $("#fw-keep").checked = onutik;
      const hashes = [info.crc32 && "CRC32", info.sha1 && "SHA1", info.fit_sha256 && "SHA-256"]
        .filter(Boolean)
        .join(" / ");
      $("#fw-details").innerHTML = `<div class="tools">
        <strong>${esc(info.dist)} ${esc(info.version)}</strong><span>${esc(info.board)}</span>
        <span>${mib(info.size)}</span><code title="${esc(info.sha256)}">SHA-256 ${esc(info.sha256.slice(0, 16))}…</code>
        <span class="green">FIT ${hashes} ✓</span></div>
        ${info.needs_resize ? '<p class="amber">The fit volume will resize automatically.</p>' : ""}
        ${onutik ? "" : '<p class="amber">For PonWrt or OpenWrt, leave configuration unchecked for a clean installation. The router address may change.</p>'}
        ${info.enough_space ? "" : '<p class="rose">UBI storage is unavailable or has insufficient space.</p>'}`;
    }
    fwButtons();
  }

  function renderFirmware(data) {
    const { version: v, persist: p, ubi } = data;
    persistent = data.mode === "persistent";
    readOnly = data.read_only ?? !persistent;
    $("#fw-version").innerHTML =
      `<strong>${esc(v.DIST)} ${esc(v.VERSION)}</strong>Build ${esc(v.BUILD)} · Kernel ${esc(data.kernel)}<br>${esc(data.board)}`;
    $("#fw-mode").innerHTML = persistent
      ? '<strong class="green">Persistent (UBIFS)</strong>'
      : '<strong class="amber">RAMBoot (Volatile)</strong>';
    if (readOnly) $("#fw-mode").append(" · Read-only");
    $("#fw-sync").hidden = !persistent || readOnly;
    $("#fw-last").innerHTML = p
      ? `<strong>${new Date(p.last_sync_epoch * 1000).toLocaleString()}</strong>${fmt(p.files_synced, 0)} files · ${fmt(p.sync_count, 0)} syncs`
      : "<strong>—</strong>";
    $("#fw-ubi").innerHTML = ubi.available
      ? `<strong>fit ${mib(ubi.fit_bytes)}</strong>rootfs_data ${mib(ubi.rootfs_data_bytes)}<br>${mib(ubi.avail_bytes)} available`
      : "<strong>Unavailable</strong>";
    fwButtons();
  }

  async function refreshFirmware() {
    if (working) return;
    const request = (controller = new AbortController());
    try {
      const data = await api("firmware", request.signal);
      if (controller !== request || working) return;
      renderFirmware(data);
      if ((data.staged?.sha256 || null) !== (image?.sha256 || null)) showImage(data.staged);
      if ($("#fw-banner").dataset.offline) banner("");
    } catch (e) {
      if (request.signal.aborted) return;
      banner("Could not load router status.", true);
      $("#fw-banner").dataset.offline = "1";
    } finally {
      if (controller === request && !working) timer = setTimeout(refreshFirmware, 10000);
    }
  }

  function stage(file) {
    if (working || readOnly || !file) return;
    if (!/\.(itb|bin)$/i.test(file.name) || file.size < 4 * 1048576 || file.size > 60 * 1048576) {
      showImage(null, "Select a firmware image between 4 and 60 MiB.");
      return;
    }
    if (!auth) promptLogin(() => perform("stage", file));
    else perform("stage", file);
  }

  function upload(file) {
    return new Promise((resolve, reject) => {
      const xhr = new XMLHttpRequest();
      xhr.open("POST", firmwareUrl + "/stage");
      xhr.setRequestHeader("Authorization", auth || "Basic " + btoa("admin:"));
      xhr.setRequestHeader("Content-Type", "application/octet-stream");
      xhr.responseType = "json";
      xhr.upload.onprogress = (e) => {
        const percent = Math.floor((100 * e.loaded) / file.size);
        $("#fw-progress").value = percent;
        banner(percent >= 100 ? "Verifying image…" : `Uploading ${file.name} · ${percent}%`);
      };
      xhr.onload = () =>
        xhr.status === 200 && xhr.response?.ok
          ? resolve(xhr.response)
          : reject(new Error(xhr.status === 401 ? "401" : xhr.response?.error || "Upload failed"));
      xhr.onerror = () => reject(new Error("Upload interrupted. Check the router connection."));
      xhr.send(file);
    });
  }

  async function perform(action, body) {
    if (working || readOnly) return;
    working = true;
    clearTimeout(timer);
    controller?.abort();
    controller = null;
    const staging = action === "stage";
    if (staging) {
      showImage(null);
      $("#fw-progress").hidden = false;
      $("#fw-progress").value = 0;
    }
    fwButtons();
    banner(
      {
        stage: "Uploading image…",
        flash: "Writing to NAND & verifying SHA-256…",
        sync: "Syncing configuration…",
        clear: "Clearing image…",
        "factory-reset": "Erasing configuration…",
      }[action],
    );
    try {
      let result;
      if (staging) result = await upload(body);
      else {
        const response = await fetch(firmwareUrl + "/" + action, {
          method: "POST",
          headers: { Authorization: auth || "Basic " + btoa("admin:"), "Content-Type": "application/json" },
          body: JSON.stringify(body),
        });
        if (response.status === 401) throw new Error("401");
        result = await response.json();
        if (!response.ok) throw new Error(result.error || "Request failed");
      }
      banner("");
      if (staging) showImage(result);
      else if (action === "clear") showImage(null);
      else if (action === "sync") {
        renderFirmware(result);
        banner("Configuration synced.");
      } else if (result.rebooting) {
        reconnecting = true;
        auth = "";
        banner("Rebooting router… waiting for reconnection…");
        const switching = action === "flash" && !["onutik", "ponros"].includes(image.dist.toLowerCase());
        setTimeout(reconnect, 5000, switching);
      }
    } catch (e) {
      if (e.message === "401" && firmware && active) {
        banner("");
        promptLogin(() => perform(action, body));
      } else if (staging) {
        banner("");
        showImage(null, e.message);
      } else banner(e.message, true);
    } finally {
      $("#fw-progress").hidden = true;
      working = reconnecting;
      fwButtons();
      if (!working && firmware && active) timer = setTimeout(refreshFirmware, 10000);
    }
  }

  async function reconnect(switching) {
    try {
      const response = await fetch(firmwareUrl, { cache: "no-store", signal: AbortSignal.timeout(3000) });
      if (response.ok && (await response.json()).version) {
        location.reload();
        return;
      }
    } catch {}
    // PonWrt serves its own management interface at the same host.
    if (switching) {
      try {
        const home = await fetch("/", { cache: "no-store", signal: AbortSignal.timeout(3000) });
        if (home.ok) {
          location.assign("/");
          return;
        }
      } catch {}
    }
    setTimeout(reconnect, 2500, switching);
  }

  function promptLogin(retry) {
    $("dialog p").textContent = auth ? "Check your RouterOS credentials." : "Sign in to apply this change.";
    auth = "";
    pending = retry;
    if (!$("dialog").open) $("dialog").showModal();
  }
  const advancedSelector = "#id_WebFig, #id_WebFig_alt";
  let lastWebFigHref = "#WebFig";
  function sanitizeWebFig() {
    const links = document.querySelectorAll(advancedSelector);
    for (const link of links) {
      if (link.hash && !custom(link.hash)) lastWebFigHref = link.hash;
    }
    for (const link of links) {
      if (custom(link.hash)) link.setAttribute("href", lastWebFigHref);
    }
  }

  // WebFig can install its handler after boot when sign-in completes.
  function wrapHashchange() {
    const orig = window.onhashchange;
    if (!orig || orig._npuWrapped) return;
    function wrapped(event) {
      if (!custom(location.hash)) return orig.call(this, event);
    }
    wrapped._npuWrapped = true;
    window.onhashchange = wrapped;
  }

  function show(route) {
    sanitizeWebFig();
    let open = custom(route);
    const nextFirmware = route === firmwareHash, nextPon = route === "#PON";
    const page = document.getElementById("page");
    if (!standalone && (!page || !document.getElementById("app-switch"))) open = false;
    if (open && !standalone) {
      if (root.parentNode !== page) page.append(root);
      page.classList.add("npu-open");
      const nav = document.getElementById("app-switch");
      for (const el of nav.querySelectorAll('[role="menuitemradio"]')) {
        const check = String(el.id === "id_" + route.slice(1));
        el.classList.toggle("active", check === "true");
        if (el.getAttribute("aria-checked") !== check) el.setAttribute("aria-checked", check);
      }
    } else if (!open) {
      page?.classList.remove("npu-open");
      for (const button of document.querySelectorAll("#id_NPU_Offload, #id_PON, #id_Firmware")) {
        button.classList.remove("active");
        button.setAttribute("aria-checked", "false");
      }
      if (active && !document.querySelector("#app-switch .active")) {
        const tab = ["#Quick_Set", "#Terminal"].includes(route) ? route.slice(1) : "WebFig";
        const item = document.querySelector("#app-switch #id_" + tab);
        item?.classList.add("active");
        item?.setAttribute("aria-checked", "true");
      }
    }
    if (open === active && firmware === nextFirmware && pon === nextPon) return;
    $("dialog").close();
    $("#fw-confirm").close();
    firmware = nextFirmware;
    if (pon && !nextPon) {
      ponConfig = null;
      $("#pon-form").reset();
      $("#pon-message").textContent = "";
      $("#pon-vlans").replaceChildren();
      $("#pon-detail").replaceChildren();
      $("#pon-overview").replaceChildren();
      for (const button of root.querySelectorAll("[data-reveal]")) {
        button.previousElementSibling.type = "password";
        button.textContent = "Show";
      }
    }
    pon = nextPon;
    $("#pon-page").hidden = !pon;
    $(".npu-wrap").hidden = firmware || pon;
    $("#fw-page").hidden = !firmware;
    active = open;
    root.hidden = !open;
    if (!open) {
      auth = "";
    }
    restart();
  }
  function integrate() {
    wrapHashchange();
    sanitizeWebFig();
    for (const [selector, mobile] of [
      ["#app-switch", false],
      ["#genMenu", true],
    ]) {
      const parent = document.querySelector(selector);
      if (!parent) continue;
      for (const [route, icon, label] of [
        [hash, chip, "NPU Offload"],
        ["#PON", fiber, "PON"],
        [firmwareHash, uploadIcon, "Firmware"],
      ]) {
        const id = "id_" + route.slice(1) + (mobile ? "_alt" : "");
        if (document.getElementById(id)) continue;
        const a = document.createElement("a");
        a.id = id;
        a.href = route;
        a.tabIndex = -1;
        a.className = mobile ? "btn btn-icon-txt" : "btn btn-white btn-icon-txt";
        a.setAttribute("role", mobile ? "menuitem" : "menuitemradio");
        if (!mobile) a.setAttribute("aria-checked", "false");
        a.innerHTML = icon + "<span>" + label + "</span>";
        if (mobile) {
          const li = document.createElement("li");
          li.className = "d-lg-none";
          li.append(a);
          if (route === hash) parent.prepend(li);
          else document.getElementById(route === firmwareHash ? "id_PON_alt" : "id_NPU_Offload_alt").parentElement.after(li);
        } else parent.append(a);
      }
    }
    show(location.hash);
  }
  function boot() {
    standalone = document.body.classList.contains("npu-standalone");
    init();
    initFirmware();
    initPon();
    document.addEventListener("visibilitychange", restart);
    matchMedia("(max-width: 650px)").addEventListener("change", topology);
    if (standalone) {
      document.body.append(root);
      show(document.body.hasAttribute("data-pon") ? "#PON" : document.body.hasAttribute("data-firmware") ? firmwareHash : hash);
      return;
    }
    document.addEventListener(
      "click",
      (event) => {
        const link = event.target.closest("a, #app-switch [role=menuitemradio], #app-switch button");
        if (!link) return;
        initialRoute = null;
        sanitizeWebFig();
        if (link.matches(advancedSelector) || !custom(link.hash)) return;
        event.preventDefault();
        event.stopImmediatePropagation();
        if (link.closest("#genMenu")) document.getElementById("genMenuButton")?.click();
        if (location.hash !== link.hash) window.history.pushState(null, "", link.hash);
        show(link.hash);
      },
      true,
    );
    window.addEventListener("popstate", () => {
      initialRoute = null;
      integrate();
    });
    wrapHashchange();
    window.addEventListener(
      "hashchange",
      (event) => {
        initialRoute = null;
        if (custom(location.hash)) event.stopImmediatePropagation();
        integrate();
      },
      true,
    );
    // WebFig selects its default app during sign-in, replacing an unknown initial hash.
    const initialHash = location.hash;
    let initialRoute = custom(initialHash) && document.getElementById("startup");
    new MutationObserver((records) => {
      if (initialRoute && (!initialRoute.isConnected || initialRoute.hidden)) {
        initialRoute = null;
        window.history.replaceState(null, "", initialHash);
      }
      if (records.some((r) => !root.contains(r.target))) integrate();
    }).observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ["href", "hidden"] });
    integrate();
  }
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", boot);
  else boot();
})();
