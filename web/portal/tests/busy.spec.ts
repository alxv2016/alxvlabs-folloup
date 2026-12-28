import { expect, test, type Locator, type Page } from "@playwright/test"
import { open } from "./open"

// A button waiting on its request: a spinner inside it, leading its unchanged label; aria-busy while it waits and gone
// after the reply; the buttons beside it dimmed as disabled ones; one turn a second only where motion is welcome. The
// mock answers a write at once, so each test holds the writes back by `x-delay` (the mock's own latency header). Every
// test fails on a console error or an uncaught one.

let errors: string[] = []
test.beforeEach(async ({ page }) => {
  errors = []
  // The browser logs a refused write's own status as a console error; the refusal is what the test walks.
  page.on("console", (m) => void (m.type() === "error" && !/^Failed to load resource: the server responded with a status of [45]\d\d/.test(m.text()) && errors.push(m.text())))
  page.on("pageerror", (e) => void errors.push(String(e)))
  await page.emulateMedia({ reducedMotion: "reduce" })
})
test.afterEach(() => expect(errors).toEqual([]))

/** Holds every write the page makes for `ms`, counting them; the polls (GET) are answered at once. */
async function slowWrites(page: Page, ms: number): Promise<string[]> {
  const seen: string[] = []
  await page.route("**/api/**", (route) => {
    const req = route.request()
    if (req.method() === "GET") return route.continue()
    seen.push(`${req.method()} ${new URL(req.url()).pathname}`)
    return route.continue({ headers: { ...req.headers(), "x-delay": String(ms) } })
  })
  return seen
}

const spinner = (btn: Locator) => btn.locator(".spin")
const dialog = (page: Page) => page.getByRole("dialog")

/** The spinner shows in the button, hidden from a screen reader, ahead of the label; the button reads busy. */
async function expectBusy(btn: Locator, label: string) {
  await expect(btn).toHaveAttribute("aria-busy", "true")
  await expect(btn).toHaveAttribute("aria-disabled", "true")
  await expect(spinner(btn)).toHaveCount(1)
  await expect(spinner(btn)).toHaveAttribute("aria-hidden", "true")
  await expect(spinner(btn).locator("svg")).toHaveCount(1)
  await expect(btn).toHaveText(label) // the label is unchanged: the spinner carries no text
  expect(await btn.evaluate((b) => b.firstElementChild?.classList.contains("spin"))).toBe(true) // it leads the label
  await expect(btn).toHaveCSS("opacity", "1") // the busy button keeps full strength, whatever its kind
  await expect(btn).toHaveCSS("cursor", "progress")
}
async function expectIdle(btn: Locator) {
  await expect(btn).not.toHaveAttribute("aria-busy", /.*/)
  await expect(btn).not.toHaveAttribute("aria-disabled", /.*/)
  await expect(spinner(btn)).toHaveCount(0)
}

// ---------------------------------------------------------------- the writes that answer in one request
test("Sync time: a spinner while the write waits, Set by hand dimmed, both back after the reply", async ({ page }, info) => {
  await open(page, info)
  const writes = await slowWrites(page, 1200)
  const sync = page.locator("#sync-time")
  await sync.click()
  await expectBusy(sync, "Sync time")
  await expect(page.locator("#hand-time")).toBeDisabled()
  await expect(page.locator("#hand-time")).toHaveCSS("opacity", "0.5")
  await expectIdle(sync)
  await expect(page.locator("#hand-time")).toBeEnabled()
  expect(writes).toEqual(["PUT /api/time"])
})

test("a second press while it waits sends no second write", async ({ page }, info) => {
  await open(page, info)
  const writes = await slowWrites(page, 1200)
  const sync = page.locator("#sync-time")
  await sync.click()
  await expectBusy(sync, "Sync time")
  await sync.click({ force: true })
  await sync.press("Enter")
  await expectIdle(sync)
  expect(writes).toEqual(["PUT /api/time"])
})

test("Forget: its spinner turns while the write waits, Close is dimmed, and the drawer closes after the reply", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Home network details" }).click()
  await expect(dialog(page)).toBeVisible()
  const writes = await slowWrites(page, 1200)
  const forget = page.locator("#forget-go")
  await forget.click()
  await expectBusy(forget, "Forget")
  await expect(dialog(page).getByRole("button", { name: "Close" })).toBeDisabled()
  await expect(dialog(page)).toBeHidden()
  await expectIdle(forget)
  expect(writes.length).toBe(1)
})

test("Save (the key): spinner while the write waits, Cancel dimmed, gone after the reply", async ({ page }, info) => {
  await open(page, info, "no-key")
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill("AIza-sample-key")
  const writes = await slowWrites(page, 1200)
  const save = page.locator("#key-save")
  await save.click()
  await expectBusy(save, "Save")
  await expect(dialog(page).getByRole("button", { name: "Cancel" })).toBeDisabled()
  await expect(dialog(page)).toBeHidden()
  await expectIdle(save)
  expect(writes).toEqual(["PUT /api/key"])
})

