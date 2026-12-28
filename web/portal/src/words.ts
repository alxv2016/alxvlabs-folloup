// Every word the page says that is not in its markup — one place, for the ux-content review. A refusal's code is the
// device's; the sentence is the page's.

/** The product's name wherever the page says it (W1). The markup's three — the title, the banner and the logo's name —
    say it too. */
export const product = "FolloUp"

export const saveFailed = "Could not save"

/** Time's Sync time: the toast when the unit's clock is set, and the card's line when it is not, whatever the reason. */
export const timeSynced = "Time synced"
export const syncFailed = "Could not sync the time"

/** The time as the Sticky's own bar says it, "7:10 PM": the hour with no leading zero, two-digit minutes, and a no-break
    space so AM or PM never stands on a line of its own. */
export const clock12 = (hour: number, minute: string): string => `${hour % 12 || 12}:${minute}\u00a0${hour < 12 ? "AM" : "PM"}`

/** A refused write, by the contract's error code. */
export const refusal: Record<string, string> = {
  save_failed: saveFailed,
  bad_value: saveFailed,
  unavailable: "Not available right now",
  busy: `${product} is busy. Try again in a moment.`,
  not_found: "Not found",
  unknown: saveFailed,
}

/** "a" or "an" by the sound, not the letter. */
const article = (word: string) => (/^(?:[AEIOU]|SDK)/.test(word) ? "an" : "a")

export const keyRefusal = (service: string, what: string, code: string) =>
  code === "bad_shape"
    ? `That doesn't look like ${article(service)} ${service} ${what}`
    : code === "too_long"
      ? `That is too long to be ${article(what)} ${what}`
      : (refusal[code] ?? saveFailed)

/** Why a join ended without a connection: the unit's own reasons. */
export const joinFailure: Record<string, string> = {
  wrong_password: "Wrong password",
  not_found: "Not found",
  lost: "Connection lost",
  other: "Could not join",
}

/** Recent networks with none saved say "No recent networks" alone: W2 drops Byte 90's hint sentence, which says the unit keeps each network it joins. */
/** The Wi-Fi drawer's empty states. */
export const scanFailedHint = `${product}'s Wi-Fi didn't answer. Scan again, and if it keeps failing, restart ${product}.`
export const nearbyNoneHint = `Move ${product} nearer your router, then scan again.`

/** The Wi-Fi drawer's Disconnect: the line while it runs, the line a screen reader hears after, and each refusal. */
export const disconnecting = (ssid: string) => `Disconnecting from ${ssid}…`
export const disconnected = (ssid: string) => `Disconnected from ${ssid}.`
export const disconnectFailed = "Could not disconnect"
export const disconnectRefusal = (code: string): string =>
  code === "not_found" ? "Already disconnected" : code === "unavailable" ? (refusal[code] ?? disconnectFailed) : disconnectFailed

/** The one agent and the line its key's Delete asks with. */
export const agentName = "Gemini"
export const keyDeleteDesc = `${product} can't talk with ${agentName} until you add a key again.`

/** The Gemini row's word for Google's verdict on the key, and the toasts that tell a change of it (one slot for the key). */
export const keyState = {
  none: "No key",
  unchecked: "Saved, not checked",
  checking: "Checking…",
  accepted: "Accepted",
  refused: "Not accepted",
} as const
export const keySaved = `${agentName} key saved`
export const keySavedWifi = `${product} checks it with ${agentName} once it joins Wi-Fi.`
export const keyAccepted = `${agentName} accepted the key`
export const keyNotAccepted = `${agentName} didn't accept the key`
export const keyNotAcceptedNext = "Delete it, then add it again."
export const keyDeleted = `${agentName} key deleted`

export const signalWord = ["No signal", "Weak", "Good", "Strong"]
export const signalName = ["no signal", "weak signal", "good signal", "strong signal"]

export const weekdays = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"]
export const months = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
