// The page's words, in the language the Sticky speaks. The dictionaries are written from the one table,
// components/language/strings.json, before the dev server and the build (APP_ARCHITECTURE §13); no word is written
// here. Every key is named whole, or by its family in a template, so the table's check can see the page says it. A
// refusal's code is the device's; the sentence is the table's.
import type { KeyCheck } from "./api"
import { dictionaries } from "./strings.gen"
import type { Key, Language } from "./strings.gen"

export type { Key, Language }
export let language: Language = "en"
export const setLanguage = (next: Language): void => void (language = next)
export const isLanguage = (code: unknown): code is Language => typeof code === "string" && Object.prototype.hasOwnProperty.call(dictionaries, code)
/** Each language as a phone names it: what <html lang> takes, for its fonts, its line breaks and a screen reader. */
export const htmlLang: Record<Language, string> = { en: "en", zh_CN: "zh-Hans" }

/** A key's text in the page's language, each {name} in it filled in, in whichever order the language puts them. */
export const t = (key: Key, values: Record<string, string | number> = {}): string =>
  dictionaries[language][key].replace(/\{(\w+)\}/g, (all, name: string) => String(values[name] ?? all))

/** The time as the Sticky's own bar says it, "7:10 PM" or "下午7:10": the hour with no leading zero, two-digit minutes,
    and a no-break space where the language puts a space, so AM or PM never stands on a line of its own. */
export const clock12 = (hour: number, minute: string): string =>
  t("time.clock", { hour: hour % 12 || 12, minute, ampm: t(hour < 12 ? "time.am" : "time.pm") }).replace(" ", "\u00a0")

/** A refused write, by the contract's error code. */
const REFUSALS: Record<string, Key> = {
  save_failed: "portal.save_failed",
  bad_value: "portal.save_failed",
  unavailable: "portal.unavailable",
  busy: "portal.busy",
  not_found: "portal.not_found",
}
export const refusal = (code: string): string => t(REFUSALS[code] ?? "portal.save_failed")

export const keyRefusal = (service: string, code: string): string =>
  code === "bad_shape" ? t("portal.key_bad_shape", { service }) : code === "too_long" ? t("portal.key_too_long") : refusal(code)

/** Why a join ended without a connection: the unit's own reasons. */
const JOIN_FAILURES: Record<string, Key> = {
  wrong_password: "portal.wrong_password", // secret-exception: a text's key in strings.json, no password
  not_found: "portal.join_not_found",
  lost: "portal.join_lost",
  other: "portal.join_failed",
}
export const joinFailure = (why: string): string => t(JOIN_FAILURES[why] ?? "portal.join_failed")

export const disconnectRefusal = (code: string): string =>
  code === "not_found" ? t("portal.already_disconnected") : code === "unavailable" ? refusal(code) : t("portal.disconnect_failed")

/** The Gemini row's word for Google's verdict on the key. */
const KEY_STATES: Record<KeyCheck, Key> = {
  none: "portal.key_none",
  unchecked: "portal.key_unchecked",
  checking: "portal.key_checking",
  accepted: "portal.key_accepted",
  refused: "portal.key_refused",
}
export const keyState = (check: KeyCheck): string => t(KEY_STATES[check])

/** A signal's bars, 0 to 3, as a word and as its icon's name. */
const SIGNAL_WORDS: Key[] = ["portal.signal_none", "net.weak", "net.good", "net.strong"]
const SIGNAL_NAMES: Key[] = ["portal.aria_signal_none", "portal.aria_signal_weak", "portal.aria_signal_good", "portal.aria_signal_strong"]
export const signalWord = (level: number): string => t(SIGNAL_WORDS[level] ?? "portal.signal_none")
export const signalName = (level: number): string => t(SIGNAL_NAMES[level] ?? "portal.aria_signal_none")

const WEEKDAYS = ["sun", "mon", "tue", "wed", "thu", "fri", "sat"] as const
const MONTHS = ["jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"] as const
/** `day` from 0, Sunday. */
export const weekday = (day: number): string => t(`date.weekday.${WEEKDAYS[day]!}`)
/** `month` from 1, January. May is its own key: the glass's short month and its long one are one word. */
export function monthName(month: number): string {
  const name = MONTHS[month - 1]!
  return name === "may" ? t("date.month.may") : t(`date.month_full.${name}`)
}

/** The zones the unit offers, by the names it sends (timezone_service); a name with no words shows as it is. */
const ZONES: Record<string, Key> = {
  North_America_Eastern: "zone.eastern",
  North_America_Central: "zone.central",
  North_America_Mountain: "zone.mountain",
  North_America_Pacific: "zone.pacific",
  North_America_Alaska: "zone.alaska",
  North_America_Hawaii: "zone.hawaii",
  UTC: "zone.utc",
  UK: "zone.uk",
  Central_Europe: "zone.europe_central",
  Eastern_Europe: "zone.europe_eastern",
  Japan: "zone.japan",
  China: "zone.china",
  Australia_Eastern: "zone.au_east",
  Australia_Central: "zone.au_central",
  Australia_Western: "zone.au_west",
}
export function zoneLabel(name: string): string {
  const key = ZONES[name]
  return key ? t(key) : name
}
