import "@ui-sdk/web/radio"
import "@ui-sdk/web/drawer"
import "@ui-sdk/web/password-input"
import logo from "./logo.svg?raw"
import { API_VERSION, Refused, TimedOut, Unreachable, read, write } from "./api"
import type { KeyCheck, NearbyNetwork, SavedNetwork, State } from "./api"
import { icon, paint } from "./icons"
import { $, $$, esc, isTouched, say, setBusy, setLabel, toast, touch, whileBusy } from "./ui"
import type { DrawerEl, RadioGroupEl } from "./ui"
import * as words from "./words"
import { t, type Key, type Language } from "./words"

// ---------------------------------------------------------------- the page's static parts
paint(document)
for (const el of $$("[data-logo]")) el.innerHTML = logo
document.documentElement.style.setProperty("--chevron", `url("data:image/svg+xml,${encodeURIComponent(icon("chevron-down"))}")`)

const page = $("#page")
const banner = $("#banner")

// ---------------------------------------------------------------- the state, its writes and its poll
let state: State | null = null
let inFlight = 0
let epoch = 0
let chain: Promise<unknown> = Promise.resolve()

/** One write at a time, in the order the person made them, each answered with the whole new state. A poll that began
    before a write is dropped, so a stale read never puts a control back. */
function send(run: () => Promise<State>): Promise<State> {
  inFlight++
  epoch++
  const p = chain.then(run, run)
  chain = p.catch(() => undefined)
  return p.then(
    (s) => {
      if (inFlight <= 1) accept(s)
      inFlight--
      reach(true)
      return s
    },
    (e: unknown) => {
      inFlight--
      if (e instanceof Unreachable) reach(false)
      throw e
    },
  )
}

/** A write with its refusal: the line says why, and the controls go back to what the device holds. `unreachable` is what
    to say when the unit cannot be reached (nothing, where another line already says it); `failed` is any other failure.
    The line waits for `after`, so a button that holds its spinner says nothing before the spinner goes; the state a
    write answers with is drawn at once, whatever it says. */
async function commit(
  run: () => Promise<State>,
  line: HTMLElement | null,
  say_: (code: string) => string = words.refusal,
  how: { unreachable?: string | null; failed?: string; after?: Promise<unknown> } = {},
): Promise<boolean> {
  say(line, null)
  try {
    await send(run)
    return true
  } catch (e) {
    // The controls go back first, so a redraw that clears its card's line can't take the reason away.
    if (state) render(state, true)
    await how.after
    if (e instanceof Refused) say(line, say_(e.code))
    else if (e instanceof Unreachable && how.unreachable !== undefined) say(line, how.unreachable)
    else say(line, how.failed ?? t("portal.save_failed"))
    return false
  }
}

function reach(ok: boolean): void {
  banner.hidden = ok
  if (ok) page.removeAttribute("data-offline")
  else page.setAttribute("data-offline", "")
  page.toggleAttribute("inert", !ok || !state)
}

function accept(s: State): void {
  if (s.api !== API_VERSION) {
    // A page from an older firmware's cache: load the new one once.
    try {
      if (sessionStorage.getItem("api-reload") !== String(s.api)) {
        sessionStorage.setItem("api-reload", String(s.api))
        location.reload()
        return
      }
    } catch {
      // No storage in some sheets: carry on with this page.
    }
  }
  const was = state?.agents.checks.gemini
  state = s
  render(s)
  tellVerdict(was, s.agents.checks.gemini)
  scanOnOpen(s)
  // The first state lands without the switches sliding into place.
  if (booting) {
    booting = false
    requestAnimationFrame(() => requestAnimationFrame(() => document.documentElement.classList.remove("booting")))
  }
}
let booting = true
document.documentElement.classList.add("booting")

// The components set themselves up over a frame or two after they are defined; a state written into them before that can be lost.
const ready = Promise.all(["ui-radio-group", "ui-drawer", "ui-password-input"].map((n) => customElements.whenDefined(n))).then(
  () => new Promise<void>((done) => requestAnimationFrame(() => requestAnimationFrame(() => done()))),
)

