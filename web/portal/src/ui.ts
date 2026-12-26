// Small helpers for the page's own elements and the ui-sdk components' properties.
import { icon } from "./icons"

export type DrawerEl = HTMLElement & { open: boolean }
export type RadioGroupEl = HTMLElement & { value: string | null }

export function $<T extends HTMLElement = HTMLElement>(selector: string, root: ParentNode = document): T {
  const el = root.querySelector<T>(selector)
  if (!el) throw new Error(`the page has no ${selector}`)
  return el
}
export const $$ = <T extends HTMLElement = HTMLElement>(selector: string, root: ParentNode = document): T[] => [...root.querySelectorAll<T>(selector)]

/** Escapes a name that came off the air (a network's name is anyone's) before it goes into markup. */
export const esc = (s: string): string =>
  s.replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c] ?? c)

/** Shows a line under a control, or hides it when there is nothing to say. */
export function say(el: HTMLElement | null, text: string | null): void {
  if (!el) return
  el.textContent = text ?? ""
  el.hidden = !text
}

/** The page's one toast, a small card under the header with a mark and its words (the ui-sdk's toast is 10 KB gzipped,
    so the page has its own). One slot: a toast replaces the one showing, in place, and restarts the 5 s it stays.
    A screen reader hears it: an error assertively (role="alert"), the rest politely (role="status"). It takes no
    touch, so nothing under it is ever blocked. */
export type ToastType = "success" | "info" | "error"
const TOAST_MARK: Record<ToastType, string> = { success: "circle-check", info: "info", error: "triangle-alert" }
export const TOAST_MS = 5000
let toastTimer = 0
export function toast(type: ToastType, title: string, description = ""): void {
  const root = $("#toasts")
  const mine = $(type === "error" ? "#toast-alert" : "#toast-status", root)
  $(type === "error" ? "#toast-status" : "#toast-alert", root).replaceChildren()
  let card = mine.firstElementChild as HTMLElement | null
  if (!card) {
    card = document.createElement("div")
    card.className = "toast"
    card.innerHTML = '<span data-icon aria-hidden="true"></span><div class="toast-text"><strong></strong><span></span></div>'
    mine.append(card)
  }
  card.dataset.type = type
  $("[data-icon]", card).innerHTML = icon(TOAST_MARK[type])
  $("strong", card).textContent = title
  const more = $(".toast-text > span", card)
  more.textContent = description
  more.hidden = !description
  // The toast stands over a drawer that is closing: the top layer, raised again at each toast.
  try {
    if (root.matches(":popover-open")) root.hidePopover()
    root.showPopover()
  } catch {
    // No popover in an old browser: the toast shows in place, under whatever has the top layer.
  }
  window.clearTimeout(toastTimer)
  toastTimer = window.setTimeout(() => {
    mine.replaceChildren()
    try {
      root.hidePopover()
    } catch {
      // Not showing, or no popover.
    }
  }, TOAST_MS)
}

/** A button waiting on a request: Lucide's loader-circle leads its unchanged label, aria-hidden. The button carries
    aria-busy and aria-disabled, which a screen reader reads as busy and unavailable, and keeps its full strength (the
    CSS), so the word on it holds its contrast. The buttons beside it in the same row are disabled, so they dim as any
    disabled one does, and are given back when it ends, except one already disabled before the wait, which stays so. It
    never touches `disabled` on the button itself, which the page's own rules set. Setting what is already set changes
    nothing, so a redraw never restarts the turn. */
export function setBusy(btn: HTMLElement, on: boolean): void {
  const spin = btn.querySelector(":scope > .spin")
  if (on && !spin) {
    const s = document.createElement("span")
    s.className = "spin"
    s.setAttribute("aria-hidden", "true")
    s.innerHTML = icon("loader-circle")
    btn.prepend(s)
  } else if (!on) spin?.remove()
  if (on) {
    btn.setAttribute("aria-busy", "true")
    btn.setAttribute("aria-disabled", "true")
  } else {
    btn.removeAttribute("aria-busy")
    btn.removeAttribute("aria-disabled")
  }
  for (const o of btn.closest(".sheet-actions, .btns")?.querySelectorAll<HTMLButtonElement>("button.btn") ?? []) {
    if (o === btn) continue
    if (on && !o.disabled) {
      o.disabled = true
      o.dataset.held = ""
    } else if (!on && "held" in o.dataset) {
      o.disabled = false
      delete o.dataset.held
    }
  }
}
export const isBusy = (btn: HTMLElement): boolean => btn.hasAttribute("aria-busy")

/** Runs a request with its button busy, and not twice at once: a second press while it waits does nothing. */
export async function whileBusy<T>(btn: HTMLElement, run: () => Promise<T>): Promise<T | undefined> {
  if (isBusy(btn)) return undefined
  setBusy(btn, true)
  try {
    return await run()
  } finally {
    setBusy(btn, false)
  }
}

/** Writes a button's label without touching the spinner before it. */
export function setLabel(btn: HTMLElement, text: string): void {
  const node = [...btn.childNodes].find((n) => n.nodeType === Node.TEXT_NODE)
  if (node) {
    if (node.nodeValue !== text) node.nodeValue = text
  } else btn.append(text)
}

/** A control the person touched in the last few seconds is left alone by the poll, so it never moves under a finger. */
const touched = new WeakMap<Element, number>()
export const touch = (el: Element): void => void touched.set(el, performance.now())
export const isTouched = (el: Element): boolean => performance.now() - (touched.get(el) ?? -Infinity) < 3000
