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
      <nav id="app-switch">${buttons("")}</nav>
      <ul id="genMenu">${buttons("_alt")}</ul><main id="page"></main>
      <script>
        window.routes = [];
        window.changes = 0;
        window.addEventListener("hashchange", () => changes++, true);
        function generateContent(hash) {
          routes.push(hash);
          if (!["#Quick_Set", "#Terminal"].includes(hash)) {
            id_WebFig.href = id_WebFig_alt.href = hash === "#WebFig" ? "#Interfaces" : hash;
          }
          document.querySelector("main").dataset.route = hash;
        }
        function generateMenu() {
          document.querySelector("main").append(document.createElement("div"));
        }
        window.onhashchange = e => { generateContent(e.target.location.hash); generateMenu(); };
      </script>` })
    : route.abort());
  let fixture = 0;
  async function load(hash) {
    await page.goto("http://fixture.invalid/webfig/?" + ++fixture + "#" + hash);
    await page.addScriptTag({ path: path.join(__dirname, "../assets/npu-cockpit.js") });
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
  for (const target of ["Interfaces", "IP:Addresses"]) {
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
  await load("PON");
  await check("PON", false);
  await click("WebFig");
  for (const name of ["WebFig", "Quick_Set", "Terminal"]) {
    await click("PON", "PON", true);
    await click(name, name === "WebFig" ? "Interfaces" : name, true);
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
  assert.deepEqual(await page.evaluate(() => routes.filter(h => /PON|Firmware|NPU/.test(h))), []);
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
