import { readFileSync, readdirSync } from "node:fs"
import { expect, test, type Page } from "@playwright/test"
import { open } from "./open"

// The Gemini key's row and its toasts, walked on the mock: the row says where the key stands (none, saved and not
// checked, checking, accepted, not accepted); a toast tells a save, a delete, and Google's verdict when the page sees it
// arrive — one slot, updated in place, never for the first state a load reads. A refusal of a write stays inline.
// Every test fails on a console error or an uncaught one.

let errors: string[] = []
test.beforeEach(async ({ page }) => {
  errors = []
  // The browser logs a refused write's own status as a console error; the refusal is what the test walks.
  page.on("console", (m) => void (m.type() === "error" && !/^Failed to load resource: the server responded with a status of [45]\d\d/.test(m.text()) && errors.push(m.text())))
  page.on("pageerror", (e) => void errors.push(String(e)))
  await page.emulateMedia({ reducedMotion: "reduce" })
})
test.afterEach(() => expect(errors).toEqual([]))

const row = (page: Page) => page.locator('[data-agent-state="gemini"]')
const cards = (page: Page) => page.locator("#toasts .toast")
const status = (page: Page) => page.locator("#toast-status")
const alert = (page: Page) => page.locator("#toast-alert")
const addKey = async (page: Page, key: string) => {
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill(key)
  await page.getByRole("button", { name: "Save" }).click()
  await expect(page.getByRole("dialog")).toBeHidden()
}
/** The colour a token paints, as the browser computes it. */
const tokenColour = (page: Page, token: string) =>
  page.evaluate((t) => {
    const probe = document.createElement("i")
    probe.style.color = `var(${t})`
    document.body.append(probe)
    const c = getComputedStyle(probe).color
    probe.remove()
    return c
  }, token)

// ---------------------------------------------------------------- the row's five words
test("the row says each state of the key, and a first read tells no toast", async ({ page }, info) => {
  const words: [string, string][] = [
    ["no-key", "No key"],
    ["key-checking", "Checking…"],
    ["key-refused", "Not accepted"],
    ["default", "Accepted"],
  ]
  for (const [fixture, word] of words) {
    await open(page, info, `${fixture}`)
    await expect(row(page)).toHaveText(word)
    await expect(cards(page)).toHaveCount(0)
  }
})

test("the row's colours: accepted is the success colour, not accepted the destructive one, the rest muted", async ({ page }, info) => {
  await open(page, info, "default")
  await expect(row(page)).toHaveCSS("color", await tokenColour(page, "--color-portal-success"))
  await open(page, info, "key-refused")
  await expect(row(page)).toHaveCSS("color", await tokenColour(page, "--color-portal-destructive"))
  await open(page, info, "key-checking")
  await expect(row(page)).toHaveCSS("color", await tokenColour(page, "--color-portal-muted-foreground"))
  await open(page, info, "no-key")
  await expect(row(page)).toHaveCSS("color", await tokenColour(page, "--color-portal-muted-foreground"))
})

// ---------------------------------------------------------------- a save
test("a save with no Wi-Fi: the toast says saved and why no verdict, the row says saved, not checked", async ({ page }, info) => {
  await open(page, info, "no-key-no-wifi")
  await expect(row(page)).toHaveText("No key")
  await addKey(page, "AIza-sample-key")
  await expect(cards(page)).toHaveCount(1)
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini key saved")
  await expect(status(page).locator(".toast .toast-text span")).toHaveText("FolloUp checks it with Gemini once it joins Wi-Fi.")
  await expect(status(page).locator(".toast")).toHaveAttribute("data-type", "success")
  await expect(row(page)).toHaveText("Saved, not checked")
  await expect(alert(page).locator(".toast")).toHaveCount(0)
})

test("a save with Wi-Fi: the toast says saved with no second line, the row says checking", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-sample-key")
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini key saved")
  await expect(status(page).locator(".toast .toast-text span")).toBeHidden()
  await expect(row(page)).toHaveText("Checking…")
})

// ---------------------------------------------------------------- the verdict
test("Google accepts: the saved toast is updated in place, and the row says accepted", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-sample-key")
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini key saved")
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini accepted the key")
  await expect(cards(page)).toHaveCount(1) // one slot: a verdict never stacks a second toast
  await expect(status(page).locator(".toast")).toHaveAttribute("data-type", "success")
  await expect(status(page).locator(".toast .toast-text span")).toBeHidden() // the Wi-Fi line goes with the saved words
  await expect(row(page)).toHaveText("Accepted")
  await expect(row(page)).toHaveClass(/\bok\b/)
})

test("Google refuses: an error toast with the next step, told assertively, and the row says not accepted", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-refused-key")
  await expect(alert(page).locator(".toast strong")).toHaveText("Gemini didn't accept the key")
  await expect(alert(page).locator(".toast .toast-text span")).toHaveText("Delete it, then add it again.")
  await expect(alert(page).locator(".toast")).toHaveAttribute("data-type", "error")
  await expect(status(page).locator(".toast")).toHaveCount(0) // the saved toast moved to the alert: one slot
  await expect(cards(page)).toHaveCount(1)
  await expect(row(page)).toHaveText("Not accepted")
  await expect(row(page)).toHaveClass(/\berr\b/)
  // and the next step is two taps away: the row offers Delete
  await expect(page.getByRole("button", { name: "Delete Gemini key" })).toBeVisible()
})

