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
    mode = "clients",
    metric = 0;
  const metrics = [
    ["Total", "Hardware", "Mbps"],
    ["Total", "Hardware", "Kpps"],
    ["PSE", "CPU", "%"],
  ];
  const segments = (name, labels) =>
    `<div class="segments" data-group="${name}">${labels.map((label, i) => `<button aria-pressed="${i === 0}">${label}</button>`).join("")}</div>`;
  function init() {
    root.innerHTML = `<div class="npu-wrap">
 <div class="titlebar"><div class="brand">${chip}<strong>NPU Offload</strong><span id="npu-device"></span></div>
 <div class="tools"><span id="npu-live" role="status">Connecting…</span>
 <select aria-label="Polling interval" id="npu-poll"><option value="2">2s</option><option value="3" selected>3s</option><option value="5">5s</option><option value="10">10s</option><option value="0">Pause</option></select>
 ${standalone ? '<a href="/webfig/">Open WebFig ↗</a>' : '<a class="d-lg-none" href="#WebFig">Open WebFig</a>'}</div></div>
 <div class="npu-panel controls"><div id="npu-system"></div><div class="tools">
 <button id="npu-enable" role="switch" aria-checked="false" disabled><i></i>PPE Hardware Offload</button>
 <button id="npu-wifi-enable" role="switch" aria-checked="false" disabled><i></i>Wi-Fi Offload</button>
 <label>Min Pkts <select id="npu-min" disabled>${[1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1000].map((n) => `<option>${n}</option>`).join("")}</select></label>
 <button id="npu-flush" disabled>Flush Flow Table</button></div></div>
 <div id="npu-message" role="alert"></div>
 <div class="kpis"></div>
 <div class="plots">
 <section class="npu-panel"><div class="npu-row"><h2>Forwarding paths</h2>${segments("mode", ["Clients", "SoC ports"])}</div><div class="diagram"></div></section>
 <section class="npu-panel"><div class="npu-row"><h2>Live trend</h2><select id="npu-metric" aria-label="Trend metric"><option>Throughput (Mbps)</option><option>Packet rate (Kpps)</option><option>Buffer & CPU (%)</option></select></div>
 <div class="trend"></div></section></div>
 <section class="npu-panel"><div class="npu-row"><h2>PSE queues</h2><small>Input / Output · Drops</small></div><div class="matrix"></div><div class="radios"></div></section>
 <section class="npu-panel"><div class="npu-row"><div><h2>PPE hardware flows</h2> <small class="counts"></small></div><div class="tools">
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
    $("#npu-enable").onclick = () => control({ action: "set_offload", enabled: !status.offload_enable });
    $("#npu-wifi-enable").onclick = () =>
      control({ action: "set_wifi_offload", enabled: !status.wifi_offload_enable });
    $("#npu-flush").onclick = () => control({ action: "flush" });
    $("#npu-min").onchange = (e) => control({ action: "set_min_pkts", value: Number(e.target.value) });
    $(".clear").onclick = () => select("");
    root.querySelectorAll(".segments").forEach(
      (group) =>
        (group.onclick = (e) => {
          if (e.target.tagName !== "BUTTON") return;
          [...group.children].forEach((b) => b.setAttribute("aria-pressed", String(b === e.target)));
          if (group.dataset.group === "mode") {
            mode = e.target === group.firstChild ? "clients" : "soc";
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
    const enabled = status.offload_enable;
    const min = $("#npu-min");
    $("#npu-enable").setAttribute("aria-checked", String(!!enabled));
    $("#npu-enable").disabled = $("#npu-flush").disabled = busy || enabled == null;
    $("#npu-wifi-enable").setAttribute("aria-checked", String(!!status.wifi_offload_enable));
    $("#npu-wifi-enable").disabled = busy || status.wifi_offload_enable == null;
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
        if (!firmware) promptLogin(() => control(action));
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
      const cpu = data.cpu[0]?.busy;
      if (history.at(-1)?.time > data.timestamp_ms) history = [];
      if (history.at(-1)?.time !== data.timestamp_ms) {
        history.push({
          time: data.timestamp_ms,
          pairs: [
            [data.mmio ? data.mbps : null, data.ppe.hw_bytes == null ? null : data.hw_mbps],
            [data.mmio ? data.kpps : null, data.ppe.hw_packets == null ? null : data.hw_kpps],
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
    return data.pse ? pct(data.pse.used, data.pse.used + data.pse.free) : null;
  }
  const bar = (n) => `<div class="npu-bar"><i style="width:${Math.min(n || 0, 100)}%"></i></div>`;
  function render() {
    const s = status,
      t = data,
      p = t.ppe || {},
      cpu = t.cpu?.[0],
      ports = t.pse?.ports || [];
    const stalled = ports[7]?.iq >= 120 && ports[7].oq === 0;
    $("#npu-device").textContent = [s.identity || s.hostname, s.soc, s.model].filter(Boolean).join(" · ");
    $("#npu-system").innerHTML =
      `<b class="${s.npu && s.wdt_cores === 8 ? "green" : "amber"}">NPU ${s.npu ? `${s.wdt_cores}/8 RV32` : "offline"}</b>
 ${s.sha256 ? `<code title="${esc(s.firmware)}">SHA-256 ${esc(s.sha256)}</code>` : ""}
 ${s.temp_mc != null ? fmt(s.temp_mc / 1000) + " °C" : ""} ${s.cpu_khz ? fmt(s.cpu_khz / 1000, 0) + " MHz" : ""}
 ${s.fastpath != null ? "FastPath " + (s.fastpath ? "on" : "off") : ""}`;
    controls();
    const drops = t.mmio
      ? ports.reduce((n, q) => n + (q.drops || 0), 0) + t.gdm.reduce((n, g) => n + g.rx_drop + g.tx_drop, 0)
      : null;
    const card = (color, title, value, unit, line, sub, progress) =>
      `<section class="npu-panel ${color}"><h2>${title}</h2><div class="value">${value} <small>${unit}</small></div><div>${line}</div>${bar(progress)}<small>${sub}</small></section>`;
    const qdma = (t.qdma || [])
      .map((q, i) => (q?.total ? `Q${i} ${fmt(pct(q.used, q.total))}% · WRED ${q.wred ? "on" : "off"}` : ""))
      .filter(Boolean);
    $(".kpis").innerHTML = [
      card(
        "green",
        "Total throughput",
        fmt(t.mmio ? t.mbps : null),
        "Mbps",
        `${fmt(t.ratio)}% offloaded`,
        `Hardware · ${mbps(p.hw_bytes == null ? null : t.hw_mbps)}`,
        t.ratio,
      ),
      card(
        "blue",
        "PPE bound flows",
        fmt(p.bound_flows, 0),
        "BND",
        `IPv4 ${fmt(p.ipv4_flows, 0)} · IPv6 ${fmt(p.ipv6_flows, 0)} · Wi-Fi ${fmt(p.wifi_flows ?? flows.wifi, 0)}`,
        `+${fmt(p.offload_adds, 0)} adds · −${fmt(p.offload_dels, 0)} dels · <span class="${p.offload_errs ? "rose" : ""}">${fmt(p.offload_errs, 0)} errors</span>`,
        pct(p.bound_flows, p.bound_flows + flows.unbound),
      ),
      card(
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
        `<span class="${drops ? "rose" : ""}">${fmt(drops, 0)} hardware drops</span>`,
        cpu?.busy,
      ),
    ].join("");
    $(".matrix").innerHTML =
      ports
        .map(
          ({ iq, oq, drops }, i) =>
            `<div class="${(i === 7 && stalled) || drops ? "rose" : iq + oq > 100 ? "amber" : "blue"}"><b>P${i}</b> <small>${["CDM1", "GDM1", "GDM2", "GDM3", "PPE1", "CDM2", "CDM3", "CDM4", "PPE2", "GDM4"][i]}</small><div>${iq} / ${oq}</div>${bar((iq + oq) / 1.28)}<small>${i === 7 ? (stalled ? "Stalled" : "Recycling") : fmt(drops, 0) + " drops"}</small></div>`,
        )
        .join("") || "<small>FE counters unavailable</small>";
    $(".radios").innerHTML = (t.radios || [])
      .map(
        (r) =>
          `<div><b>${esc(r.band || (r.frequency_mhz ? (r.frequency_mhz < 3000 ? "2.4 GHz" : r.frequency_mhz < 5925 ? "5 GHz" : "6 GHz") : r.name))}</b> ${esc([r.channel && "Ch " + r.channel, r.width].filter(Boolean).join(" · "))} <small>${r.station_count ?? r.clients ?? "—"} clients · ${fmt(r.aqm_drops, 0)} AQM drops</small></div>`,
      )
      .join("");
    topology();
    chart();
    table();
  }

  function select(key) {
    selected = key;
    topology();
    table();
  }
  function client(f) {
    const endpoint = f.pse_port === "GDM4" ? f.src : f.nat.split("->")[1] || f.dst;
    return (
      f.client_ip ||
      endpoint.replace(/^\[([^\]]+)\].*$/, "$1").replace(/^(\d+\.\d+\.\d+\.\d+):\d+$/, "$1") ||
      f.client_mac
    );
  }
  function topology() {
    const compact = matchMedia("(max-width: 650px)").matches;
    const soc = mode === "soc",
      t = data;
    const wifiActive = (t.ppe?.wifi_flows ?? flows.wifi) > 0;
    const hasWifi = wifiActive || t.radios?.length;
    const clients = new Map();
    for (const f of flows.entries) {
      const key = client(f);
      if (!key) continue;
      if (!clients.has(key))
        clients.set(key, { key, label: f.hostname || key, rate: 0, paths: [null, null, null] });
      const item = clients.get(key),
        rate = f.rate_bps / 1e6;
      item.rate += rate;
      item.paths[f.state !== "BND" ? 2 : (f.wifi ?? (f.band || f.egress === "Wi-Fi")) ? 1 : 0] += rate;
    }
    const activeClients = [...clients.values()]
      .sort((a, b) => Number(b.key === selected) - Number(a.key === selected) || b.rate - a.rate)
      .slice(0, 5);
    const lanes = [
      t.ppe?.hw_bytes != null ? t.hw_mbps : null,
      [...clients.values()].reduce((sum, c) => sum + c.paths[1], 0),
      t.mmio ? Math.max(0, t.mbps - t.hw_mbps) : null,
    ];
    const rate = (i) => (t.gdm?.[i] ? t.gdm[i].rx_mbps + t.gdm[i].tx_mbps : null);
    const left = soc
      ? [
          ["GDM1", status.model?.includes("5585") ? "Switch · ether2–4" : "Switch", rate(0)],
          ["GDM4", status.model?.includes("5585") ? "2.5G · ether1" : "Ethernet", rate(3)],
        ]
      : [["WAN", mbps(t.mmio ? t.mbps : null), t.mbps]];
    const center = soc
      ? [
          ["PPE1 + PPE2", mbps(lanes[0])],
          ["PSE + QDMA", fmt(watermark()) + "% used"],
          ["RV32 NPU", `${status.wdt_cores ?? "—"} / 8 cores`],
        ]
      : [
          ["PPE fast path", mbps(lanes[0])],
          ["Wi-Fi NPU", hasWifi ? mbps(lanes[1]) : "No radio"],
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
          : ["Wi-Fi NPU", wifiActive ? mbps(lanes[1]) : "Idle"];
    const right = soc
      ? [
          ["CDM1", "P0"],
          ["CPU", fmt(t.cpu?.[0]?.busy) + "% load"],
          ["CDM2", "P5"],
          ...(hasWifi ? [wifiNode] : []),
        ]
      : activeClients.map((c) => [c.label, mbps(c.rate), c.key]);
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
      list.forEach(([label, sub, key], i) => {
        const clickable = !soc && col === 2 && key;
        const highlight = wifiActive && (soc ? col === 2 && i === 3 : col === 1 && i === 1);
        const full = String(label);
        nodes.push(
          `<g transform="translate(${col * step} ${y(i, list.length) - 23})" class="${col === 1 ? colors[i] : ""} ${highlight || (clickable && key === selected) ? "picked" : ""}" ${clickable ? `role="button" tabindex="0" data-client="${esc(key)}"` : ""}><title>${esc(full)}</title><rect x="1" y="1" rx="7" width="142" height="44"/><text x="72" y="19">${esc(full.length > 17 ? full.slice(0, 16) + "…" : full)}</text><text class="caption" x="72" y="35">${esc(sub)}</text></g>`,
        );
      }),
    );
    $(".diagram").innerHTML =
      `<svg viewBox="0 0 ${2 * step + 144} ${height}" aria-label="Forwarding topology">${paths.join("")}${nodes.join("")}</svg>`;
    $(".diagram")
      .querySelectorAll("[data-client]")
      .forEach((el) => {
        el.onclick = () => select(el.dataset.client === selected ? "" : el.dataset.client);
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

  function table() {
    const bnd = $('[data-group="filter"] button').getAttribute("aria-pressed") === "true";
    const query = $("#npu-search").value.trim().toLowerCase();
    const rows = flows.entries.filter(
      (f) =>
        (!bnd || f.state === "BND") &&
        (!selected || client(f) === selected) &&
        Object.values(f).join(" ").toLowerCase().includes(query),
    );
    $(".counts").textContent =
      `${rows.length} shown · ${flows.bound ?? "—"} BND · ${flows.unbound ?? "—"} UNB`;
    $(".clear").hidden = !selected;
    $(".clear").textContent = selected + " ×";
    $("tbody").innerHTML =
      rows
        .map(
          (f) =>
            `<tr><td><b class="${f.state === "BND" ? "green" : "amber"}">${esc(f.state)}</b></td><td>${esc(f.proto)} <small>${esc(f.family)}</small></td><td>${f.hostname ? `<b class="blue">${esc(f.hostname)} </b>` : ""}${esc(f.src)} → ${esc(f.dst)}<small>${esc([f.band, f.rssi && f.rssi + " dBm"].filter(Boolean).join(" "))}</small></td><td>${esc(f.nat || "—")}</td><td title="${esc(f.pse_port)} · Q${f.nbq}">${esc(f.egress)}</td><td class="green">${fmt(f.rate_bps / 1e6, 3)}</td><td>${fmt(f.packets, 0)} / ${fmt(f.bytes, 0)}</td></tr>`,
        )
        .join("") ||
      `<tr><td colspan="7">${flows.available === false ? "PPE flow table unavailable" : "No matching flows"}</td></tr>`;
  }

  const firmwareHash = "#Firmware";
  const uploadIcon =
    '<svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 15V3m-5 5 5-5 5 5M4 13v6a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-6"/></svg>';
  const custom = (route) => route === hash || route === firmwareHash;
  const firmwareUrl = `http://${location.hostname}:8088/api/firmware`;
  const mib = (n) => (Number.isFinite(n) ? fmt(n / 1048576) + " MiB" : "—");
  let firmware = false,
    working = false,
    image = null,
    persistent = false,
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
        <label id="fw-drop">${uploadIcon}<strong>Drop a .itb image here</strong>
          <input id="fw-file" type="file" accept=".itb" aria-label="Choose firmware image"></label>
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
    for (const selector of ["#fw-sync", "#fw-clear", "#fw-file", "#fw-keep"]) $(selector).disabled = working;
    $("#fw-flash").disabled = working || !image?.valid || !image.compatible_match || !image.enough_space;
    $("#fw-reset").disabled = working || !persistent;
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
      const ponros = info.dist.toLowerCase() === "ponros";
      $("#fw-keep").checked = ponros;
      const hashes = [info.crc32 && "CRC32", info.sha1 && "SHA1", info.fit_sha256 && "SHA-256"]
        .filter(Boolean)
        .join(" / ");
      $("#fw-details").innerHTML = `<div class="tools">
        <strong>${esc(info.dist)} ${esc(info.version)}</strong><span>${esc(info.board)}</span>
        <span>${mib(info.size)}</span><code title="${esc(info.sha256)}">SHA-256 ${esc(info.sha256.slice(0, 16))}…</code>
        <span class="green">FIT ${hashes} ✓</span></div>
        ${info.needs_resize ? '<p class="amber">The fit volume will resize automatically.</p>' : ""}
        ${ponros ? "" : '<p class="amber">For PonWrt or OpenWrt, leave configuration unchecked for a clean installation. The router address may change.</p>'}
        ${info.enough_space ? "" : '<p class="rose">UBI storage is unavailable or has insufficient space.</p>'}`;
    }
    fwButtons();
  }

  function renderFirmware(data) {
    const { version: v, persist: p, ubi } = data;
    persistent = data.mode === "persistent";
    $("#fw-version").innerHTML =
      `<strong>${esc(v.DIST)} ${esc(v.VERSION)}</strong>Build ${esc(v.BUILD)} · Kernel ${esc(data.kernel)}<br>${esc(data.board)}`;
    $("#fw-mode").innerHTML = persistent
      ? '<strong class="green">Persistent (UBIFS)</strong>'
      : '<strong class="amber">RAMBoot (Volatile)</strong>';
    $("#fw-sync").hidden = !persistent;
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
    if (working || !file) return;
    if (!/\.itb$/i.test(file.name) || file.size < 4 * 1048576 || file.size > 60 * 1048576) {
      showImage(null, "Select a .itb image between 4 and 60 MiB.");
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
    if (working) return;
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
        const switching = action === "flash" && image.dist.toLowerCase() !== "ponros";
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
  let previous;
  function show(route) {
    let open = custom(route);
    const nextFirmware = route === firmwareHash;
    const page = document.getElementById("page");
    if (!standalone && (!page || !document.getElementById("app-switch"))) open = false;
    if (open && !standalone) {
      if (root.parentNode !== page) page.append(root);
      page.classList.add("npu-open");
      const nav = document.getElementById("app-switch");
      if (!active) previous = nav.querySelector('[aria-checked="true"]');
      if (previous?.classList.contains("active")) {
        previous.classList.remove("active");
        previous.dataset.npuRestore = "true";
      }
      for (const el of nav.querySelectorAll('[role="menuitemradio"]')) {
        const check = String(el.id === "id_" + route.slice(1));
        el.classList.toggle("active", check === "true");
        if (el.getAttribute("aria-checked") !== check) el.setAttribute("aria-checked", check);
      }
    } else if (!open) {
      page?.classList.remove("npu-open");
      for (const button of document.querySelectorAll("#id_NPU_Offload, #id_Firmware")) {
        button.classList.remove("active");
        button.setAttribute("aria-checked", "false");
      }
      if (previous?.dataset.npuRestore) {
        if (!document.querySelector("#app-switch .active")) previous.classList.add("active");
        delete previous.dataset.npuRestore;
      }
      if (active && !document.querySelector('#app-switch [aria-checked="true"]'))
        previous?.setAttribute("aria-checked", "true");
    }
    if (open === active && firmware === nextFirmware) return;
    $("dialog").close();
    $("#fw-confirm").close();
    firmware = nextFirmware;
    $(".npu-wrap").hidden = firmware;
    $("#fw-page").hidden = !firmware;
    active = open;
    root.hidden = !open;
    if (!open) {
      auth = "";
    }
    restart();
  }
  function integrate() {
    for (const [selector, mobile] of [
      ["#app-switch", false],
      ["#genMenu", true],
    ]) {
      const parent = document.querySelector(selector);
      if (!parent) continue;
      for (const [route, icon, label] of [
        [hash, chip, "NPU Offload"],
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
          else document.getElementById("id_NPU_Offload_alt").parentElement.after(li);
        } else parent.append(a);
      }
    }
    show(location.hash);
  }
  function boot() {
    standalone = document.body.classList.contains("npu-standalone");
    init();
    initFirmware();
    document.addEventListener("visibilitychange", restart);
    matchMedia("(max-width: 650px)").addEventListener("change", topology);
    if (standalone) {
      document.body.append(root);
      show(document.body.hasAttribute("data-firmware") ? firmwareHash : hash);
      return;
    }
    document.addEventListener(
      "click",
      (event) => {
        const link = event.target.closest("a, #app-switch [role=menuitemradio], #app-switch button");
        if (!link) return;
        if (custom(link.hash)) {
          event.preventDefault();
          event.stopImmediatePropagation();
          if (link.closest("#genMenu")) document.getElementById("genMenuButton")?.click();
          if (location.hash !== link.hash) window.history.pushState(null, "", link.hash);
          show(link.hash);
        } else if (
          active &&
          (link.closest("#app-switch") || /^#(Quick_Set|Advanced|WebFig|Terminal)/.test(link.hash))
        ) {
          show("");
        }
      },
      true,
    );
    window.addEventListener(
      "hashchange",
      (event) => {
        if (custom(location.hash)) event.stopImmediatePropagation();
        integrate();
      },
      true,
    );
    // WebFig selects its default app during sign-in, replacing an unknown initial hash.
    const initialHash = location.hash;
    let initialRoute = custom(initialHash) && document.getElementById("startup");
    new MutationObserver((records) => {
      if (initialRoute && !initialRoute.isConnected) {
        initialRoute = null;
        window.history.replaceState(null, "", initialHash);
      }
      if (records.some((r) => !root.contains(r.target))) integrate();
    }).observe(document.body, { childList: true, subtree: true });
    integrate();
  }
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", boot);
  else boot();
})();