let timer = 0
async function poll(): Promise<void> {
  window.clearTimeout(timer)
  await ready
  if (document.visibilityState === "visible" && inFlight === 0) {
    const mine = epoch
    try {
      const s = await read()
      if (mine === epoch && inFlight === 0) accept(s)
      reach(true)
    } catch {
      reach(false)
    }
  }
  timer = window.setTimeout(poll, 2000)
}
document.addEventListener("visibilitychange", () => {
  if (document.visibilityState === "visible") void poll()
})

// ---------------------------------------------------------------- drawers
const drawer = (id: string): DrawerEl => $<DrawerEl>(`#${id}`)
const opener = new WeakMap<Element, Element | null>()
function openDrawer(id: string, from: Element | null = document.activeElement): void {
  const d = drawer(id)
  opener.set(d, from)
  d.open = true
}
function closeDrawer(id: string): void {
  drawer(id).open = false
}
/** A drawer hands focus back to what opened it, and forgets what was typed in it. */
for (const d of $$<DrawerEl>("ui-drawer")) {
  d.addEventListener("openchangecomplete", () => {
    if (d.open) return
    const back = opener.get(d)
    if (back instanceof HTMLElement && back.isConnected) back.focus()
    if (d.id === "wifi-sheet") resetNearby()
    if (d.id === "key-add") $<HTMLInputElement>("#key-input").value = ""
  })
}

// ---------------------------------------------------------------- the language
// The page speaks the Sticky's language (APP_ARCHITECTURE §13): each answer carries it, and a change there, or here,
// is on the page by the next one.
const LANGUAGE_KEPT = "language"

/** The page in `next`: the markup's words written, the key drawers named, the lines a past write left cleared, and each
    list marked to be drawn again. The phone keeps the language for the page's next opening. */
function sayPage(next: Language): void {
  words.setLanguage(next)
  document.documentElement.lang = words.htmlLang[next]
  document.title = t("portal.product")
  for (const el of $$("[data-t]")) {
    const text = t(el.dataset.t as Key)
    if (el.tagName === "BUTTON") setLabel(el, text)
    else el.textContent = text
  }
  for (const el of $$("[data-t-label]")) el.setAttribute("aria-label", t(el.dataset.tLabel as Key))
  nameKeyDrawers()
  for (const line of $$(".form-err, #err-time, #err-lang")) say(line, null)
  savedSig = keysSig = nearbySig = ""
  try {
    localStorage.setItem(LANGUAGE_KEPT, next)
  } catch {
    // No storage in some sheets: English again until the Sticky answers.
  }
}

/** What the page says before the Sticky's first answer: the language it last knew, else English. */
function lastLanguage(): Language {
  try {
    const kept = localStorage.getItem(LANGUAGE_KEPT)
    if (words.isLanguage(kept)) return kept
  } catch {
    // No storage.
  }
  return "en"
}

const languageSelect = $<HTMLSelectElement>("#sel-lang")
languageSelect.addEventListener("focus", () => touch(languageSelect))
languageSelect.addEventListener("change", () => {
  touch(languageSelect)
  // Refused, the select goes back to the Sticky's own (commit draws it again) and the card says so.
  void commit(() => write("PUT", "/api/language", { language: languageSelect.value }), $("#err-lang"))
})

// ---------------------------------------------------------------- render
const saved = $("#saved")
let savedSig = ""
let keysSig = ""

function render(s: State, force = false): void {
  if (words.isLanguage(s.language) && s.language !== words.language) sayPage(s.language)
  if (force || !isTouched(languageSelect)) languageSelect.value = words.language
  page.toggleAttribute("inert", !banner.hidden)
  renderHeader(s)
  renderNetworks(s)
  renderTime(s, force)
  renderAgents(s)
  renderKeys(s)
  renderNearby(s)
  renderDetails(s)
}

function renderHeader(s: State): void {
  const on = s.wifi.state === "connected"
  $("#wifi-badge").classList.toggle("off", !on)
  $("#wifi-word").textContent = on ? t("common.wifi") : s.wifi.state === "connecting" ? t("portal.joining") : t("portal.no_wifi")
}

// ---- the networks
const signalIcon = (n: { secure: boolean; signal: number }) => {
  const level = Math.max(0, Math.min(3, n.signal))
  const name = t("portal.aria_signal", { security: t(n.secure ? "portal.aria_protected" : "wifi.security_open"), signal: words.signalName(level) })
  return `<span class="sig" role="img" aria-label="${esc(name)}"><span data-icon="${n.secure ? "wifi-lock" : "wifi"}" data-signal="${level}"></span></span>`
}

