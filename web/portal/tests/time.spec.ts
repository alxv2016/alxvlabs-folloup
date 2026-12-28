import { expect, test, type Page } from "@playwright/test"
import { open } from "./open"

// The Time card: the clock as the Sticky's bar says it, 12-hour with AM or PM, and Sync time, whose spinner stays at
// least 1 s from the press. The new time shows as soon as the unit answers, the spinner still turning; "Time synced",
// or the card's "Could not sync the time", comes in the frame the spinner leaves. Set by hand and the time zone say
// nothing when they land. Sync time names its moment the phone's clock, which leaves the unit's network time on; Set by
// hand names a time set by hand. Every test fails on a console error or an uncaught one.

let errors: string[] = []
test.beforeEach(async ({ page }) => {
  errors = []
  // The browser logs a refused write's status, and a dropped one, as a console error; each is what a test walks.
  page.on("console", (m) => void (m.type() === "error" && !/^Failed to load resource: (the server responded with a status of [45]\d\d|net::ERR_FAILED)/.test(m.text()) && errors.push(m.text())))
  page.on("pageerror", (e) => void errors.push(String(e)))
  await page.emulateMedia({ reducedMotion: "reduce" })
})
test.afterEach(() => expect(errors).toEqual([]))

const clock = (page: Page) => page.locator("#time-big").evaluate((e) => e.textContent) // as written, the no-break space too
const toastCard = (page: Page) => page.locator("#toasts .toast")
const line = (page: Page) => page.locator("#err-time")
const sync = (page: Page) => page.locator("#sync-time")

/** Writes the mock unit's clock from outside the page, as another phone would; the page's poll brings it. */
async function setClock(page: Page, local: string) {
  const res = await page.request.put(`/api/time${new URL(page.url()).search}`, { data: { local } })
  expect(res.status()).toBe(200)
}

// ---------------------------------------------------------------- 12-hour time
const times: [string, string][] = [
  ["00:00", "12:00\u00a0AM"],
  ["00:05", "12:05\u00a0AM"],
  ["09:05", "9:05\u00a0AM"],
  ["11:59", "11:59\u00a0AM"],
  ["12:00", "12:00\u00a0PM"],
  ["13:00", "1:00\u00a0PM"],
  ["19:10", "7:10\u00a0PM"],
  ["23:59", "11:59\u00a0PM"],
]
for (const [set, says] of times) {
  test(`the clock says ${set} as ${says.replace("\u00a0", " ")}`, async ({ page }, info) => {
    await open(page, info)
    await setClock(page, `2026-12-27T${set}:00`)
    await expect.poll(() => clock(page)).toBe(says)
    await expect(page.locator("#time-date")).toHaveText("Sunday, 27 December 2026")
  })
}

test("a time not set stays --:--", async ({ page }, info) => {
  await open(page, info, "first-boot")
  expect(await clock(page)).toBe("--:--")
  await expect(page.locator("#time-date")).toHaveText("Time not set")
})

test("the widest time holds one line on a 320 px phone", async ({ page }, info) => {
  await page.setViewportSize({ width: 320, height: 568 })
  await open(page, info)
  await setClock(page, "2026-12-27T00:00:00")
  await expect.poll(() => clock(page)).toBe("12:00\u00a0AM")
  const lines = await page.locator("#time-big").evaluate((b) => Math.round(b.getBoundingClientRect().height / parseFloat(getComputedStyle(b).lineHeight)))
  expect(lines).toBe(1)
})

// ---------------------------------------------------------------- Sync time
interface Frame {
  t: number
  busy: boolean
  hand: boolean
  toast: boolean
  clock: string
  line: string
}

/** Records what each painted frame shows, from the press of Sync time for 3.5 s. */
async function watchSync(page: Page) {
  await page.evaluate(() => {
    const w = window as unknown as { frames_: Frame[] }
    w.frames_ = []
    const btn = document.querySelector("#sync-time")!
    const hand = document.querySelector<HTMLButtonElement>("#hand-time")!
    const big = document.querySelector("#time-big")!
    const err = document.querySelector<HTMLElement>("#err-time")!
    btn.addEventListener(
      "click",
      () => {
        const from = performance.now()
        const tick = () => {
          const t = performance.now() - from
          w.frames_.push({ t, busy: btn.hasAttribute("aria-busy"), hand: hand.disabled, toast: !!document.querySelector("#toasts .toast"), clock: big.textContent ?? "", line: err.hidden ? "" : (err.textContent ?? "") })
          if (t < 3500) requestAnimationFrame(tick)
        }
        requestAnimationFrame(tick)
      },
      { capture: true, once: true },
    )
  })
}
const framesOf = (page: Page) => page.evaluate(() => (window as unknown as { frames_: Frame[] }).frames_)

