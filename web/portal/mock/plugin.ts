// The mock device API: a dev-server middleware that answers /api/* from the fixtures beside it, so every state and
// refusal of the page is walked in a browser before the unit. It follows contract.json; the firmware's handlers follow
// the same file. It never ships: `apply: "serve"` keeps it out of the build.
//
// Which fixture: the `x-fixture` header, else the request's own `fixture` query, else the page's — the `fixture` query of
// the Referer — else default. A fixture other than default lists only what differs and is layered over default.json: its
// GET /api/state, if it has one, replaces the default's, and its writes override the default's. A write answered
// {"$same": "GET /api/state"} is applied to that fixture's state, kept in memory, and answered with the new state.
// Latency: `x-delay` (ms) or the `delay` query. A refusal on demand: `x-fail` or the `fail` query names a contract error code.
// A session — `x-session` or the `session` query, the page's included — keeps its own state per fixture, so each test
// starts fresh. POST /__mock/reset forgets every fixture's changes and cancels what was still running. GET /__mock/unit
// answers the WiFi asks the session's unit was given: scans (and how many carried the page's own `auto` key) and
// disconnects.
//
// The WiFi's scan: a fixture whose wifi.scanned is false is a unit that has not scanned since boot, so the state starts
// with no nearby networks and the fixture's own list is what its first scan finds. A finished scan gives each saved
// network the signal it found, none if it found none, except the network in use, whose live signal no scan sets; and
// the network in use is listed in the scan's list first even when the scan did not find it, as the unit lists it.
//
// The Gemini key's check: a saved key is "checking" for 2.5 s (or the `verdict` query's ms) and then "accepted", or
// "refused" when the key contains "refused"; with no WiFi joined it stays "unchecked". A delete is "none".
//
// No body is logged, and a key is validated and dropped: the mock never keeps one either.
import { readFileSync, existsSync } from "node:fs"
import { fileURLToPath } from "node:url"
import type { Plugin } from "vite"

type Json = Record<string, any> // eslint-disable-line @typescript-eslint/no-explicit-any
const FIXTURES = fileURLToPath(new URL("./fixtures/", import.meta.url))
const NAME = /^[a-z0-9-]+$/

// The contract the firmware's handlers follow too: each refusal's HTTP status, and the routes.
const CONTRACT = JSON.parse(readFileSync(new URL("../contract.json", import.meta.url), "utf8"))
const STATUS: Record<string, number> = CONTRACT.errors
const ROUTES = new Set<string>(CONTRACT.endpoints.map((e: { method: string; path: string }) => `${e.method} ${e.path}`))
// Each write's largest body, from the contract; a write with no request reads no more than an empty object's room.
const MAX_BODY = new Map<string, number>(
  CONTRACT.endpoints.map((e: { method: string; path: string; max_body?: number }) => [
    `${e.method} ${e.path}`,
    e.max_body ?? 16,
  ]),
)

class Refusal {
  constructor(readonly code: string, readonly status = STATUS[code] ?? 500) {}
}

const states = new Map<string, Json>()
const timers = new Set<ReturnType<typeof setTimeout>>()
const later = (ms: number, fn: () => void): ReturnType<typeof setTimeout> => {
  const t = setTimeout(() => {
    timers.delete(t)
    fn()
  }, ms)
  timers.add(t)
  return t
}

// What the unit counted of a session's WiFi asks: beside the state, never in it.
interface Unit {
  scans: number // POST /api/wifi/scan, each ask, whether it started a scan or joined the one running
  autoScans: number // of those, the ones with the page's own `auto` key: the unit answers them silently
  disconnects: number // POST /api/wifi/disconnect that left a network
}
const units = new Map<string, Unit>()
const unitOf = (key: string): Unit => {
  let u = units.get(key)
  if (!u) units.set(key, (u = { scans: 0, autoScans: 0, disconnects: 0 }))
  return u
}

function loadFixture(name: string): Json {
  const base = JSON.parse(readFileSync(`${FIXTURES}default.json`, "utf8")) as Json
  if (name === "default" || !NAME.test(name) || !existsSync(`${FIXTURES}${name}.json`)) return base
  return { ...base, ...(JSON.parse(readFileSync(`${FIXTURES}${name}.json`, "utf8")) as Json) }
}

