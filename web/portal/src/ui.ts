// Small helpers for the page's own elements and the ui-sdk components' properties.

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

/** A control the person touched in the last few seconds is left alone by the poll, so it never moves under a finger. */
const touched = new WeakMap<Element, number>()
export const touch = (el: Element): void => void touched.set(el, performance.now())
export const isTouched = (el: Element): boolean => performance.now() - (touched.get(el) ?? -Infinity) < 3000