function renderNetworks(s: State): void {
  const w = s.wifi
  const sig = JSON.stringify(w.saved)
  if (sig !== savedSig) {
    savedSig = sig
    const rows = w.saved
      .map(
        (n) => `<div class="net${n.connected ? " in-use" : ""}"><button class="item-btn join" data-join="${esc(n.ssid)}"${n.connected ? ` aria-current="true" aria-label="${esc(t("portal.aria_connected", { ssid: n.ssid }))}"` : ""}>${
          n.connected ? '<span data-icon="check"></span>' : '<span class="spacer"></span>'
        }<span class="grow ssid">${esc(n.ssid)}</span></button>${n.in_range ? signalIcon(n) : ""}<button class="btn ghost icon info-btn" data-details="${esc(n.ssid)}" aria-label="${esc(t("portal.aria_details", { ssid: n.ssid }))}"><span data-icon="info"></span></button></div>`,
      )
      .join("")
    const empty = `<div class="list-empty"><span class="empty-icon" data-icon="wifi" aria-hidden="true"></span><strong>${esc(t("portal.no_recent"))}</strong></div>`
    const hadFocus = saved.contains(document.activeElement) ? (document.activeElement as HTMLElement).dataset : null
    saved.classList.toggle("empty", w.saved.length === 0)
    saved.innerHTML = `${w.saved.length ? rows : empty}<button class="item-btn scan-item" id="scan-item"><span class="spacer"></span><span class="grow">${esc(t("portal.scan_networks"))}</span><span class="muted" data-icon="chevron-right"></span></button>`
    paint(saved)
    if (hadFocus?.join) saved.querySelector<HTMLElement>(`[data-join="${CSS.escape(hadFocus.join)}"]`)?.focus()
  }
  // A join the page started, a failure the unit remembers, or neither.
  const joiningNow = w.state === "connecting"
  const failure = w.failure !== "none" && !joiningNow ? words.joinFailure(w.failure) : null
  const rejected = w.saved.find((n) => n.rejected)
  say($("#status-wifi"), joiningNow ? t("portal.joining_name", { ssid: w.ssid ?? t("portal.joining_network") }) : null)
  say($("#err-wifi"), failure && !joining ? (rejected ? t("portal.name_reason", { ssid: rejected.ssid, reason: failure }) : failure) : null)
  settleJoin(s)
}
saved.addEventListener("click", (ev) => {
  const target = ev.target as HTMLElement
  const join = target.closest<HTMLElement>("[data-join]")
  const info = target.closest<HTMLElement>("[data-details]")
  if (join && state && !join.hasAttribute("aria-current")) void startJoin(join.dataset.join ?? "", undefined, $("#err-wifi"))
  else if (info) openDetails(info.dataset.details ?? "", info)
  else if (target.closest("#scan-item")) openNearby(target.closest<HTMLElement>("#scan-item"))
})

// A join is a 202 and a poll: the page remembers which one it started, and what the unit then says settles it.
let joining: { ssid: string; since: number; fromSheet: boolean } | null = null
async function startJoin(ssid: string, password: string | undefined, line: HTMLElement | null): Promise<void> {
  say($("#err-wifi"), null)
  const fromSheet = drawer("wifi-sheet").open
  joining = { ssid, since: Date.now(), fromSheet }
  markGo()
  const ok = await commit(() => write("POST", "/api/wifi/join", password === undefined ? { ssid } : { ssid, password }), line)
  if (!ok) {
    joining = null
    markGo()
  }
}
function settleJoin(s: State): void {
  if (!joining) return
  const w = s.wifi
  if (w.state === "connecting") return
  if (w.state === "connected" && w.ssid === joining.ssid) {
    if (joining.fromSheet) closeDrawer("wifi-sheet")
    joining = null
    say($("#join-status"), null)
  } else if (w.failure !== "none") {
    const why = words.joinFailure(w.failure)
    say(joining.fromSheet ? $("#err-join") : $("#err-wifi"), joining.fromSheet ? why : t("portal.name_reason", { ssid: joining.ssid, reason: why }))
    say($("#join-status"), null)
    joining = null
    $<HTMLButtonElement>("#join-go").disabled = !actionReady()
  } else if (Date.now() - joining.since > 30000) {
    say($("#err-wifi"), words.joinFailure("other"))
    joining = null
  }
  markGo()
}