function queryOf(url: string | undefined, key: string): string | null {
  if (!url) return null
  try {
    return new URL(url, "http://mock").searchParams.get(key)
  } catch {
    return null
  }
}

// A body past its limit is refused by its length before a byte is read, else counted, thrown away and refused at its
// end; either way the refusal is answered before the socket closes, so the page hears it.
function body(req: import("node:http").IncomingMessage, limit: number): Promise<Json> {
  if (Number(req.headers["content-length"] ?? 0) > limit) return Promise.reject(new Refusal("too_large"))
  return new Promise((resolve, reject) => {
    const chunks: Buffer[] = []
    let size = 0
    req.on("data", (c: Buffer) => {
      size += c.length
      if (size <= limit) chunks.push(c)
    })
    req.on("end", () => {
      if (size > limit) return reject(new Refusal("too_large"))
      if (!size) return resolve({})
      try {
        const json: unknown = JSON.parse(Buffer.concat(chunks).toString("utf8"))
        // Every write is an object: null, a list or a bare value is a bad value, as the contract has it.
        if (json && typeof json === "object" && !Array.isArray(json)) resolve(json as Json)
        else reject(new Refusal("bad_value"))
      } catch {
        reject(new Refusal("bad_value"))
      }
    })
    req.on("error", () => reject(new Refusal("bad_value")))
  })
}

const bad = (): never => {
  throw new Refusal("bad_value")
}

// ---------------------------------------------------------------- each write, as the contract's "about" says it
/** POST /api/wifi/join: the network joins after 1.5 s, or is refused as the unit refuses it; "wrong" is a wrong
 * password. */
function joinWifi(s: Json, b: Json): number {
  const w = s.wifi
  const net = w.nearby.find((n: Json) => n.ssid === b.ssid) ?? w.saved.find((n: Json) => n.ssid === b.ssid)
  const known = w.saved.some((n: Json) => n.ssid === b.ssid)
  if (typeof b.ssid !== "string" || !net || (net.secure && !known && (typeof b.password !== "string" || !b.password))) bad()
  if (w.state === "connecting") throw new Refusal("busy")
  const wrong = b.password === "wrong"
  b.password = undefined // the password is a secret too
  w.state = "connecting"
  w.failure = "none"
  w.ssid = b.ssid
  for (const n of w.saved) n.connected = false
  later(1500, () => {
    if (wrong) {
      w.state = "idle"
      w.failure = "wrong_password"
      w.ssid = null
      const n = w.saved.find((x: Json) => x.ssid === net.ssid)
      if (n) n.rejected = true
      return
    }
    let n = w.saved.find((x: Json) => x.ssid === net.ssid)
    if (!n) {
      n = { ssid: net.ssid, secure: net.secure, signal: net.signal ?? 2, in_range: true, connected: false, rejected: false, ip: null }
      w.saved.unshift(n)
    }
    Object.assign(n, { connected: true, rejected: false, in_range: true, signal: net.signal || n.signal || 2, ip: "192.168.1.40" })
    w.state = "connected"
    w.ssid = net.ssid
  })
  return 202
}

/** What a write's request means to the unit's counts. */
interface WriteCtx {
  unit: Unit
}

