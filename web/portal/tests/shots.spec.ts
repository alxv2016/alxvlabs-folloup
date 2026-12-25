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

// W8's other choice: the FolloUp logo at Byte 90's logo width (its 214 × 32 mark at the 18 px icon height, about
// 120 px), not at its height. Injected for the still only; styles.css is Byte 90's, unchanged.
test("still: the page, default, logo at Byte 90's width", async ({ page }, info) => {
  test.skip(info.project.name !== "light", "light only")
  await open(page, info)
  await page.addStyleTag({ content: ".logo svg { height: calc(18px * 214 / 32 * 93 / 260); }" })
  const box = await page.locator(".logo svg").boundingBox()
  console.log(`wide logo: ${box?.width.toFixed(1)} × ${box?.height.toFixed(1)} px`)
  await still(page, "page_default_logo_wide", info.project.name)
})

test("still: the logo at Byte 90's height", async ({ page }, info) => {
  test.skip(info.project.name !== "light", "light only")
  await open(page, info)
  const box = await page.locator(".logo svg").boundingBox()
  console.log(`logo: ${box?.width.toFixed(1)} × ${box?.height.toFixed(1)} px`)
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