// ---- the scan the page asks for when it opens
// Recent networks take their signal from a scan, so the page asks for one as it opens, and the rows fill in as the poll
// brings it. The ask carries `auto`, which the unit reads as nobody asking, and the page says nothing either. It waits
// while a scan runs or a join is under way, and is made once, when it is first free to be: once the unit has answered
// it, a refusal included. An ask the unit never answered was not made, so the next poll makes it again.
let openScanAsked = false
let openScanSent = false
function scanOnOpen(s: State): void {
  if (openScanAsked || openScanSent || s.wifi.scanning || s.wifi.state === "connecting") return
  openScanSent = true
  send(() => write("POST", "/api/wifi/scan?auto=1")).then(
    () => void (openScanAsked = true),
    (e: unknown) => void (openScanAsked = !(e instanceof Unreachable || e instanceof TimedOut)),
  ).finally(() => void (openScanSent = false))
}

// ---- the nearby drawer
/** What the person picked in this opening: undefined until they pick, when the network in use is the pick. */
let picked: string | null | undefined
let scanPending = false
let scanFailed = false
let nearbySig = ""
/** The network in use being left, or just left: the status line says so, and a screen reader hears it. */
let leaving: { ssid: string; done: boolean } | null = null
/** The network left in this opening, kept in the list until the drawer closes, whatever a scan or a pick does after. */
let leftSsid: string | null = null
const nearby = $("#nearby")
const pw = $<HTMLInputElement>("#pw")
const goButton = $<HTMLButtonElement>("#join-go")

/** The network the unit is joined to: the one a row checks, and the one Disconnect leaves. */
const inUse = (s: State | null): string | null => s?.wifi.saved.find((n) => n.connected)?.ssid ?? null
const pick = (s: State | null): string | null => (picked === undefined ? inUse(s) : picked)
/** A network the unit holds the password of: saved, so joining it asks for none. */
const isSaved = (s: State | null, ssid: string): boolean => !!s?.wifi.saved.some((n) => n.ssid === ssid)
/** The scan's list, with the network left kept in it: Disconnect leaves it saved, and it can be joined again. */
function nearbyOf(s: State | null): NearbyNetwork[] {
  const list = s?.wifi.nearby ?? []
  const kept = leftSsid === null ? undefined : s?.wifi.saved.find((n) => n.ssid === leftSsid)
  if (!kept || list.some((n) => n.ssid === kept.ssid)) return list
  return [{ ssid: kept.ssid, secure: kept.secure, signal: kept.signal }, ...list]
}

function openNearby(from: Element | null): void {
  picked = undefined
  pw.value = ""
  nearbySig = ""
  leaving = null
  leftSsid = null
  say($("#err-join"), null)
  openDrawer("wifi-sheet", from)
  void startScan()
}
async function startScan(): Promise<void> {
  scanFailed = false
  scanPending = true
  if (state) renderNearby(state)
  try {
    await send(() => write("POST", "/api/wifi/scan"))
  } catch (e) {
    scanFailed = !(e instanceof Unreachable)
  }
  scanPending = false
  if (state) renderNearby(state)
}
function resetNearby(): void {
  picked = undefined
  pw.value = ""
  joining = null
  leaving = null
  leftSsid = null
  say($("#err-join"), null)
  say($("#join-status"), null)
}
/** What the action does for the network picked: leave it if it is the one in use, else join it. */
const leavingPick = (s: State | null): boolean => {
  const now = inUse(s)
  return now !== null && pick(s) === now && nearbyOf(s).some((n) => n.ssid === now)
}
/** Join needs a password only for a secured network the unit does not hold: a saved one joins with none. */
const canJoin = (): boolean => {
  const n = nearbyOf(state).find((x) => x.ssid === pick(state))
  return !!n && (!n.secure || isSaved(state, n.ssid) || pw.value.length > 0) && !joining
}
const actionReady = (): boolean => (leavingPick(state) ? !leaving || leaving.done : canJoin())
/** The action's button turns while the unit joins or lets go: the wait its "Joining…" or "Disconnecting…" line also says. */
const markGo = (): void => setBusy(goButton, !!joining || (!!leaving && !leaving.done))

