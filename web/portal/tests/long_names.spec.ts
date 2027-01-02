import { expect, test, type Locator, type Page } from "@playwright/test"
import { open } from "./open"

// A network's name at its longest, 32 bytes with no space to break at, on a 320 px phone, the narrowest the page is
// held to: it takes more lines and pushes nothing off the screen, in the list, the drawers and the lines that say it.

const WIDE = "W".repeat(32)
const CHINESE = "办公室无线网络请勿连5G" // 32 bytes
const UNSAVED = "客厅无线网络访客专用2G" // 32 bytes, in the scan's list only, so joining it asks for a password

/** Nothing scrolls sideways: not the page, not a drawer. */
async function fits(page: Page): Promise<void> {
  expect(await page.evaluate(() => document.documentElement.scrollWidth)).toBeLessThanOrEqual(320)
  const over = await page.evaluate(() => [...document.querySelectorAll("ui-drawer-content:not([hidden])")].map((e) => e.scrollWidth - e.clientWidth))
  expect(Math.max(0, ...over)).toBe(0)
}
async function onScreen(control: Locator): Promise<void> {
  const box = (await control.boundingBox())!
  expect(box.x).toBeGreaterThanOrEqual(0)
  expect(box.x + box.width).toBeLessThanOrEqual(320)
}

for (const language of ["en", "zh_CN"]) {
  test(`${language}: a long network name wraps and pushes nothing off a 320 px phone`, async ({ page }, info) => {
    await page.setViewportSize({ width: 320, height: 568 })
    await page.emulateMedia({ reducedMotion: "reduce" })
    await open(page, info, "long-names")
    if (language !== "en") {
      await page.locator("#sel-lang").selectOption(language)
      await expect(page.locator("html")).toHaveAttribute("lang", "zh-Hans")
    }

    await fits(page)
    for (const ssid of [WIDE, CHINESE, "Studio"]) await onScreen(page.locator(`#saved [data-details="${ssid}"]`))
    const height = async (ssid: string) => (await page.locator(`#saved .net:has([data-details="${ssid}"])`).boundingBox())!.height
    expect(await height("Studio")).toBe(48) // a short name's row keeps its height
    expect(await height(CHINESE)).toBeGreaterThan(48)

    await page.locator("#scan-item").click()
    await expect(page.getByRole("dialog")).toBeVisible()
    await page.locator(`[data-pick="${UNSAVED}"]`).click()
    await expect(page.locator("#pw-label")).toContainText(UNSAVED)
    await expect(page.locator("#join-hint")).toContainText(WIDE)
    await fits(page)
    for (const control of ["#pw-group", "#join-go"]) await onScreen(page.locator(control))
    await page.keyboard.press("Escape")
    await expect(page.getByRole("dialog")).toBeHidden()

    await page.locator(`[data-details="${WIDE}"]`).click()
    await expect(page.locator("#net-title")).toHaveText(WIDE)
    await fits(page)
    await onScreen(page.locator("#forget-go"))
  })
}

// The card's two lines that say a name: a join under way, and one the network refused.
for (const [line, wifi] of [
  ["#status-wifi", { state: "connecting", ssid: WIDE, failure: "none" }],
  ["#err-wifi", { state: "idle", ssid: null, failure: "wrong_password" }],
] as const) {
  test(`a long network name in ${line} stays on a 320 px phone`, async ({ page }, info) => {
    await page.setViewportSize({ width: 320, height: 568 })
    await page.route("**/api/state**", async (route) => {
      const res = await route.fetch()
      const state = await res.json()
      Object.assign(state.wifi, wifi)
      for (const n of state.wifi.saved) Object.assign(n, { connected: false, rejected: wifi.failure !== "none" && n.ssid === WIDE })
      await route.fulfill({ response: res, json: state })
    })
    await open(page, info, "long-names")
    await expect(page.locator(line)).toContainText(WIDE)
    await fits(page)
    await onScreen(page.locator(`#saved [data-details="${WIDE}"]`))
  })
}
