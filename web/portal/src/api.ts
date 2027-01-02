// The page's side of the contract (contract.json): one read of the whole state, one write per setting, each answering
// with the new state. Only relative /api/ paths; a secret goes out in a body and never comes back.

export interface SavedNetwork {
  ssid: string
  secure: boolean
  signal: number
  in_range: boolean
  connected: boolean
  rejected: boolean
  ip: string | null
}
export interface NearbyNetwork {
  ssid: string
  secure: boolean
  signal: number
}
/** Google's word on the saved key: none stored, no verdict yet, in flight, accepted, or refused (400, 401, 403). */
export type KeyCheck = "none" | "unchecked" | "checking" | "accepted" | "refused"
export interface State {
  api: number
  /** The language the Sticky speaks, which the page speaks too; one of the dictionaries' names. */
  language: string
  time: {
    known: boolean
    local: string | null
    weekday: number
    zone: string
    zones: { name: string }[]
    earliest_year: number
    latest_year: number
  }
  wifi: {
    state: "idle" | "connecting" | "connected"
    ssid: string | null
    failure: "none" | "wrong_password" | "not_found" | "lost" | "other"
    scanning: boolean
    scanned: boolean
    saved: SavedNetwork[]
    nearby: NearbyNetwork[]
  }
  /** Whether the Gemini key is saved, and Google's verdict on it; never any of the key. */
  agents: { keys: { gemini: boolean }; checks: { gemini: KeyCheck } }
}

/** The API version this page speaks; a state with another one means the page came from a different firmware. */
export const API_VERSION = 2

/** The device answered with a refusal: an HTTP status and the contract's error code. */
export class Refused extends Error {
  constructor(readonly status: number, readonly code: string) {
    super(code)
  }
}
/** The device did not answer at all: the phone left the access point, or the unit restarted. */
export class Unreachable extends Error {}
/** The device took the write and did not answer it in time: not out of reach, so no more than a failed write. */
export class TimedOut extends Error {}

/** How long a write waits for its answer before the page gives it up; every write ends here. */
export const WRITE_TIMEOUT_MS = 8_000

async function answer(res: Response): Promise<State> {
  let body: unknown = null
  try {
    body = await res.json()
  } catch {
    // An answer that is not JSON is no answer from the API.
  }
  if (!res.ok) {
    const code = body && typeof body === "object" && "error" in body ? String((body as { error: unknown }).error) : "unknown"
    throw new Refused(res.status, code)
  }
  if (!body || typeof body !== "object" || !("api" in body)) throw new Unreachable("not the state")
  return body as State
}

export async function read(signal?: AbortSignal): Promise<State> {
  let res: Response
  try {
    res = await fetch("/api/state", { cache: "no-store", signal })
  } catch {
    throw new Unreachable("no answer")
  }
  return answer(res)
}

export async function write(method: "PUT" | "POST" | "DELETE", path: string, body?: unknown): Promise<State> {
  const ctl = new AbortController()
  const timer = window.setTimeout(() => ctl.abort(), WRITE_TIMEOUT_MS)
  try {
    let res: Response
    try {
      res = await fetch(path, {
        method,
        cache: "no-store",
        signal: ctl.signal,
        // A PUT or POST is JSON even with nothing to say (the device refuses any other type); a DELETE carries no body.
        headers: method === "DELETE" ? undefined : { "Content-Type": "application/json" },
        body: method === "DELETE" ? undefined : JSON.stringify(body ?? {}),
      })
    } catch {
      throw ctl.signal.aborted ? new TimedOut("no answer in time") : new Unreachable("no answer")
    }
    return await answer(res)
  } finally {
    window.clearTimeout(timer)
  }
}