test("Delete (the key): spinner while the write waits, Cancel dimmed, gone after the reply", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Delete Gemini key" }).click()
  const writes = await slowWrites(page, 1200)
  const del = page.locator("#key-delete-go")
  await del.click()
  await expectBusy(del, "Delete")
  await expect(dialog(page).getByRole("button", { name: "Cancel" })).toBeDisabled()
  await expect(dialog(page)).toBeHidden()
  await expectIdle(del)
  expect(writes).toEqual(["DELETE /api/key"])
})

test("Save (the time by hand): spinner while the write waits, and none for a date it refuses before asking", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Set by hand" }).click()
  const save = page.locator("#hand-save")
  await page.locator("#hand-date").fill("")
  await save.click()
  await expect(page.locator("#err-hand")).toBeVisible()
  await expectIdle(save) // nothing was asked, so nothing waits
  await page.locator("#hand-date").fill("2026-12-20")
  await page.locator("#hand-clock").fill("09:30")
  const writes = await slowWrites(page, 1200)
  await save.click()
  await expectBusy(save, "Save")
  await expect(dialog(page)).toBeHidden()
  await expectIdle(save)
  expect(writes).toEqual(["PUT /api/time"])
})

test("a refused write ends the wait too: the button is back, the line says why", async ({ page }, info) => {
  await open(page, info, "no-key")
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill("AIza-sample-key")
  await page.route("**/api/key**", (route) => route.fulfill({ status: 400, contentType: "application/json", body: JSON.stringify({ error: "bad_value" }) }))
  const save = page.locator("#key-save")
  await save.click()
  await expect(page.locator("#err-key")).toBeVisible()
  await expectIdle(save)
  await expect(dialog(page).getByRole("button", { name: "Cancel" })).toBeEnabled()
})

// The unit answers a forget still saved, or a disconnect still joined, at its half second's end as a refusal; the
// page says it in the words it already has.
test("a forget the unit could not erase says Could not forget", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Home network details" }).click()
  await page.route("**/api/wifi/saved**", (route) => route.fulfill({ status: 500, contentType: "application/json", body: JSON.stringify({ error: "save_failed" }) }))
  await page.locator("#forget-go").click()
  await expect(page.locator("#err-forget")).toHaveText("Could not forget")
  await expect(dialog(page)).toBeVisible()
})

test("a disconnect the station has not finished says Could not disconnect", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: /Scan networks/ }).click()
  await dialog(page).getByRole("radio", { name: /Home network/ }).click()
  const go = page.locator("#join-go")
  await expect(go).toHaveText("Disconnect")
  await page.route("**/api/wifi/disconnect**", (route) => route.fulfill({ status: 503, contentType: "application/json", body: JSON.stringify({ error: "busy" }) }))
  await go.click()
  await expect(page.locator("#err-join")).toHaveText("Could not disconnect")
})

// ---------------------------------------------------------------- the waits the unit answers by state
test("Scan again: a spinner while the unit scans, Cancel dimmed, and none once the list is in", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: /Scan networks/ }).click()
  const again = page.locator("#scan-again")
  await expectBusy(again, "Scan again")
  await expect(dialog(page).getByRole("button", { name: "Cancel" }).first()).toBeDisabled()
  await expect(dialog(page).getByRole("radio", { name: /Home network/ })).toBeAttached()
  await expectIdle(again)
})

test("Scan again after a failed scan: no spinner, and the button asks again", async ({ page }, info) => {
  await open(page, info, "scan-failed")
  await page.getByRole("button", { name: /Scan networks/ }).click()
  const again = page.locator("#scan-again")
  await expect(page.locator("#nearby-empty-line")).toHaveText("Couldn't scan")
  await expectIdle(again)
  await expect(again).toBeEnabled()
})

test("Join: a spinner while the unit joins, and Disconnect while it lets go", async ({ page }, info) => {
  await open(page, info, "many-nearby")
  await page.getByRole("button", { name: /Scan networks/ }).click()
  await dialog(page).getByRole("radio", { name: /Workshop/ }).click()
  await page.locator("#pw").fill("sample-pass")
  const go = page.locator("#join-go")
  await expect(go).toHaveText("Join")
  await expectIdle(go)
  const writes = await slowWrites(page, 1200)
  await go.click()
  await expectBusy(go, "Join")
  await expect(dialog(page).getByRole("button", { name: "Cancel" }).last()).toBeDisabled()
  await expect(dialog(page)).toBeHidden()
  expect(writes).toEqual(["POST /api/wifi/join"])

  // The network now in use: its row's action is Disconnect, and it waits the same way.
  await page.getByRole("button", { name: /Scan networks/ }).click()
  await expect(dialog(page).getByRole("radio", { name: /Workshop/ })).toBeAttached()
  await dialog(page).getByRole("radio", { name: /Workshop/ }).click()
  await expect(go).toHaveText("Disconnect")
  await go.click()
  await expectBusy(go, "Disconnect")
  await expect(go).toHaveText("Join")
  await expectIdle(go)
})