function applyWrite(s: Json, key: string, query: URLSearchParams, b: Json, fixture: string, ctx: WriteCtx): number {
  switch (key) {
    case "PUT /api/time": {
      const t = s.time
      // A write names a zone, a moment, or both; a moment's source, if named, is the phone's clock or a time set by
      // hand, and names a moment.
      if (!("zone" in b || "local" in b)) bad()
      if ("source" in b && (!("local" in b) || (b.source !== "phone" && b.source !== "hand"))) bad()
      if ("zone" in b && !t.zones.some((z: Json) => z.name === b.zone)) bad()
      if ("local" in b) {
        const m = typeof b.local === "string" ? /^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2}):(\d{2})$/.exec(b.local) : null
        if (!m || Number(m[1]) < t.earliest_year || Number(m[1]) > t.latest_year) bad()
      }
      if ("zone" in b) t.zone = b.zone
      if ("local" in b) {
        t.local = b.local
        t.known = true
        t.weekday = new Date(`${b.local.slice(0, 10)}T00:00:00Z`).getUTCDay()
      }
      return 200
    }
    case "PUT /api/language": {
      if (b.language !== "en" && b.language !== "zh_CN") bad()
      s.language = b.language
      return 200
    }
    case "PUT /api/key": {
      if (b.agent !== "gemini" || typeof b.key !== "string" || !b.key) bad()
      const length = b.key.length
      const spaced = /\s/.test(b.key)
      const refused = b.key.includes("refused") // a key that says so is the one Google refuses (400, 401, 403)
      b.key = undefined // validated and dropped: never stored, never logged
      if (length >= 256) throw new Refusal("too_long") // kKeyMax in components/ai_keys/include/ai_keys_logic.h: CheckKey refuses 256 or more
      if (spaced) throw new Refusal("bad_shape")
      s.agents.keys[b.agent] = true
      // Google's check: with no Wi-Fi the unit cannot ask yet; with it the check is in flight for a moment (the query's
      // `verdict`, in ms) and then answers, and a poll sees the answer.
      if (s.wifi.state !== "connected") s.agents.checks[b.agent] = "unchecked"
      else {
        s.agents.checks[b.agent] = "checking"
        later(Number(query.get("verdict") ?? 2500), () => {
          if (s.agents.checks[b.agent] === "checking") s.agents.checks[b.agent] = refused ? "refused" : "accepted"
        })
      }
      return 200
    }
    case "DELETE /api/key": {
      const agent = query.get("agent") ?? ""
      if (agent !== "gemini") bad()
      s.agents.keys[agent] = false
      s.agents.checks[agent] = "none"
      return 200
    }
    case "POST /api/wifi/scan": {
      const w = s.wifi
      ctx.unit.scans++
      if (query.has("auto")) ctx.unit.autoScans++
      if (w.scanning) return 202 // one scan at a time: asking again joins the one running
      w.scanning = true
      w.scanned = true
      const found = structuredClone(loadFixture(fixture)["GET /api/state"]?.wifi?.nearby ?? w.nearby)
      const inUse = w.saved.find((n: Json) => n.connected)
      if (inUse && !found.some((f: Json) => f.ssid === inUse.ssid))
        found.unshift({ ssid: inUse.ssid, secure: inUse.secure, signal: inUse.signal }) // listed whether or not the scan found it
      later(1500, () => {
        w.scanning = false
        w.nearby = found
        for (const n of w.saved) {
          if (n.connected) continue // the link's live signal, never the scan's
          const hit = found.find((f: Json) => f.ssid === n.ssid)
          n.signal = hit?.signal ?? 0
          n.in_range = !!hit
        }
      })
      return 202
    }
    case "POST /api/wifi/disconnect": {
      // The station leaves and keeps the password: idle at once, no failure, every saved network off.
      const w = s.wifi
      if (w.state === "idle") throw new Refusal("not_found")
      const left = w.saved.find((n: Json) => n.connected)
      Object.assign(w, { state: "idle", ssid: null, failure: "none" })
      for (const n of w.saved) Object.assign(n, { connected: false, ip: null })
      // The unit lists the network in use whether or not a scan found it, and no longer once it is left.
      const found: Json[] = loadFixture(fixture)["GET /api/state"]?.wifi?.nearby ?? []
      if (left && !found.some((f) => f.ssid === left.ssid)) w.nearby = w.nearby.filter((n: Json) => n.ssid !== left.ssid)
      ctx.unit.disconnects++
      return 200
    }
    case "POST /api/wifi/join":
      return joinWifi(s, b)
    case "DELETE /api/wifi/saved": {
      const ssid = query.get("ssid")
      if (!ssid) bad()
      const w = s.wifi
      const i = w.saved.findIndex((n: Json) => n.ssid === ssid)
      if (i < 0) throw new Refusal("not_found")
      if (w.saved[i].connected) Object.assign(w, { state: "idle", ssid: null })
      w.saved.splice(i, 1)
      return 200
    }
  }
  throw new Refusal("not_found", 404)
}