function renderNearby(s: State): void {
  if (!drawer("wifi-sheet").open) return
  const list: NearbyNetwork[] = nearbyOf(s)
  const scanning = scanPending || s.wifi.scanning
  const empty = scanFailed || scanning || list.length === 0
  if (picked && !list.some((n) => n.ssid === picked)) picked = undefined // a rescan dropped it: back to the network in use
  $("#nearby-empty").hidden = !empty
  $("#nearby-empty-actions").hidden = !empty
  nearby.hidden = empty
  $("#join-form").hidden = empty
  if (empty) {
    $("#nearby-empty-line").textContent = scanFailed ? t("portal.couldnt_scan") : scanning ? t("portal.scanning") : t("wifi.none_found")
    $("#nearby-empty-hint").textContent = scanFailed ? t("portal.scan_failed_hint") : scanning ? "" : t("portal.nearby_none_hint")
    $("#nearby-empty-hint").hidden = scanning && !scanFailed
    $<HTMLButtonElement>("#scan-again").disabled = scanning && !scanFailed
    setBusy($("#scan-again"), scanning && !scanFailed)
    return
  }
  setBusy($("#scan-again"), false)
  const now = inUse(s)
  const chosen = pick(s)
  const sig = JSON.stringify([list, chosen, now])
  if (sig !== nearbySig) {
    nearbySig = sig
    nearby.innerHTML = list
      .map(
        (n) => `<div class="net"><button class="item-btn join pick" role="radio" aria-checked="${n.ssid === chosen}" data-pick="${esc(n.ssid)}"${n.ssid === now ? ` data-in-use aria-label="${esc(t("portal.aria_connected", { ssid: n.ssid }))}"` : ""}><span class="tick" data-icon="check"></span><span class="grow ssid">${esc(n.ssid)}</span></button>${signalIcon(n)}</div>`,
      )
      .join("")
    paint(nearby)
  }
  const net = list.find((n) => n.ssid === chosen)
  const leave = leavingPick(s)
  // A saved network's password is the unit's: like the network in use, it shows no field.
  const held = !!net && isSaved(s, net.ssid)
  $("#pw-field").hidden = !net?.secure || leave || held
  if (held) pw.value = ""
  $("#pw-label").textContent = net ? t("portal.password_for", { ssid: net.ssid }) : t("portal.password")
  const hint = $("#join-hint")
  hint.hidden = !now || leave
  hint.textContent = now ? t("portal.join_drops", { ssid: now }) : ""
  setLabel(goButton, leave ? t("wifi.disconnect") : t("portal.join"))
  say($("#join-status"), joining ? t("portal.joining_name", { ssid: joining.ssid }) : leaving ? t(leaving.done ? "portal.disconnected" : "portal.disconnecting", { ssid: leaving.ssid }) : null)
  goButton.disabled = !actionReady()
  markGo()
}
nearby.addEventListener("click", (ev) => {
  const el = (ev.target as HTMLElement).closest<HTMLElement>("[data-pick]")
  if (!el || !state) return
  picked = el.dataset.pick ?? null
  pw.value = ""
  leaving = null
  say($("#err-join"), null)
  renderNearby(state)
  nearby.querySelector<HTMLElement>(`[data-pick="${CSS.escape(picked ?? "")}"]`)?.focus()
})
pw.addEventListener("input", () => void (goButton.disabled = !actionReady()))
$("#scan-again").addEventListener("click", () => void startScan())
goButton.addEventListener("click", () => {
  if (leavingPick(state)) return void startLeave()
  const net = nearbyOf(state).find((n) => n.ssid === pick(state))
  if (!net) return
  const password = net.secure && !isSaved(state, net.ssid) ? pw.value : undefined
  pw.value = ""
  goButton.disabled = true
  void startJoin(net.ssid, password, $("#err-join"))
})
/** Disconnect leaves the network in use and keeps it saved: the unit goes idle at once, the drawer stays and says so. */
async function startLeave(): Promise<void> {
  const ssid = inUse(state)
  if (!ssid) return
  leaving = { ssid, done: false }
  leftSsid = ssid // a rescan while the unit lets go may not list it: the row stays from now
  say($("#err-join"), null)
  goButton.disabled = true
  if (state) renderNearby(state)
  const ok = await commit(() => write("POST", "/api/wifi/disconnect"), $("#err-join"), words.disconnectRefusal, { failed: t("portal.disconnect_failed") })
  if (leaving?.ssid === ssid) leaving = ok ? { ssid, done: true } : null
  if (!ok && leftSsid === ssid) leftSsid = null // still in use, so the list has it by itself
  // The drawer stays and the network left is the pick, so Join is there at once: it was left, not forgotten.
  if (ok && leaving?.ssid === ssid) picked = ssid
  if (state) renderNearby(state)
}