test("a page that read the check in flight tells the verdict when it lands, never the wait", async ({ page }, info) => {
  // The unit took a key a moment ago; the page opens while Google's check is running.
  const session = `${info.project.name}-${info.testId}-${info.retry}`
  const put = await page.request.put(`/api/key?fixture=no-key&session=${session}&verdict=4000`, { data: { agent: "gemini", key: "AIza-sample-key" } })
  expect(put.ok()).toBe(true)
  await open(page, info, "no-key")
  await expect(row(page)).toHaveText("Checking…")
  await expect(cards(page)).toHaveCount(0)
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini accepted the key")
  await expect(row(page)).toHaveText("Accepted")
})

// ---------------------------------------------------------------- a delete
test("a delete: a plain toast, and the row says no key", async ({ page }, info) => {
  await open(page, info)
  await expect(row(page)).toHaveText("Accepted")
  await page.getByRole("button", { name: "Delete Gemini key" }).click()
  await page.getByRole("dialog").getByRole("button", { name: "Delete" }).click()
  await expect(page.getByRole("dialog")).toBeHidden()
  await expect(status(page).locator(".toast strong")).toHaveText("Gemini key deleted")
  await expect(status(page).locator(".toast")).toHaveAttribute("data-type", "info")
  await expect(row(page)).toHaveText("No key")
  await expect(page.getByRole("button", { name: "Add Gemini key" })).toBeVisible()
})

// ---------------------------------------------------------------- a refused write stays inline
test("a refused save stays in its drawer's red line, with no toast", async ({ page }, info) => {
  await open(page, info, "no-key")
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill("not a key")
  await page.getByRole("button", { name: "Save" }).click()
  await expect(page.locator("#err-key")).toHaveText("That doesn't look like a Gemini key")
  await expect(page.getByRole("dialog")).toBeVisible()
  await expect(cards(page)).toHaveCount(0)
  await expect(row(page)).toHaveText("No key")
})

test("a refused delete stays in its drawer's red line, with no toast", async ({ page }, info) => {
  await open(page, info, "save-failed")
  await page.getByRole("button", { name: "Delete Gemini key" }).click()
  await page.getByRole("dialog").getByRole("button", { name: "Delete" }).click()
  await expect(page.locator("#err-key-delete")).toHaveText("Could not delete")
  await expect(page.getByRole("dialog")).toBeVisible()
  await expect(cards(page)).toHaveCount(0)
  await expect(row(page)).toHaveText("Accepted")
})

// ---------------------------------------------------------------- the toast's manners
test("the toast takes no touch and no focus, and stands under the header", async ({ page }, info) => {
  await open(page, info, "no-key")
  await page.getByRole("button", { name: "Add Gemini key" }).focus()
  await addKey(page, "AIza-sample-key")
  await expect(cards(page)).toHaveCount(1)
  await expect(page.locator("#toasts")).toHaveCSS("pointer-events", "none")
  expect(await page.evaluate(() => document.activeElement?.closest("#toasts") ?? null)).toBeNull()
  const toast = (await cards(page).boundingBox())!
  const header = (await page.locator("header.top").boundingBox())!
  expect(toast.y).toBeGreaterThanOrEqual(header.y + header.height) // under the sticky header, never over it
  expect(toast.x).toBeGreaterThanOrEqual(0)
  expect(toast.x + toast.width).toBeLessThanOrEqual(page.viewportSize()!.width)
  // The card's two live regions are the only things a screen reader reads of it: role status and role alert.
  await expect(page.locator("#toast-status")).toHaveAttribute("role", "status")
  await expect(page.locator("#toast-alert")).toHaveAttribute("role", "alert")
})

test("the toast goes after 5 s, and an update restarts the 5 s", async ({ page }, info) => {
  await open(page, info, "no-key")
  await addKey(page, "AIza-sample-key")
  const title = cards(page).locator("strong")
  await expect(title).toHaveText("Gemini key saved")
  await expect(title).toHaveText("Gemini accepted the key") // the verdict, 2.5 s or so on, updates the toast
  const updated = Date.now()
  await expect(cards(page)).toHaveCount(0, { timeout: 9000 })
  const lived = Date.now() - updated
  expect(lived).toBeGreaterThanOrEqual(4300) // from the update, not from the save
  expect(lived).toBeLessThanOrEqual(6500)
})

// ---------------------------------------------------------------- the contract and its fixtures
test("every fixture's verdict is one of the contract's five", () => {
  const contract = JSON.parse(readFileSync(new URL("../contract.json", import.meta.url), "utf8"))
  const allowed = findEnum(contract, "checks")
  expect(allowed).toEqual(["none", "unchecked", "checking", "accepted", "refused"])
  const dir = new URL("../mock/fixtures/", import.meta.url)
  for (const f of readdirSync(dir)) {
    const state = JSON.parse(readFileSync(new URL(f, dir), "utf8"))["GET /api/state"]
    if (!state?.agents) continue
    const check = state.agents.checks?.gemini
    expect(allowed, `${f} says ${String(check)}`).toContain(check)
    // The key is stored exactly when a verdict stands or is awaited.
    expect(state.agents.keys.gemini, f).toBe(check !== "none")
  }
})

/** The `$enum` under agents.checks.gemini, wherever the contract nests its state. */
function findEnum(node: unknown, key: string): string[] {
  if (!node || typeof node !== "object") return []
  for (const [k, v] of Object.entries(node)) {
    if (k === key && v && typeof v === "object" && "gemini" in v) return ((v as { gemini: { $enum: string[] } }).gemini.$enum) ?? []
    const found = findEnum(v, key)
    if (found.length) return found
  }
  return []
}