/** Opens at a unit holding 2:32 PM, on a phone whose clock reads 9:05 AM, so a sync is seen to change it. */
async function openToSync(page: Page, info: Parameters<typeof open>[1]) {
  await page.clock.setFixedTime(new Date(2026, 11, 27, 9, 5, 0))
  await open(page, info)
  await expect.poll(() => clock(page)).toBe("2:32\u00a0PM")
}

/** Every write of the time, answered with these headers (the mock's `x-delay`, `x-fail`); the writes are listed. */
async function timeWrites(page: Page, headers: Record<string, string> = {}): Promise<string[]> {
  const seen: string[] = []
  await page.route("**/api/time**", (route) => {
    seen.push(route.request().method())
    return route.continue({ headers: { ...route.request().headers(), ...headers } })
  })
  return seen
}

/** The spinner held to `atLeast` ms, then gone for good, Set by hand dimmed exactly as long. */
function heldFor(frames: Frame[], atLeast: number) {
  const gone = frames.findIndex((f) => !f.busy)
  expect(gone).toBeGreaterThan(0)
  expect(frames[gone]!.t).toBeGreaterThanOrEqual(atLeast - 20) // a frame's stamp is up to one frame after the press
  expect(frames.slice(0, gone).every((f) => f.busy && f.hand)).toBe(true)
  expect(frames.slice(gone).every((f) => !f.busy && !f.hand)).toBe(true)
  return { during: frames.slice(0, gone), after: frames.slice(gone) }
}

test("an instant reply: the clock at once, the spinner held 1 s, then Time synced as it leaves", async ({ page }, info) => {
  await openToSync(page, info)
  await watchSync(page)
  await sync(page).click()
  await expect(toastCard(page)).toBeVisible()
  const { during, after } = heldFor(await framesOf(page), 1000)
  expect(after[0]!.t).toBeLessThan(2000)
  // The new time is on the page while the spinner still turns, well before the second is up.
  expect(during.find((f) => f.clock === "9:05\u00a0AM")!.t).toBeLessThan(600)
  expect(during.every((f) => !f.toast)).toBe(true)
  expect(after.every((f) => f.toast && f.clock === "9:05\u00a0AM" && f.line === "")).toBe(true)

  await expect(page.locator("#toast-status .toast strong")).toHaveText("Time synced")
  await expect(toastCard(page)).toHaveAttribute("data-type", "success")
  await expect(toastCard(page).locator(".toast-text > span")).toBeHidden() // a title alone
  await expect(toastCard(page)).toHaveCount(0, { timeout: 7000 }) // and it goes after its 5 s
})

test("a slow reply: the spinner stays until it lands, then Time synced", async ({ page }, info) => {
  await openToSync(page, info)
  await timeWrites(page, { "x-delay": "2000" })
  await watchSync(page)
  await sync(page).click()
  await expect(toastCard(page)).toBeVisible()
  const { during, after } = heldFor(await framesOf(page), 2000)
  expect(during.filter((f) => f.t < 1900).every((f) => f.clock === "2:32\u00a0PM" && !f.toast)).toBe(true)
  expect(after[0]!.toast).toBe(true)
  expect(after[0]!.clock).toBe("9:05\u00a0AM")
})

test("a second press inside the held second sends no second write", async ({ page }, info) => {
  await openToSync(page, info)
  const writes = await timeWrites(page)
  await sync(page).click()
  await expect.poll(() => clock(page)).toBe("9:05\u00a0AM") // the reply is in, the second is not up
  await expect(sync(page)).toHaveAttribute("aria-busy", "true")
  await sync(page).click({ force: true })
  await expect(toastCard(page)).toBeVisible()
  expect(writes).toEqual(["PUT"])
})

