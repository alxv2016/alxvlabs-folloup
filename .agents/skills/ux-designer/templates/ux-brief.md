# UX brief — `<flow>`

`<flow>_ux<n>.md` — draft `<n>`. The person's yes names this file; a change is a new draft, `n + 1`.

## Outcome

- **Problem:** `<what is hard, slow or impossible today, for whom>`
- **Success:** `<how we will know — task success, presses and refreshes, a measure, a behaviour>`

## People and context

- **Who:** `<the people, or the persona>` — **job:** `<what they hire this for>`
- **Context:** `<where the Sticky hangs — a desk, a fridge, a wall — how far it is read from, how often, by the keys or by touch, in what light>`
- **Evidence:** `<research this rests on>` or **assumption** `<what is assumed, and the research that would settle it>`

## Tasks

| Task | Frequency | Risk | Presses and refreshes | Notes |
| --- | --- | --- | --- | --- |
| `<top task>` | `<often / sometimes / rarely>` | `<low / high — what is lost if it goes wrong>` | `<by the keys / by touch>` | |

## Flow

```mermaid
flowchart TD
  entry[<entry point>] --> step1[<step>]
  step1 --> decision{<decision>}
  decision -->|<choice>| step2[<step>]
  decision -->|<choice>| exit1[<exit>]
  step2 --> done[<done: what the glass shows, and the sound>]
```

- **Entry points:** `<where people arrive from — a footer tile, Home, a row, holding OK>`
- **Back and exit:** `<from every step — Back, Cancel or Skip on the glass; no key goes back>`

## Structure

- **Where it lives:** `<the place in FolloUp, the route to it>`
- **Labels:** `<the names of things, from DESIGN's word list — the ux-content skill's rules>`

## Interaction model

- **Model:** `<a list of rows / a dialog / steps / a held press>` — because `<the task>`
- **Conceptual model:** `<one sentence: what the objects are and what can be done to them>`
- **Keys and touch:** `<what UP, DOWN and OK do here, what a tap and a swipe do, and the key path for every touch>`
- **Defaults:** `<what is prefilled or chosen, and why it is in the person's interest>`

## States

| State | What the glass shows, the refresh it takes, the sound |
| --- | --- |
| Empty | |
| Waiting | |
| Partial | |
| Error | |
| Success | |
| No Wi-Fi, no SD card | |
| Asleep, and the wake | |

## Errors

- **Slips to prevent:** `<constraints, defaults, forgiving input>`
- **Mistakes to prevent:** `<conventions, previews>`
- **Undo:** `<what can be undone>` — **asks first:** `<only what cannot, in a dialog that opens on Cancel>`

## Principles applied

| Decision | Principle or law | Trade-off |
| --- | --- | --- |
| `<decision>` | `<HCI §n — heuristic or law>` | `<what it costs, if anything — a refresh, a press>` |

## Open questions

- `<question>` — options: `<a>` / `<b>` — settled by: `<method, people, tasks>`