// ---------------------------------------------------------------- the motion
test.describe("the turn", () => {
  test("one turn a second, linear, where motion is welcome", async ({ page }, info) => {
    await page.emulateMedia({ reducedMotion: "no-preference" })
    await open(page, info)
    await slowWrites(page, 1500)
    const sync = page.locator("#sync-time")
    await sync.click()
    await expectBusy(sync, "Sync time")
    const css = await spinner(sync).locator("svg").evaluate((s) => {
      const c = getComputedStyle(s)
      return { name: c.animationName, duration: c.animationDuration, timing: c.animationTimingFunction, count: c.animationIterationCount }
    })
    expect(css).toEqual({ name: "spin", duration: "1s", timing: "linear", count: "infinite" })
    await expectIdle(sync)
  })

  test("still under reduced motion: the spinner shows and nothing turns", async ({ page }, info) => {
    await page.emulateMedia({ reducedMotion: "reduce" })
    await open(page, info)
    await slowWrites(page, 1500)
    const sync = page.locator("#sync-time")
    await sync.click()
    await expectBusy(sync, "Sync time")
    const name = await spinner(sync).locator("svg").evaluate((s) => getComputedStyle(s).animationName)
    expect(name).toBe("none")
    await expectIdle(sync)
  })

  test("the spinner is the icon token's size, and the button's own gap leads the label", async ({ page }, info) => {
    await open(page, info)
    await slowWrites(page, 1500)
    const sync = page.locator("#sync-time")
    await sync.click()
    await expectBusy(sync, "Sync time")
    const m = await sync.evaluate((b) => {
      const s = b.querySelector(".spin")!.getBoundingClientRect()
      const gap = getComputedStyle(b).columnGap
      const root = getComputedStyle(document.documentElement)
      return { w: s.width, h: s.height, gap, icon: root.getPropertyValue("--size-portal-icon").trim(), compact: root.getPropertyValue("--space-portal-compact").trim() }
    })
    expect(`${m.w}px ${m.h}px`).toBe(`${m.icon} ${m.icon}`)
    expect(m.gap).toBe(m.compact)
    await expectIdle(sync)
  })
})

// Cancel is dimmed while a write waits, but the drawer is never a trap: Escape still closes it, and the buttons come back.
test("Escape still closes a drawer whose write waits, and the buttons are given back", async ({ page }, info) => {
  await open(page, info)
  await page.getByRole("button", { name: "Delete Gemini key" }).click()
  await slowWrites(page, 1500)
  const del = page.locator("#key-delete-go")
  await del.click()
  await expectBusy(del, "Delete")
  await page.keyboard.press("Escape")
  await expect(dialog(page)).toBeHidden()
  await expectIdle(del)
  await expect(page.locator(".sheet-actions:has(#key-delete-go) button.btn.outline")).toBeEnabled()
})

// A neighbour that was disabled before the wait is the page's own to hold: the wait gives back only what it took.
test("a neighbour already disabled stays disabled after the wait, while the others come back", async ({ page }, info) => {
  await open(page, info)
  // The Time card's row has one neighbour, so the test adds a second beside it, and disables the first as the page would.
  await page.evaluate(() => {
    const row = document.querySelector(".btns:has(#sync-time)")!
    const extra = document.createElement("button")
    extra.className = "btn outline"
    extra.id = "extra"
    extra.textContent = "Extra"
    row.append(extra)
    ;(document.querySelector("#hand-time") as HTMLButtonElement).disabled = true
  })
  await slowWrites(page, 1200)
  const sync = page.locator("#sync-time")
  await sync.click()
  await expectBusy(sync, "Sync time")
  await expect(page.locator("#hand-time")).toBeDisabled()
  await expect(page.locator("#extra")).toBeDisabled()
  await expectIdle(sync)
  await expect(page.locator("#extra")).toBeEnabled()
  await expect(page.locator("#hand-time")).toBeDisabled()
})

// A join is a 202 and a poll: the spinner has to ride the polls that still say "connecting", and go when the join settles.
test("Join: the spinner stays through a poll that still says joining, and clears when the join settles", async ({ page }, info) => {
  await open(page, info, "many-nearby")
  await page.getByRole("button", { name: /Scan networks/ }).click()
  await dialog(page).getByRole("radio", { name: /Workshop/ }).click()
  await page.locator("#pw").fill("sample-pass")
  // Every poll while held reads "connecting", as the unit says it for as long as the join takes.
  let hold = true
  let polls = 0
  await page.route("**/api/state**", async (route) => {
    if (!hold) return route.continue()
    const res = await route.fetch()
    const body = await res.json()
    Object.assign(body.wifi, { state: "connecting", ssid: "Workshop", failure: "none" })
    for (const n of body.wifi.saved) Object.assign(n, { connected: false, ip: null }) // a unit still joining is on no network
    polls++
    return route.fulfill({ response: res, json: body })
  })
  const go = page.locator("#join-go")
  await go.click()
  await expectBusy(go, "Join")
  const first = polls
  await expect.poll(() => polls, { timeout: 12_000 }).toBeGreaterThanOrEqual(first + 2) // two polls have been drawn
  await expectBusy(go, "Join")
  await expect(dialog(page)).toBeVisible()
  hold = false // the unit settles: the mock's join lands connected
  await expect(dialog(page)).toBeHidden()
  await expectIdle(go)
})