const failures: [string, (page: Page) => Promise<unknown>, number][] = [
  ["refused at once", (p) => timeWrites(p, { "x-fail": "save_failed" }), 1000],
  ["refused after 1.8 s", (p) => timeWrites(p, { "x-fail": "bad_value", "x-delay": "1800" }), 1800],
  ["never delivered", (p) => p.route("**/api/time**", (route) => route.abort()), 1000],
]
for (const [name, fail, atLeast] of failures) {
  test(`a sync ${name}: the line as the spinner leaves, and no toast`, async ({ page }, info) => {
    await openToSync(page, info)
    await fail(page)
    await watchSync(page)
    await sync(page).click()
    await expect(line(page)).toHaveText("Could not sync the time", { timeout: 6000 })
    await expect(sync(page)).not.toHaveAttribute("aria-busy", /.*/)
    const { during, after } = heldFor(await framesOf(page), atLeast)
    expect(during.every((f) => f.line === "")).toBe(true)
    expect(after.every((f) => f.line === "Could not sync the time")).toBe(true)
    expect([...during, ...after].every((f) => !f.toast && f.clock === "2:32\u00a0PM")).toBe(true)
  })
}

test("the next sync clears the line and tells the toast", async ({ page }, info) => {
  await openToSync(page, info)
  let fail = true
  await page.route("**/api/time**", (route) => route.continue({ headers: { ...route.request().headers(), ...(fail ? { "x-fail": "save_failed" } : {}) } }))
  await sync(page).click()
  await expect(line(page)).toHaveText("Could not sync the time")
  fail = false
  await sync(page).click()
  await expect(line(page)).toBeHidden()
  await expect(toastCard(page).locator("strong")).toHaveText("Time synced")
})

// ---------------------------------------------------------------- the other time writes, unchanged
test("Set by hand and the time zone land with no toast", async ({ page }, info) => {
  await open(page, info)
  const writes = await timeWrites(page)
  await page.getByRole("button", { name: "Set by hand" }).click()
  await page.locator("#hand-date").fill("2026-12-27")
  await page.locator("#hand-clock").fill("19:10")
  await page.locator("#hand-save").click()
  await expect(page.getByRole("dialog")).toBeHidden()
  await expect.poll(() => clock(page)).toBe("7:10\u00a0PM")
  await page.locator("#sel-zone").selectOption("North_America_Eastern")
  await expect.poll(() => writes.length).toBe(2)
  await page.waitForTimeout(1200)
  await expect(toastCard(page)).toHaveCount(0)
})

// ---------------------------------------------------------------- which button set the clock
/** Every time write's body, in order. */
async function timeBodies(page: Page): Promise<Record<string, unknown>[]> {
  const seen: Record<string, unknown>[] = []
  await page.route("**/api/time**", (route) => {
    seen.push(route.request().postDataJSON() as Record<string, unknown>)
    return route.continue()
  })
  return seen
}

test("Sync time sends the phone's clock, Set by hand a time set by hand, the zone no source", async ({ page }, info) => {
  await openToSync(page, info)
  const bodies = await timeBodies(page)
  await sync(page).click()
  await expect(toastCard(page)).toBeVisible()
  await page.getByRole("button", { name: "Set by hand" }).click()
  await page.locator("#hand-date").fill("2026-12-27")
  await page.locator("#hand-clock").fill("19:10")
  await page.locator("#hand-save").click()
  await expect(page.getByRole("dialog")).toBeHidden()
  await page.locator("#sel-zone").selectOption("North_America_Eastern")
  await expect.poll(() => bodies.length).toBe(3)
  expect(bodies[0]).toEqual({ local: "2026-12-27T09:05:00", source: "phone" })
  expect(bodies[1]).toEqual({ local: "2026-12-27T19:10:00", source: "hand" })
  expect(bodies[2]).toEqual({ zone: "North_America_Eastern" })
})

test("the unit refuses a source that is neither, or one with no moment", async ({ page }, info) => {
  await open(page, info)
  const put = (data: Record<string, unknown>) => page.request.put(`/api/time${new URL(page.url()).search}`, { data })
  expect((await put({ local: "2026-12-27T09:05:00", source: "network" })).status()).toBe(400)
  expect((await put({ zone: "North_America_Eastern", source: "phone" })).status()).toBe(400)
  expect((await put({ local: "2026-12-27T09:05:00" })).status()).toBe(200)
})

test("Set by hand refused still says Could not save, at once", async ({ page }, info) => {
  await open(page, info)
  await timeWrites(page, { "x-fail": "save_failed" })
  await page.getByRole("button", { name: "Set by hand" }).click()
  await page.locator("#hand-save").click()
  await expect(page.locator("#err-hand")).toHaveText("Could not save", { timeout: 900 })
  await expect(toastCard(page)).toHaveCount(0)
})