// ---- a saved network's details
let detailsFor: string | null = null
function openDetails(ssid: string, from: Element): void {
  detailsFor = ssid
  say($("#err-forget"), null)
  if (state) renderDetails(state)
  openDrawer("net-details", from)
}
function renderDetails(s: State): void {
  if (!detailsFor) return
  const n: SavedNetwork | undefined = s.wifi.saved.find((x) => x.ssid === detailsFor)
  if (!n) {
    if (drawer("net-details").open) closeDrawer("net-details")
    detailsFor = null
    return
  }
  $("#net-title").textContent = n.ssid
  const rows: [string, string][] = [[t("net.status"), t(n.connected ? "net.connected" : n.in_range ? "portal.saved" : "portal.saved_out_of_range")]]
  if (n.in_range) rows.push([t("net.signal"), words.signalWord(Math.max(0, Math.min(3, n.signal)))])
  rows.push([t("portal.security"), t(n.secure ? "portal.security_password" : "wifi.security_open")]) // secret-exception: texts' keys in strings.json, no password
  if (n.connected && n.ip) rows.push([t("net.ip"), n.ip])
  $("#net-rows").innerHTML = rows.map(([k, v]) => `<div><dt>${esc(k)}</dt><dd>${esc(v)}</dd></div>`).join("")
}
$("#forget-go").addEventListener("click", (ev) => {
  const ssid = detailsFor
  if (!ssid) return
  void whileBusy(ev.currentTarget as HTMLElement, async () => {
    const ok = await commit(() => write("DELETE", `/api/wifi/saved?ssid=${encodeURIComponent(ssid)}`), $("#err-forget"), (c) => t(c === "not_found" ? "portal.already_forgotten" : "portal.forget_failed"))
    if (ok) closeDrawer("net-details")
  })
})

// ---- time
const zoneSelect = $<HTMLSelectElement>("#sel-zone")
/** Options as the unit offers them, with the value it holds added if it is none of them. A select the person has
    touched keeps what they picked until the poll has had its say. */
function fillSelect(sel: HTMLSelectElement, options: [string, string][], current: string, force: boolean): void {
  const all = options.some(([v]) => v === current) ? options : [...options, [current, current] as [string, string]]
  const sig = JSON.stringify(all)
  const keep = sel.value
  if (sel.dataset.sig !== sig) {
    sel.dataset.sig = sig
    sel.innerHTML = all.map(([v, l]) => `<option value="${esc(v)}">${esc(l)}</option>`).join("")
  }
  sel.value = !force && isTouched(sel) ? keep : current
}

