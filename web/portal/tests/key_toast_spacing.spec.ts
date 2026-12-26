import { expect, test } from "@playwright/test"
import { open } from "./open"

// The key toast's spacing as the browser lays it, for the gate-2 sheet: margins (orange hatching) and padding (green),
// each band in px, drawn on a copy of the frame beside the clean crop. Written to shots/, never kept as a baseline.
test("still: the saved toast's spacing overlay", async ({ page }, info) => {
  test.skip(info.project.name !== "light", "light only")
  await page.emulateMedia({ reducedMotion: "reduce" })
  await open(page, info, "no-key-no-wifi")
  await page.getByRole("button", { name: "Add Gemini key" }).click()
  await page.locator("#key-input").fill("AIza-sample-key")
  await page.getByRole("button", { name: "Save" }).click()
  await expect(page.locator("#toasts .toast .toast-text span")).toHaveText("FolloUp checks it with Gemini once it joins Wi-Fi.")
  await page.waitForTimeout(250)
  await page.evaluate(() => window.scrollTo(0, document.body.scrollHeight))
  const clip = await page.evaluate(() => {
    const R = (el: Element) => el.getBoundingClientRect()
    const toast = document.querySelector(".toast")!
    const t = R(toast)
    const cs = getComputedStyle(toast)
    const header = R(document.querySelector("header.top")!)
    const ic = R(toast.querySelector("[data-icon]")!)
    const text = R(toast.querySelector(".toast-text")!)
    const title = R(toast.querySelector("strong")!)
    const desc = R(toast.querySelector(".toast-text span")!)
    const pt = parseFloat(cs.paddingTop)
    const pl = parseFloat(cs.paddingLeft)
    const root = document.createElement("div")
    root.setAttribute("popover", "manual")
    root.style.cssText = "position:fixed;inset:0;width:100vw;height:100vh;margin:0;padding:0;border:0;background:none;overflow:visible;pointer-events:none;font:600 9px/1 ui-monospace,monospace"
    const box = (kind: "m" | "p", x: number, y: number, w: number, h: number, label: string) => {
      const d = document.createElement("div")
      const c = kind === "m" ? "255,153,0" : "0,160,70"
      d.style.cssText = `position:absolute;left:${x}px;top:${y}px;width:${w}px;height:${h}px;background:repeating-linear-gradient(45deg,rgba(${c},.55) 0 2px,rgba(${c},.12) 2px 5px);outline:1px solid rgba(${c},.9);display:grid;place-items:center;color:#000;overflow:visible;white-space:nowrap`
      d.textContent = label
      root.append(d)
    }
    // margins: the page's side inset each side, and the header's foot to the toast's top
    box("m", 0, t.top, t.left, t.height, `${Math.round(t.left)}`)
    box("m", t.right, t.top, innerWidth - t.right, t.height, `${Math.round(innerWidth - t.right)}`)
    box("m", t.left, header.bottom, t.width, t.top - header.bottom, `${Math.round(t.top - header.bottom)}`)
    // padding: top, bottom, left, right
    box("p", t.left, t.top, t.width, pt, `${pt}`)
    box("p", t.left, t.bottom - pt, t.width, pt, `${pt}`)
    box("p", t.left, t.top + pt, pl, t.height - 2 * pt, `${pl}`)
    box("p", t.right - pl, t.top + pt, pl, t.height - 2 * pt, `${pl}`)
    // gaps: the mark to the words, the title to its description
    box("m", ic.right, t.top + pt, text.left - ic.right, ic.height, `${Math.round(text.left - ic.right)}`)
    box("m", text.left, title.bottom, text.width, desc.top - title.bottom, `${Math.round(desc.top - title.bottom)}`)
    document.body.append(root)
    root.showPopover()
    return { x: 0, y: Math.max(0, header.top), width: innerWidth, height: t.bottom + 24 - Math.max(0, header.top) }
  })
  await page.screenshot({ path: "shots/key_1_saved_wifi_spacing_light.png", clip })
  await page.evaluate(() => document.querySelector("div[popover][style*='100vw']")?.remove())
  await page.screenshot({ path: "shots/key_1_saved_wifi_crop_light.png", clip })
})
