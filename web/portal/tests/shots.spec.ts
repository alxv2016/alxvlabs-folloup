import { expect, test, type Page } from "@playwright/test"
import { open } from "./open"

// A still of each state and drawer at phone width, in the project's theme, for the person to see beside Byte 90's
// own stills. Each on its own page load, the motion held still; written to shots/, never kept as a baseline. Every
// test fails on a console error or an uncaught one.

let errors: string[] = []
test.beforeEach(async ({ page }) => {
  errors = []
  page.on("console", (m) => void (m.type() === "error" && errors.push(m.text())))
  page.on("pageerror", (e) => void errors.push(String(e)))
  await page.emulateMedia({ reducedMotion: "reduce" })
  // KEY_STILLS_OLD_LOGO=1: the logo at its old 18 px, so the key's stills stand in the 48 px header the key toast's draft was
  // drawn in, to measure the toast alone against it (written as key_old_*).
  if (process.env.KEY_STILLS_OLD_LOGO)
    await page.addInitScript(() =>
      document.addEventListener("DOMContentLoaded", () => {
        const s = document.createElement("style")
        s.textContent = ":root{--size-portal-logo:18px}"
        document.head.append(s)
      }),
    )
})
test.afterEach(() => expect(errors).toEqual([]))

const still = async (page: Page, name: string, project: string) =>
  page.screenshot({ path: `shots/${name}_${project}.png`, fullPage: true, animations: "disabled" })

for (const fixture of ["default", "first-boot", "wrong-password"]) {
  test(`still: the page, ${fixture}`, async ({ page }, info) => {
    await open(page, info, fixture)
    await still(page, `page_${fixture}`, info.project.name)
  })
}

// The logo has its own token, --size-portal-logo (32 px): the mark 32 px tall, about 89 px wide, in a 56 px header
// (its 12 px padding twice and the mark). Before, it shared the 18 px icon token and stood 18 px tall, 50 px wide.
test("still: the page, default, logo at its own token", async ({ page }, info) => {
  test.skip(info.project.name !== "light", "light only")
  await open(page, info)
  await still(page, "page_default_logo_token", info.project.name)
})

test("the logo is 32 px tall in a 56 px header, and the icon token is not its size", async ({ page }, info) => {
  test.skip(info.project.name !== "light", "light only")
  await open(page, info)
  const box = (await page.locator(".logo svg").boundingBox())!
  console.log(`logo: ${box.width.toFixed(1)} × ${box.height.toFixed(1)} px`)
  expect(box.height).toBeCloseTo(32, 1)
  expect((await page.locator("header.top").boundingBox())!.height).toBeCloseTo(56, 1)
  const token = await page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue("--size-portal-logo").trim())
  expect(token).toBe("32px")
})

const drawers: [string, (page: Page) => Promise<void>][] = [
  ["nearby", (p) => p.getByRole("button", { name: /Scan networks/ }).click()],
  ["key_add", async (p) => {
    // The default holds a Gemini key: delete it first, so the row offers Add.
    await p.getByRole("button", { name: "Delete Gemini key" }).click()
    await p.getByRole("dialog").getByRole("button", { name: "Delete" }).click()
    await expect(p.getByRole("dialog")).toBeHidden()
    await p.getByRole("button", { name: "Add Gemini key" }).click()
  }],
  ["key_delete", (p) => p.getByRole("button", { name: "Delete Gemini key" }).click()],
  ["details", (p) => p.getByRole("button", { name: "Home network details" }).click()],
  ["set_by_hand", (p) => p.getByRole("button", { name: "Set by hand" }).click()],
]
for (const [name, openIt] of drawers) {
  test(`still: the ${name} drawer`, async ({ page }, info) => {
    await open(page, info)
    await openIt(page)
    await expect(page.getByRole("dialog")).toBeVisible()
    if (name === "nearby") await expect(page.getByRole("dialog").getByRole("radio", { name: /Home network/ })).toBeAttached()
    await page.waitForTimeout(400) // the library's fade under reduced motion; a still, not a check
    await page.screenshot({ path: `shots/drawer_${name}_${info.project.name}.png`, animations: "disabled" })
  })
}

