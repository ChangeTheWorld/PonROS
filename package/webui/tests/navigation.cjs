const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const path = require("node:path");

async function test(browser) {
  const page = await browser.newPage();
  const errors = [];
  page.on("pageerror", error => errors.push(error.message));
  const buttons = suffix => ["Quick_Set", "WebFig", "Terminal"].map(name =>
    `<a role="menuitemradio" id="id_${name}${suffix}" href="#${name}"><span>${name}</span></a>`
  ).join("");
  await page.route("**/*", route => route.request().isNavigationRequest()
    ? route.fulfill({ contentType: "text/html", body: `
      <div id="startup"></div>
      <nav id="app-switch">${buttons("")}</nav>
      <ul id="genMenu">${buttons("_alt")}</ul><main id="page"></main>
      <script>
        window.routes = [];
        window.changes = 0;
        window.addEventListener("hashchange", () => changes++, true);
        const custom = hash => ["#PON", "#Firmware", "#NPU_Offload"].includes(hash);
        function generateContent(hash) {
          routes.push(hash);
          if (!["#Quick_Set", "#Terminal"].includes(hash)) {
            id_WebFig.href = id_WebFig_alt.href = hash === "#WebFig" ? "#Interface" : hash;
          }
          document.querySelector("main").dataset.route = custom(hash) ? "#Interface" : hash;
        }
        function generateMenu() {
          document.querySelector("main").append(document.createElement("div"));
        }
        function nativeRoute(event) {
          generateContent(event.target.location.hash);
          generateMenu();
        }
        function loadSkin() {
          startup.hidden = true;
          window.onhashchange = nativeRoute;
          generateContent(location.hash);
        }
        if (!location.search.includes("delayed")) window.onhashchange = nativeRoute;
      </script>` })
    : route.abort());
  let fixture = 0;
  async function load(hash, delayed = false) {
    await page.goto("http://fixture.invalid/webfig/?" + ++fixture + (delayed ? "&delayed" : "") + "#" + hash);
    await page.addScriptTag({ path: path.join(__dirname, "../assets/npu-cockpit.js") });
    if (delayed) await page.evaluate(() => loadSkin());
  }
  async function checkAdvanced(expected) {
    assert.deepEqual(await page.evaluate(() => [id_WebFig.hash, id_WebFig_alt.hash]), [expected, expected]);
  }
  async function check(hash, native) {
    await page.waitForFunction(([hash, native]) =>
      location.hash === hash && document.querySelector("main").classList.contains("npu-open") !== native &&
      (!native || routes.at(-1) === hash), ["#" + hash, native], { timeout: 3000 });
    assert.deepEqual(errors, []);
  }
  async function click(name, target = name, mobile = false) {
    const native = !["PON", "Firmware", "NPU_Offload"].includes(name);
    const before = await page.evaluate(() => routes.length);
    await page.locator("#id_" + name + (mobile ? "_alt" : "") + " span").click();
    if (native) await page.waitForFunction(n => routes.length > n, before);
    await check(target, native);
    assert.equal(await page.evaluate(() => routes.length), before + Number(native));
  }
  for (const name of ["PON", "Firmware", "NPU_Offload"]) {
    await load("Quick_Set");
    await click(name);
    await click("WebFig");
  }
  for (const target of ["Interface", "IP:Addresses"]) {
    await page.evaluate(hash => { location.hash = hash; }, target);
    await check(target, true);
    await click("PON");
    await click("WebFig", target);
  }
  for (const name of ["WebFig", "Quick_Set"]) {
    await load("Terminal");
    await click("Firmware");
    await click(name);
  }
  for (const name of ["NPU_Offload", "PON", "Firmware"]) {
    await load(name, true);
    await check(name, false);
    assert.equal(await page.locator("main").getAttribute("data-route"), "#Interface");
    await checkAdvanced("#WebFig");
    if (name === "NPU_Offload") {
      await page.evaluate(() => { id_WebFig.href = id_WebFig_alt.href = "#Interface"; });
      await click("WebFig", "Interface");
    } else {
      await click("WebFig");
    }
    assert.deepEqual(await page.locator("#app-switch .active").evaluateAll(items =>
      items.map(item => [item.id, item.getAttribute("aria-checked")])), [["id_WebFig", "true"]]);
  }
  await load("Firmware");
  await page.evaluate(() => {
    history.replaceState(null, "", "#Interface");
    startup.hidden = true;
  });
  await check("Firmware", false);

  await load("NPU_Offload", true);
  await click("Quick_Set");
  await click("WebFig");
  await page.evaluate(() => { location.hash = "#IP:Addresses"; });
  await check("IP:Addresses", true);
  await page.evaluate(() => { id_WebFig.href = id_WebFig_alt.href = "#Firmware"; });
  await checkAdvanced("#IP:Addresses");
  await click("PON");
  await page.evaluate(() => {
    id_WebFig_alt.href = "#PON";
    id_WebFig_alt.click();
  });
  await check("IP:Addresses", true);

  await load("PON", true);
  await check("PON", false);
  await click("WebFig");
  for (const name of ["WebFig", "Quick_Set", "Terminal"]) {
    await click("PON", "PON", true);
    await click(name, name === "WebFig" ? "Interface" : name, true);
  }
  await click("NPU_Offload");
  await click("PON");
  await click("Firmware");
  await click("Quick_Set");
  for (const hash of ["Firmware", "PON", "NPU_Offload", "Terminal"]) {
    const before = await page.evaluate(() => changes);
    await page.goBack();
    await page.waitForFunction(n => changes > n, before);
    await check(hash, hash === "Terminal");
  }
  for (const hash of ["NPU_Offload", "PON", "Firmware", "Quick_Set"]) {
    const before = await page.evaluate(() => changes);
    await page.goForward();
    await page.waitForFunction(n => changes > n, before);
    await check(hash, hash === "Quick_Set");
  }
  assert.deepEqual(await page.evaluate(() => routes.filter(h => /PON|Firmware|NPU/.test(h))), ["#PON"]);

  // Verify mobile (<992px) keeps .sidenav/#Burger visible while desktop (>=992px) hides .sidenav.
  const layout = await browser.newPage({ viewport: { width: 390, height: 844 } });
  await layout.setContent(`
    <div id="page" class="grid npu-open">
      <header><div id="identity"></div></header>
      <nav class="sidenav"><div class="burger"><button id="Burger">Menu</button></div></nav>
      <main id="native-main">Native</main>
      <div id="npu-cockpit-root">Custom</div>
    </div>`);
  await layout.addStyleTag({ path: path.join(__dirname, "../assets/npu-cockpit.css") });
  assert.deepEqual(await layout.evaluate(() => ({
    burger: getComputedStyle(document.querySelector(".sidenav")).display,
    main: getComputedStyle(document.getElementById("native-main")).display,
    areas: getComputedStyle(document.getElementById("page")).gridTemplateAreas,
  })), { burger: "block", main: "none", areas: '"mc tc" "cc cc"' });
  await layout.setViewportSize({ width: 1280, height: 800 });
  assert.deepEqual(await layout.evaluate(() => ({
    burger: getComputedStyle(document.querySelector(".sidenav")).display,
    main: getComputedStyle(document.getElementById("native-main")).display,
    areas: getComputedStyle(document.getElementById("page")).gridTemplateAreas,
  })), { burger: "none", main: "none", areas: '"tc tc" "cc cc"' });
  await layout.close();

  console.log("WebFig navigation passed");
}

(async () => {
  const browser = await chromium.launch();
  try {
    await test(browser);
  } finally {
    await browser.close();
  }
})();