function renderTime(s: State, force: boolean): void {
  const time = s.time
  const m = time.local?.match(/^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})/)
  if (time.known && m) {
    const [, y, mo, d, hh, mm] = m
    const weekday = words.weekday(new Date(Date.UTC(Number(y), Number(mo) - 1, Number(d))).getUTCDay())
    $("#time-big").textContent = words.clock12(Number(hh), mm!)
    $("#time-date").textContent = t("portal.date_line", { weekday, day: Number(d), month: words.monthName(Number(mo)), year: y! })
  } else {
    $("#time-big").textContent = t("common.time_unknown")
    $("#time-date").textContent = t("common.time_not_set")
  }
  fillSelect(zoneSelect, time.zones.map((z) => [z.name, words.zoneLabel(z.name)]), time.zone, force)
}
const timeLine = $("#err-time")
zoneSelect.addEventListener("focus", () => touch(zoneSelect))
zoneSelect.addEventListener("change", () => {
  touch(zoneSelect)
  void commit(() => write("PUT", "/api/time", { zone: zoneSelect.value }), timeLine)
})
const pad = (n: number): string => String(n).padStart(2, "0")
/** Sync time's spinner stays at least this long from the press, so a unit that answers at once is still seen to work. */
const SYNC_MIN_MS = 1000
$("#sync-time").addEventListener("click", (ev) => {
  const d = new Date()
  const local = `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}T${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}`
  void whileBusy(ev.currentTarget as HTMLElement, async () => {
    const held = new Promise((done) => window.setTimeout(done, SYNC_MIN_MS))
    // The phone's clock: the unit keeps network time on, and ends a time set by hand (contract.json, PUT /api/time).
    const ok = await commit(() => write("PUT", "/api/time", { local, source: "phone" }), timeLine, () => t("portal.sync_failed"), { failed: t("portal.sync_failed"), after: held })
    await held
    // Told as the spinner goes; the clock has shown the new time since the unit answered.
    if (ok) toast("success", t("time.synced"))
  })
})
const handDate = $<HTMLInputElement>("#hand-date")
const handClock = $<HTMLInputElement>("#hand-clock")
$("#hand-time").addEventListener("click", (ev) => {
  if (!state) return
  const time = state.time
  handDate.min = `${time.earliest_year}-01-01`
  handDate.max = `${time.latest_year}-12-31`
  handDate.value = time.local?.slice(0, 10) ?? ""
  handClock.value = time.local?.slice(11, 16) ?? ""
  say($("#err-hand"), null)
  openDrawer("time-hand", ev.currentTarget as Element)
})
$("#hand-save").addEventListener("click", (ev) => {
  if (!state) return
  const time = state.time
  const year = Number(handDate.value.slice(0, 4))
  if (!handDate.value || !handClock.value || year < time.earliest_year || year > time.latest_year) {
    say($("#err-hand"), t("portal.pick_date", { first: time.earliest_year, last: time.latest_year }))
    return
  }
  const local = `${handDate.value}T${handClock.value}:00`
  void whileBusy(ev.currentTarget as HTMLElement, async () => {
    // Set by hand: the unit holds it against network time until Sync on the Sticky.
    if (await commit(() => write("PUT", "/api/time", { local, source: "hand" }), $("#err-hand"))) closeDrawer("time-hand")
  })
})

// ---- Gemini and its key
// One agent: its row is always the one picked, and says where its key stands: none, saved and not checked, being
// checked, accepted by Google or not (W6). The row is the state; a toast tells a change the page has just seen.
const agentGroup = $<RadioGroupEl>("#agent-group")
function renderAgents(s: State): void {
  const el = $('[data-agent-state="gemini"]')
  const check = s.agents.checks.gemini
  el.textContent = words.keyState(check)
  el.classList.toggle("ok", check === "accepted")
  el.classList.toggle("err", check === "refused")
  agentGroup.value = "gemini"
}

/** Google's verdict, told once when this page sees it arrive: a first read, a wait and a no-answer say nothing, since
    the row does. It updates the key's toast in place, so a save's toast is replaced by it while it still shows. */
function tellVerdict(was: KeyCheck | undefined, now: KeyCheck): void {
  if (was === undefined || was === "none" || was === now) return
  if (now === "accepted") toast("success", t("portal.key_accepted_toast"))
  else if (now === "refused") toast("error", t("portal.key_refused_toast"), t("portal.key_next"))
}

