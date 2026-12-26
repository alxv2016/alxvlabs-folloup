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

/** A control the person touched in the last few seconds is left alone by the poll, so it never moves under a finger. */
const touched = new WeakMap<Element, number>()
export const touch = (el: Element): void => void touched.set(el, performance.now())
export const isTouched = (el: Element): boolean => performance.now() - (touched.get(el) ?? -Infinity) < 3000