// Nearby networks over a long list: the networks arrived, and a secure one picked with its form at the foot.
test("still: the nearby drawer, many networks and one picked", async ({ page }, info) => {
  await open(page, info, "many-nearby")
  await page.getByRole("button", { name: /Scan networks/ }).click()
  const sheet = page.getByRole("dialog")
  await expect(sheet.getByRole("radio", { name: /Workshop/ })).toBeAttached()
  await page.waitForTimeout(400) // the library's fade under reduced motion; a still, not a check
  await page.screenshot({ path: `shots/drawer_nearby_many_${info.project.name}.png`, animations: "disabled" })
  await sheet.getByRole("radio", { name: /Workshop/ }).click()
  await expect(sheet.getByRole("button", { name: "Join" })).toBeInViewport({ ratio: 1 })
  await page.screenshot({ path: `shots/drawer_nearby_picked_${info.project.name}.png`, animations: "disabled" })
})

// The Gemini key's toasts and the row's five words, one still each, at the foot of the page where the key's card is
// (the toast stands under the header whatever the scroll).
const keyStill = async (page: Page, name: string, project: string) => {
  await page.evaluate(() => window.scrollTo(0, document.body.scrollHeight))
  await page.waitForTimeout(250)
  await page.screenshot({ path: `shots/key_${process.env.KEY_STILLS_OLD_LOGO ? "old_" : ""}${name}_${project}.png`, animations: "disabled" })
}
const addKey = async (page: Page, key: string) => {
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill(key)
  await page.getByRole("button", { name: "Save" }).click()
  await expect(page.getByRole("dialog")).toBeHidden()
}
const keyRow = (page: Page) => page.locator('[data-agent-state="gemini"]')
test("still: the key saved, Wi-Fi not joined", async ({ page }, info) => {
  await open(page, info, "no-key-no-wifi")
  await addKey(page, "AIza-sample-key")
  await expect(page.locator("#toasts .toast strong")).toHaveText("Gemini key saved")
  await expect(keyRow(page)).toHaveText("Saved, not checked")
  await keyStill(page, "1_saved_wifi", info.project.name)
})
test("still: the key saved, Wi-Fi joined", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-sample-key")
  await expect(page.locator("#toasts .toast strong")).toHaveText("Gemini key saved")
  await expect(keyRow(page)).toHaveText("Checking…")
  await keyStill(page, "1b_saved_checking", info.project.name)
})
test("still: the key accepted", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-sample-key")
  await expect(page.locator("#toasts .toast strong")).toHaveText("Gemini accepted the key")
  await expect(keyRow(page)).toHaveText("Accepted")
  await keyStill(page, "2_accepted", info.project.name)
})
test("still: the key not accepted", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-refused-key")
  await expect(page.locator("#toasts .toast strong")).toHaveText("Gemini didn't accept the key")
  await expect(keyRow(page)).toHaveText("Not accepted")
  await keyStill(page, "3_not_accepted", info.project.name)
})
test("still: the key deleted", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Delete Gemini key" }).click()
  await page.getByRole("dialog").getByRole("button", { name: "Delete" }).click()
  await expect(page.getByRole("dialog")).toBeHidden()
  await expect(page.locator("#toasts .toast strong")).toHaveText("Gemini key deleted")
  await keyStill(page, "4_deleted", info.project.name)
})
test("still: the key's row while the check runs, and when a load finds a refusal", async ({ page }, info) => {
  await open(page, info, "key-checking")
  await expect(keyRow(page)).toHaveText("Checking…")
  await keyStill(page, "5_checking", info.project.name)
  await open(page, info, "key-refused")
  await expect(keyRow(page)).toHaveText("Not accepted")
  await keyStill(page, "6_refused_on_load", info.project.name)
})