const keyList = $("#key-list")
/** The one agent's name, in the page's words. */
const service = (): string => t("portal.gemini")
/** The key's two drawers name the agent they are for. */
function nameKeyDrawers(): void {
  const name = service()
  $("#key-add-title").textContent = t("portal.add_service_key", { service: name })
  $("#key-add-desc").textContent = t("portal.paste_desc", { service: name })
  $<HTMLInputElement>("#key-input").placeholder = t("portal.paste_placeholder")
  $("#key-delete-title").textContent = t("portal.delete_service_title", { service: name })
  $("#key-delete-desc").textContent = t("portal.key_delete_desc")
}
function renderKeys(s: State): void {
  const sig = JSON.stringify([s.agents.keys])
  if (sig === keysSig) return
  keysSig = sig
  const had = keyList.contains(document.activeElement)
  keyList.innerHTML = `<div class="net"><span class="grow">${esc(service())}</span>${
    s.agents.keys.gemini
      ? `<button class="btn destructive sm" data-key-act="delete" aria-label="${esc(t("portal.delete_service_key", { service: service() }))}">${esc(t("common.delete"))}</button>`
      : `<button class="btn outline sm" data-key-act="add" aria-label="${esc(t("portal.add_service_key", { service: service() }))}">${esc(t("portal.add"))}</button>`
  }</div>`
  if (had) keyList.querySelector<HTMLElement>("[data-key-act]")?.focus()
}
keyList.addEventListener("click", (ev) => {
  const b = (ev.target as HTMLElement).closest<HTMLElement>("[data-key-act]")
  if (!b) return
  if (b.dataset.keyAct === "add") {
    // The drawer was named by sayPage; the show button's name is given back, whatever the last opening left on it.
    $("#key-show").setAttribute("aria-label", t("portal.show_key"))
    $<HTMLInputElement>("#key-input").value = ""
    $<HTMLButtonElement>("#key-save").disabled = true
    say($("#err-key"), null)
    openDrawer("key-add", b)
  } else {
    say($("#err-key-delete"), null)
    openDrawer("key-delete", b)
  }
})
const keyInput = $<HTMLInputElement>("#key-input")
keyInput.addEventListener("input", () => void ($<HTMLButtonElement>("#key-save").disabled = keyInput.value.trim() === ""))
$("#key-save").addEventListener("click", (ev) => {
  const key = keyInput.value.trim()
  if (!key) return
  void whileBusy(ev.currentTarget as HTMLElement, async () => {
    const ok = await commit(() => write("PUT", "/api/key", { agent: "gemini", key }), $("#err-key"), (code) => words.keyRefusal(service(), code))
    if (ok) {
      keyInput.value = ""
      // The row's button became Delete when the state came in: focus goes back to that one.
      opener.set(drawer("key-add"), keyList.querySelector<HTMLElement>("[data-key-act]"))
      closeDrawer("key-add")
      // Saved is told in the write's own answer; with no Wi-Fi to check it, the toast says why there is no verdict yet.
      const waiting = state?.agents.checks.gemini === "unchecked" && state.wifi.state !== "connected"
      toast("success", t("gemini.key_saved"), waiting ? t("portal.key_saved_wifi") : "")
    }
  })
})
$("#key-delete-go").addEventListener("click", (ev) => {
  void whileBusy(ev.currentTarget as HTMLElement, async () => {
    const ok = await commit(() => write("DELETE", "/api/key?agent=gemini"), $("#err-key-delete"), (c) => (c === "save_failed" ? t("portal.delete_failed") : words.refusal(c)))
    if (ok) {
      opener.set(drawer("key-delete"), keyList.querySelector<HTMLElement>("[data-key-act]"))
      closeDrawer("key-delete")
      toast("info", t("gemini.key_deleted"))
    }
  })
})

// ---------------------------------------------------------------- go
sayPage(lastLanguage())
void poll()

// ---------------------------------------------------------------- frosted glass (DESIGN.md → Web portal)
// Each drawer scrolls as a whole under its sticky glass header and foot. Their heights go to the drawer as --glass-head-h and
// --glass-foot-h, which the drawer's scroll-padding takes, so a focus scroll keeps a control clear of the glass; a hairline shows
// under the header once content is beneath it (data-scrolled).
for (const sheet of $$("ui-drawer-content")) {
  const heads = [...sheet.querySelectorAll<HTMLElement>(".glass-head")]
  const foots = [...sheet.querySelectorAll<HTMLElement>(".glass-foot")]
  const measure = () => {
    sheet.style.setProperty("--glass-head-h", `${Math.max(0, ...heads.map((e) => e.offsetHeight))}px`)
    sheet.style.setProperty("--glass-foot-h", `${Math.max(0, ...foots.map((e) => e.offsetHeight))}px`)
  }
  const ro = new ResizeObserver(measure)
  for (const e of [...heads, ...foots]) ro.observe(e)
  sheet.addEventListener("scroll", () => sheet.toggleAttribute("data-scrolled", sheet.scrollTop > 0), { passive: true })
}
