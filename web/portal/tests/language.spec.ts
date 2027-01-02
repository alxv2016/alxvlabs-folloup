import { expect, test, type Page } from "@playwright/test"
import { open, stateOf } from "./open"

// The page in the Sticky's language: the Language card changes it, the page follows a change made on the Sticky, a
// refused change says so and goes back, and before the first answer the page speaks the language it last knew. In
// Chinese no English is left but names, and nothing runs past a 320 px phone. Every test fails on a console error or
// an uncaught one.

let errors: string[] = []
test.beforeEach(async ({ page }) => {
  errors = []
  // The browser logs a refused write's status, and a dropped one, as a console error; each is what a test walks.
  page.on("console", (m) => void (m.type() === "error" && !/^Failed to load resource: (the server responded with a status of [45]\d\d|net::ERR_FAILED)/.test(m.text()) && errors.push(m.text())))
  page.on("pageerror", (e) => void errors.push(String(e)))
  await page.emulateMedia({ reducedMotion: "reduce" })
})
test.afterEach(() => expect(errors).toEqual([]))

const select = (page: Page) => page.locator("#sel-lang")
const htmlLang = (page: Page) => page.locator("html")
const recent = (page: Page) => page.locator("#networks h2")

async function choose(page: Page, language: "en" | "zh_CN"): Promise<void> {
  await select(page).selectOption(language)
  await expect(htmlLang(page)).toHaveAttribute("lang", language === "en" ? "en" : "zh-Hans")
}

// What the page shows and what it names to a screen reader, with the names that stay as they are taken out.
const NAMES = ["Home network", "Studio", "Cabin", "Neighbours 5G", "Cafe guest", "FolloUp", "Gemini", "Wi-Fi", "API", "AI", "English", "UTC", "IP"]
async function englishIn(page: Page): Promise<string[]> {
  const said = await page.evaluate(() => {
    const shown = (e: Element) => (e as HTMLElement).getClientRects().length > 0
    const names = [...document.querySelectorAll("[aria-label], [placeholder]")].filter(shown)
    return [document.body.innerText, ...names.map((e) => `${e.getAttribute("aria-label") ?? ""} ${e.getAttribute("placeholder") ?? ""}`)].join("\n")
  })
  const rest = NAMES.reduce((text, name) => text.split(name).join(" "), said)
  return rest.match(/[A-Za-z]{2,}/g) ?? []
}

test("the Language card turns the whole page to Chinese and back", async ({ page }, info) => {
  await open(page, info)
  await expect(htmlLang(page)).toHaveAttribute("lang", "en")
  await expect(select(page)).toHaveValue("en")
  await expect(page.getByRole("combobox", { name: "Language" })).toHaveValue("en")
  await expect(select(page).locator("option")).toHaveText(["English", "中文"])

  await choose(page, "zh_CN")
  expect((await stateOf(page)).language).toBe("zh_CN")
  await expect(select(page)).toHaveValue("zh_CN")
  await expect(select(page).locator("option")).toHaveText(["English", "中文"])
  await expect(page.locator("#language h2")).toHaveText("语言")
  await expect(recent(page)).toHaveText("最近的网络")
  await expect(page.locator("#time-big")).toHaveText("下午2:32")
  await expect(page.locator("#time-date")).toHaveText("2026年12月20日 星期日")
  await expect(page.locator("#sel-zone option:checked")).toHaveText("太平洋时间")
  await expect(page.locator("#sync-time")).toHaveText("同步时间")
  await expect(page.locator('[data-agent-state="gemini"]')).toHaveText("已通过")
  await expect(page.getByRole("button", { name: "删除 Gemini 密钥" })).toHaveText("删除")
  await expect(page.getByRole("button", { name: "Home network 详情" })).toBeVisible()
  expect(await englishIn(page)).toEqual([])

  await choose(page, "en")
  await expect(recent(page)).toHaveText("Recent networks")
  await expect(page.locator("#time-big")).toHaveText("2:32\u00a0PM")
  await expect(page.locator("#time-date")).toHaveText("Sunday, 20 December 2026")
})