// Sync time's two ends, with the Time card's foot 16 px above the screen's: the toast on a set clock, and the card's
// line on a refusal.
const syncStill = async (page: Page, name: string, project: string) => {
  await page.evaluate(() => window.scrollBy(0, document.querySelector("#time")!.getBoundingClientRect().bottom - (window.innerHeight - 16)))
  await page.mouse.move(0, 0)
  await page.screenshot({ path: `shots/time_${name}_${project}.png`, animations: "disabled" })
}
test("still: the time synced", async ({ page }, info) => {
  await open(page, info)
  await page.locator("#sync-time").click()
  await expect(page.locator("#toasts .toast strong")).toHaveText("Time synced")
  await syncStill(page, "1_synced", info.project.name)
})
test("still: the sync refused", async ({ page }, info) => {
  await open(page, info)
  await page.route("**/api/time**", (route) => route.continue({ headers: { ...route.request().headers(), "x-fail": "save_failed" } }))
  errors = []
  page.removeAllListeners("console") // the refusal's own status is logged as a console error
  await page.locator("#sync-time").click()
  await expect(page.locator("#err-time")).toHaveText("Could not sync the time")
  await syncStill(page, "2_sync_failed", info.project.name)
})

// A button's spinner while its request waits, one still each at the phone's width, with the motion held still (reduced
// motion): the page, and a zoom on the button's row. The writes are held back by the mock's `x-delay`.
const waits: [string, string, (p: Page) => Promise<void>, string][] = [
  ["1_scan_again", "scanning", (p) => p.getByRole("button", { name: /Scan networks/ }).click(), "#scan-again"],
  ["2_join", "many-nearby", async (p) => {
    await p.getByRole("button", { name: /Scan networks/ }).click()
    await p.getByRole("dialog").getByRole("radio", { name: /Workshop/ }).click()
    await p.locator("#pw").fill("sample-pass")
  }, "#join-go"],
  ["3_forget", "default", (p) => p.getByRole("button", { name: "Home network details" }).click(), "#forget-go"],
  ["4_key_save", "no-key", async (p) => {
    await p.getByRole("button", { name: "Add Gemini key" }).click()
    await p.locator("#key-input").fill("AIza-sample-key")
  }, "#key-save"],
  ["5_key_delete", "default", (p) => p.getByRole("button", { name: "Delete Gemini key" }).click(), "#key-delete-go"],
  ["6_sync_time", "default", async () => {}, "#sync-time"],
]
for (const [name, fixture, openIt, sel] of waits) {
  test(`still: the spinner in ${name}`, async ({ page }, info) => {
    await open(page, info, fixture)
    await openIt(page)
    await page.waitForTimeout(500)
    await page.route("**/api/**", (route) => {
      const req = route.request()
      return req.method() === "GET" ? route.continue() : route.continue({ headers: { ...req.headers(), "x-delay": "20000" } })
    })
    if (name !== "1_scan_again") await page.locator(sel).click()
    await expect(page.locator(sel)).toHaveAttribute("aria-busy", "true")
    await page.mouse.move(0, 0) // the pointer off the button: a hover fill is the pointer's, not the wait's
    await page.locator(sel).scrollIntoViewIfNeeded()
    await page.waitForTimeout(150)
    await page.screenshot({ path: `shots/spinner_${name}_${info.project.name}.png`, animations: "disabled" })
    const box = (await page.locator(sel).boundingBox())!
    const x = Math.max(0, box.x - 120)
    await page.screenshot({
      path: `shots/spinner_${name}_${info.project.name}_zoom.png`,
      animations: "disabled",
      clip: { x, y: box.y - 16, width: Math.min(box.width + 140, 390 - x), height: box.height + 32 },
    })
  })
}
