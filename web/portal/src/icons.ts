// Lucide's icons, inlined at build time: only the ones named here reach the bundle (WEB_PORTAL §8).
const icons = import.meta.glob(
  "/node_modules/lucide-static/icons/{wifi,wifi-lock,globe-check,info,circle-check,chevron-right,chevron-down,clock,astroid,key-round,check,triangle-alert,eye,eye-off,loader-circle,languages}.svg",
  { query: "?raw", import: "default", eager: true },
) as Record<string, string>

export const icon = (name: string): string => icons[`/node_modules/lucide-static/icons/${name}.svg`] ?? ""

/** Fills every [data-icon] under a node; an icon is decoration, its control has its own name. */
export function paint(root: ParentNode): void {
  for (const el of root.querySelectorAll<HTMLElement>("[data-icon]")) {
    if (el.firstElementChild) continue
    el.innerHTML = icon(el.dataset.icon ?? "")
    el.setAttribute("aria-hidden", "true")
  }
}