/**
 * The mock's own routes, not the contract's: POST /__mock/reset forgets every session; GET /__mock/unit answers the
 * unit's counts of a session's WiFi asks. True when `path` was one of them and is answered.
 */
function mockControl(method: string | undefined, path: string, url: string, send: (status: number, payload: unknown) => void): boolean {
  if (method === "POST" && path === "/__mock/reset") {
    for (const t of timers) clearTimeout(t)
    timers.clear()
    states.clear()
    units.clear()
    send(200, { ok: true })
    return true
  }
  if (path !== "/__mock/unit") return false
  const query = new URL(url, "http://mock").searchParams
  const unit = unitOf(`${query.get("session") ?? ""}|${query.get("fixture") ?? "default"}`)
  send(200, { scans: unit.scans, autoScans: unit.autoScans, disconnects: unit.disconnects })
  return true
}

export function mockApi(): Plugin {
  return {
    name: "folloup-mock-api",
    apply: "serve",
    configureServer(server) {
      server.middlewares.use(async (req, res, next) => {
        const url = req.url ?? ""
        const path = url.split("?")[0] ?? ""
        const send = (status: number, payload: unknown): void => {
          res.statusCode = status
          res.setHeader("Content-Type", "application/json")
          res.setHeader("Cache-Control", "no-store")
          res.end(JSON.stringify(payload))
        }
        if (mockControl(req.method, path, url, send)) return
        if (!path.startsWith("/api/")) return next()

        const referer = req.headers.referer
        const pick = (header: string, key: string): string | null => {
          const h = req.headers[header]
          return (Array.isArray(h) ? h[0] : h) ?? queryOf(url, key) ?? queryOf(referer, key)
        }
        const fixtureName = pick("x-fixture", "fixture") ?? "default"
        // Each session keeps its own copy of each fixture's state, so tests running side by side never share one.
        const stateKey = `${pick("x-session", "session") ?? ""}|${fixtureName}`
        const delay = Number(pick("x-delay", "delay") ?? 0)
        const fail = pick("x-fail", "fail")
        const method = req.method ?? "GET"
        const key = `${method} ${path}`
        const query = new URL(url, "http://mock").searchParams

        try {
          if (delay > 0) await new Promise((r) => setTimeout(r, Math.min(delay, 30000)))
          // A method or path the contract does not have is not found, whichever it is.
          if (!ROUTES.has(key)) throw new Refusal("not_found")
          const fixture = loadFixture(fixtureName)
          if (!states.has(stateKey)) {
            const first = structuredClone(fixture["GET /api/state"]) as Json
            // A unit that has not scanned has no list yet but the network in use, which it lists whether or not a scan
            // found it; its first scan finds the fixture's.
            if (first?.wifi && first.wifi.scanned === false) {
              const inUse = first.wifi.saved.find((n: Json) => n.connected)
              first.wifi.nearby = inUse ? [{ ssid: inUse.ssid, secure: inUse.secure, signal: inUse.signal }] : []
            }
            states.set(stateKey, first)
          }
          const s = states.get(stateKey) as Json

          // A write is JSON, bounded.
          let b: Json = {}
          if (method !== "GET" && method !== "DELETE") {
            if (!String(req.headers["content-type"] ?? "").startsWith("application/json")) throw new Refusal("not_json")
            b = await body(req, MAX_BODY.get(key) ?? 16)
          }

          if (fail) throw new Refusal(fail)
          // A fixture's own refusal for this route wins over applying the write.
          const entry = fixture[key]
          if (entry && typeof entry === "object" && typeof entry.$status === "number" && entry.$status >= 400) {
            return send(entry.$status, entry.$body ?? { error: "save_failed" })
          }
          if (key === "GET /api/state") return send(200, s)
          const status = applyWrite(s, key, query, b, fixtureName, { unit: unitOf(stateKey) })
          return send(status, s)
        } catch (e) {
          if (e instanceof Refusal) return send(e.status, { error: e.code })
          return send(500, { error: "save_failed" })
        }
      })
    },
  }
}