const drawers: [string, (page: Page) => Promise<void>][] = [
  ["the nearby networks", async (p) => { await p.locator("#scan-item").click(); await expect(p.locator('[data-pick="Neighbours 5G"]')).toBeVisible(); await p.locator('[data-pick="Neighbours 5G"]').click() }],
  ["a network's details", (p) => p.locator('[data-details="Home network"]').click()],
  ["Delete key", (p) => p.locator('[data-key-act="delete"]').click()],
  ["Add key", async (p) => {
    await p.locator('[data-key-act="delete"]').click()
    await p.locator("#key-delete-go").click()
    await expect(p.getByRole("dialog")).toBeHidden()
    await expect(p.locator("#toasts .toast strong")).toHaveText("Gemini 密钥已删除")
    await p.locator('[data-key-act="add"]').click()
  }],
  ["Set by hand", (p) => p.locator("#hand-time").click()],
]
for (const [name, openIt] of drawers) {
  test(`in Chinese, ${name} says no English`, async ({ page }, info) => {
    await open(page, info)
    await choose(page, "zh_CN")
    await openIt(page)
    await expect(page.getByRole("dialog")).toBeVisible()
    await expect.poll(() => englishIn(page)).toEqual([])
    await page.screenshot({ path: `shots/zh_${name.replace(/\W+/g, "_")}_${info.project.name}.png`, animations: "disabled" })
  })
}

test("the page follows a change made on the Sticky", async ({ page }, info) => {
  await open(page, info)
  const res = await page.request.put(`/api/language${new URL(page.url()).search}`, { data: { language: "zh_CN" } })
  expect(res.status()).toBe(200)
  await expect(htmlLang(page)).toHaveAttribute("lang", "zh-Hans")
  await expect(select(page)).toHaveValue("zh_CN")
  await expect(recent(page)).toHaveText("最近的网络")
})

test("a change the Sticky refuses says Could not save and goes back", async ({ page }, info) => {
  await open(page, info, "save-failed")
  await select(page).selectOption("zh_CN")
  await expect(page.locator("#err-lang")).toHaveText("Could not save")
  await expect(select(page)).toHaveValue("en")
  await expect(htmlLang(page)).toHaveAttribute("lang", "en")
})

test("in Chinese, a refused change says so in Chinese and goes back to it", async ({ page }, info) => {
  await open(page, info)
  await choose(page, "zh_CN")
  await page.route("**/api/language**", (r) => r.fulfill({ status: 500, json: { error: "save_failed" } }))
  await select(page).selectOption("en")
  await expect(page.locator("#err-lang")).toHaveText("保存失败")
  await expect(select(page)).toHaveValue("zh_CN")
  await expect(htmlLang(page)).toHaveAttribute("lang", "zh-Hans")
})

test("before the Sticky answers, the page speaks the language it last knew", async ({ page }, info) => {
  await open(page, info)
  await choose(page, "zh_CN")
  await page.route("**/api/**", (r) => r.abort())
  await page.reload()
  await expect(page.locator("#banner")).toHaveText("无法连接 FolloUp。请重新连接它的 Wi-Fi。正在重试…")
  await expect(recent(page)).toHaveText("最近的网络")
  await expect(htmlLang(page)).toHaveAttribute("lang", "zh-Hans")
})

test("with no language known and no answer, the page speaks English", async ({ page }) => {
  await page.route("**/api/**", (r) => r.abort())
  await page.goto("/")
  await expect(page.locator("#banner")).toHaveText("Can't reach FolloUp. Join its Wi-Fi again. Trying…")
  await expect(recent(page)).toHaveText("Recent networks")
})

test("in Chinese on a 320 px phone, nothing runs off the side, on the page or in a drawer", async ({ page }, info) => {
  await page.setViewportSize({ width: 320, height: 568 })
  await open(page, info)
  await choose(page, "zh_CN")
  const wide = () => page.evaluate(() => Math.max(document.documentElement.scrollWidth, ...[...document.querySelectorAll("ui-drawer-content:not([hidden])")].map((e) => e.scrollWidth)))
  expect(await wide()).toBeLessThanOrEqual(320)
  for (const [, openIt] of drawers) {
    await page.reload()
    await expect(htmlLang(page)).toHaveAttribute("lang", "zh-Hans")
    await expect(page.locator("#page")).not.toHaveAttribute("inert", /.*/)
    await openIt(page)
    await expect(page.getByRole("dialog")).toBeVisible()
    expect(await wide()).toBeLessThanOrEqual(320)
  }
})
