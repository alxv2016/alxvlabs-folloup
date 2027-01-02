---
version: alpha
name: ALXV Labs FolloUp
description: FolloUp's design system for e-ink — a voice-first capture companion on the reTerminal Sticky's 3.97-inch black-and-white e-paper glass, read at a glance and usable by anyone.
colors:
  black: "{colors.scale.primary.0}"
  white: "{colors.scale.primary.3}"
  scale:
    primary:  # the panel's four greys — the system's one palette
      0: "#000000"  # level 0 — black on every refresh
      1: "#555555"  # level 1 — dark grey; a UI fill is its dither, text and lines draw black
      2: "#AAAAAA"  # level 2 — light grey; a UI fill is its dither, text and lines draw white
      3: "#FFFFFF"  # level 3 — white, the glass
    sparse:  # three patterns lighter than level 2, drawn by a disabled control's words, by elevation 1's offset (the eighth) and by the device's chrome (the staggered eighth) — no panel level, a UI fill on every refresh
      sixteenth: "#F8F8F8"  # one black pixel in sixteen, in linear light — words on a disabled control's face
      eighth: "#F0F0F0"  # one black pixel in eight, in linear light — a disabled row's name on the white page
      eighth-diamond: "#F0F0F0"  # one black pixel in eight, staggered, in linear light — every other dot of the light dither's lattice, in a checker; the eighth's average with no ruling
  background: "{colors.white}"  # the glass behind everything
  surface-action: "{colors.black}"  # the one action a screen is for
  surface-chosen: "{colors.black}"  # a chosen row, chip or option — never focus, but a focused menu row (Exceptions → The menu row's focus fill)
  surface-pressed: "{colors.black}"  # the face of a control a finger holds, touch only, for the length of the press (Components → States → Pressed)
  surface-on: "{colors.black}"  # a toggle that is on, a slider's fill, a scroll indicator's thumb
  text-primary: "{colors.black}"  # every word that must read
  text-secondary: "{colors.scale.primary.1}"  # supporting words and timestamps; black on every product refresh
  text-on-fill: "{colors.white}"  # words on any black surface
  outline: "{colors.black}"  # control and card edges
  divider: "{colors.scale.primary.1}"  # the rule between rows; black on every product refresh
  focus-ring: "{colors.black}"  # where the buttons' focus is, outside every control, black on the white glass
  band: "{colors.scale.primary.2}"  # a light-dither fill: a control's track, a chip, a card, decoration; black words only, each with the keyline
  chrome: "{colors.scale.sparse.eighth-diamond}"  # the device's own surfaces: the status bar and the footer's tiles, a sparse dither; black words and glyphs only, each with the keyline
  thumb: "{colors.black}"  # a toggle's thumb on its off track, the light dither
  thumb-on: "{colors.white}"  # a toggle's thumb on its black, on track
  knob: "{colors.white}"  # a range slider's knob bar on its black fill
  text-disabled: "{colors.scale.sparse.sixteenth}"  # words and marks on a disabled control's face; exempt from contrast
  text-disabled-page: "{colors.scale.sparse.eighth}"  # a disabled row's name, state word and a slider's knob and value on white; exempt
  shadow-1: "{colors.scale.sparse.eighth}"  # elevation 1's offset: one black pixel in eight; no words or marks on it
  shadow-2: "{colors.scale.primary.2}"  # elevation 2's offset, a bottom sheet's: the light dither
  shadow-3: "{colors.scale.primary.1}"  # elevation 3's offset, a dialog's: the dark dither
  keyline: "{colors.white}"  # the line round an offset's outer edge, and round every word and mark on a dither, so each keeps an edge over a dithered ground
  badge: "{colors.black}"  # a count's box on a row: a figure, never a state (Exceptions → The count badge)
typography:
  # The primitives: Bitcount Single at one bit a pixel, each size a multiple of 10 px but the smallest, 26. Its line is 1.2 em to
  # 40 px, then tapers, each step on the 4 px grid and never under the font's own height: 56 at 50, 64 at 60, 72 at 70, 80 at 80;
  # the figures, 100 px and up, take the height of their digits.
  scale-26-regular:  # the second regular weight: a supporting line
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 400
    lineHeight: 32px
  scale-26-semibold:  # the one size off the tens
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 600
    lineHeight: 32px
  scale-26-bold:
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 700
    lineHeight: 32px
  scale-30-regular:  # the first regular weight: body
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 400
    lineHeight: 36px
  scale-30-semibold:
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 600
    lineHeight: 36px
  scale-30-bold:
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 700
    lineHeight: 36px
  scale-40-semibold:
    fontFamily: Bitcount Single
    fontSize: 40px
    fontWeight: 600
    lineHeight: 48px
  scale-40-bold:
    fontFamily: Bitcount Single
    fontSize: 40px
    fontWeight: 700
    lineHeight: 48px
  scale-50-semibold:
    fontFamily: Bitcount Single
    fontSize: 50px
    fontWeight: 600
    lineHeight: 56px
  scale-50-bold:
    fontFamily: Bitcount Single
    fontSize: 50px
    fontWeight: 700
    lineHeight: 56px
  scale-60-semibold:
    fontFamily: Bitcount Single
    fontSize: 60px
    fontWeight: 600
    lineHeight: 64px
  scale-60-bold:
    fontFamily: Bitcount Single
    fontSize: 60px
    fontWeight: 700
    lineHeight: 64px
  scale-70-semibold:
    fontFamily: Bitcount Single
    fontSize: 70px
    fontWeight: 600
    lineHeight: 72px
  scale-70-bold:
    fontFamily: Bitcount Single
    fontSize: 70px
    fontWeight: 700
    lineHeight: 72px
  scale-80-semibold:
    fontFamily: Bitcount Single
    fontSize: 80px
    fontWeight: 600
    lineHeight: 80px
  scale-80-bold:
    fontFamily: Bitcount Single
    fontSize: 80px
    fontWeight: 700
    lineHeight: 80px
  scale-100-semibold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 100px
    fontWeight: 600
    lineHeight: 68px
  scale-100-bold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 100px
    fontWeight: 700
    lineHeight: 68px
  scale-120-semibold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 120px
    fontWeight: 600
    lineHeight: 80px
  scale-120-bold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 120px
    fontWeight: 700
    lineHeight: 80px
  scale-160-semibold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 160px
    fontWeight: 600
    lineHeight: 108px
  scale-160-bold:  # figures only
    fontFamily: Bitcount Single
    fontSize: 160px
    fontWeight: 700
    lineHeight: 108px
  # The roles: each is one primitive, named beside it.
  hero:  # = typography.scale-60-bold
    fontFamily: Bitcount Single
    fontSize: 60px
    fontWeight: 700
    lineHeight: 64px
  display:  # = typography.scale-50-bold
    fontFamily: Bitcount Single
    fontSize: 50px
    fontWeight: 700
    lineHeight: 56px
  headline:  # = typography.scale-40-bold
    fontFamily: Bitcount Single
    fontSize: 40px
    fontWeight: 700
    lineHeight: 48px
  body:  # = typography.scale-30-regular on a 40 px line
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 400
    lineHeight: 40px
  label:  # = typography.scale-30-bold
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 700
    lineHeight: 36px
  title:  # = typography.scale-30-semibold
    fontFamily: Bitcount Single
    fontSize: 30px
    fontWeight: 600
    lineHeight: 36px
  caption:  # = typography.scale-26-semibold
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 600
    lineHeight: 32px
  caption-strong:  # = typography.scale-26-bold
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 700
    lineHeight: 32px
  caption-regular:  # = typography.scale-26-regular
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 400
    lineHeight: 32px
  caption-loose:  # = typography.scale-26-semibold on a 1.5 em line, 39 rounded to the 4 px grid: a text view's lines
    fontFamily: Bitcount Single
    fontSize: 26px
    fontWeight: 600
    lineHeight: 40px
rounded:
  none: 0px
  sm: 4px
  md: 8px
  lg: 12px  # the deck's base radius: buttons, chips, rows, cards, a text view's ring, a range slider's track (its fill's `md` and the 4 px of track around it)
  xl: 16px  # a segment's track: its items' `md` and the 8 px of track around them; a text input's frame: its square icon button 16 px in
  2xl: 32px  # a bottom sheet's top corners and the Sticky card's
  full: 9999px
spacing:
  xs: 4px
  sm: 8px
  md: 16px
  lg: 24px
  xl: 32px
  2xl: 48px
  edge: "{spacing.lg}"  # the screen's side margins
  port: "{spacing.md}"  # the side margin of the screens ported from the earlier firmware (Exceptions → The port's side margin)
  focus-offset: 4px
  target: 64px
  content: 432px
  status-bar: 44px
  footer: 96px  # buttons 64 px high, 16 over and under, so a ring leaves 8 px to the glass's edge
  list-row-height: 80px
  toggle-height: 32px
  toggle-width: 72px
  toggle-thumb-width: 40px
  slider-height: 52px
  button-width: 212px  # the standard button; a compact one is as wide as its words
  card-inset: 20px  # a choice card's and radio row's words in from the edge; the Sticky's and Vibe check's panel inset
  check-size: 44px  # a checkbox's and a radio's control
  check-dot: 16px  # a radio's dot on its black disc
  icon: 44px  # the art box of a glyph, its ink up to 44 px and no stroke under `stroke.hairline`; the footer's glyphs are drawn at it 1:1
  mark: 42px
  mark-dot: 26px  # the mark less twice its edge and `xs`
  progress: 12px
  progress-lead: 16px  # the bar that runs out first
  step-gap: 12px
  page-dot: 8px
  page-pill: 28px
  scroll-thumb: 8px  # the indicator lane's width, and the shortest piece
  scroll-length: 248px
  scroll-x: 467px  # the lane's left edge on the glass, 1 px clear of the 6 px editing ring round a full-width view
  list-row-compact: 60px  # a menu row: the old firmware's 72 px pitch less `step-gap`, the gap between two rows
  banner: 74px  # the first-capture banner's height
  banner-disc: 58px  # the banner icon's white disc, `spacing.sm` in from the banner's end
  status-glyph: "{spacing.xl}"  # the status bar's glyphs' art box (the person's 32 px)
  status-mark: 85px
  status-mark-slot: 73px  # the status block's mark slot: the widest compiled mark (clock, link-off), the art flush left; words stand `edge` + slot + `lg` in
  overlay-offset: 6px  # how far an offset stands from its box, at every elevation level
  key-gap: 12px  # between the keyboard's keys, across and down: a key's 4 px ring 4 px out leaves 4 px
  # The gaps by role, each a step of the scale. A pair's gap is measured between the two texts' own boxes (the font's height, no leading, less the cell only "p" and "q" use).
  pair-sm: "{spacing.sm}"  # a row's label over its one line
  pair-md: "{spacing.md}"  # a title over a wrapped description; a headline over body
  pair-lg: "{spacing.lg}"  # a display or a hero over body
  pair-xl: "{spacing.xl}"  # unused: a modal's title over its message is `pair-md`; kept until the person decides whether it goes
  item: "{spacing.md}"  # row to row, button to button
  group: "{spacing.lg}"  # a dialog's message to its buttons; a group's name under a heading and over the group before it
  section: "{spacing.2xl}"  # above a section heading
  stroke:
    hairline: 2px
    default: 3px
    focus: 4px
    strong: 4px
    edit: 6px
elevation:  # how high a surface stands off the page: denser is higher, one distance for every level
  0:  # flat: on the page
    outline: "{spacing.stroke.default}"
  1:  # raised: floats over the page without taking it over; no surface yet
    outline: "{spacing.stroke.strong}"
    shadow: "{colors.shadow-1}"
    offset: "{spacing.overlay-offset}"
    keyline: "{spacing.stroke.hairline}"
  2:  # anchored: a bottom sheet, offset up from its one exposed edge
    outline: "{spacing.stroke.strong}"
    shadow: "{colors.shadow-2}"
    offset: "{spacing.overlay-offset}"
    keyline: "{spacing.stroke.hairline}"
  3:  # floating: a dialog, offset down and to the right
    outline: "{spacing.stroke.strong}"
    shadow: "{colors.shadow-3}"
    offset: "{spacing.overlay-offset}"
    keyline: "{spacing.stroke.hairline}"
motion:
  state-change:
    duration: 0ms
    delay: 0ms
    timingFunction: steps(1, start)
  surface-enter:
    duration: 0ms
    delay: 0ms
    timingFunction: steps(1, start)
  surface-exit:
    duration: 0ms
    delay: 0ms
    timingFunction: steps(1, start)
  wait-indicator:
    duration: 0ms
    delay: 1000ms
    timingFunction: steps(1, start)
  self-update:
    duration: 0ms
    delay: 5000ms
    timingFunction: steps(1, start)
  clock-tick:
    duration: 0ms
    delay: 60000ms
    timingFunction: steps(1, start)
  password-reveal:  # a masked field's last typed character shows this long, then becomes a bullet (Exceptions)
    duration: 0ms
    delay: 1500ms
    timingFunction: steps(1, start)
  key-repeat-delay:  # a held UP or DOWN steps again once it has been held this long (Focus and input)
    duration: 0ms
    delay: 600ms
    timingFunction: steps(1, start)
  key-repeat-period:  # then steps again this often while it is held, each step's frame landed first
    duration: 0ms
    delay: 500ms
    timingFunction: steps(1, start)
  toast-dwell:  # a toast's outcome leaves by itself this long after it shows; a wait has no dwell (Components → The kit → Toast)
    duration: 0ms
    delay: 5000ms
    timingFunction: steps(1, start)
  save-dwell:  # a hands-free recording's save sheet saves as Note this long after it shows or the last press or touch (Exceptions → The hands-free save sheet saves as Note)
    duration: 0ms
    delay: 5000ms
    timingFunction: steps(1, start)
sound:  # the buzzer's words, each in the agent deck's note format: wave, a start and an end pitch (0 for no slide), a length, on or off; a pitch of 0 is a rest (Motion → Sound)
  band-low: 2000Hz   # every pitch at or above, round the buzzer's 4 kHz resonance
  band-high: 6000Hz  # and at or below
  tick-max: 40ms     # a tick, on every press and every repeated step
  max: 600ms         # any other sound
  tick:  # every press, and every repeated step of a held key
    - {wave: pulse-50, hz: 4000, hzEnd: 0, ms: 30, volume: 255}
  at-end:  # a step that can go no further: two ticks, lower than the press's
    - {wave: pulse-50, hz: 2637, hzEnd: 0, ms: 25, volume: 255}
    - {wave: pulse-50, hz: 0, hzEnd: 0, ms: 45, volume: 0}
    - {wave: pulse-50, hz: 2637, hzEnd: 0, ms: 25, volume: 255}
  error:  # that did not work: "womp womp", two notes down and the last sliding lower
    - {wave: pulse-50, hz: 4186, hzEnd: 0, ms: 150, volume: 255}
    - {wave: pulse-50, hz: 0, hzEnd: 0, ms: 50, volume: 0}
    - {wave: pulse-50, hz: 3322, hzEnd: 0, ms: 150, volume: 255}
    - {wave: pulse-50, hz: 0, hzEnd: 0, ms: 50, volume: 0}
    - {wave: pulse-50, hz: 2794, hzEnd: 2093, ms: 200, volume: 255}
  success:  # only once the action succeeded: a rise of a fourth
    - {wave: pulse-25, hz: 3136, hzEnd: 0, ms: 80, volume: 255}
    - {wave: pulse-25, hz: 4186, hzEnd: 0, ms: 180, volume: 255}
  complete:  # a Mark complete took: a celebration, two short notes and a long one a fourth up
    - {wave: pulse-25, hz: 3136, hzEnd: 0, ms: 60, volume: 255}
    - {wave: pulse-25, hz: 0, hzEnd: 0, ms: 30, volume: 0}
    - {wave: pulse-25, hz: 3136, hzEnd: 0, ms: 60, volume: 255}
    - {wave: pulse-25, hz: 0, hzEnd: 0, ms: 30, volume: 0}
    - {wave: pulse-25, hz: 4186, hzEnd: 0, ms: 300, volume: 255}
  recording-start:  # a bip and a higher bip a fifth up
    - {wave: pulse-25, hz: 3520, hzEnd: 0, ms: 70, volume: 255}
    - {wave: pulse-25, hz: 0, hzEnd: 0, ms: 45, volume: 0}
    - {wave: pulse-25, hz: 5274, hzEnd: 0, ms: 120, volume: 255}
  recording-stop:  # the same pair falling
    - {wave: pulse-25, hz: 5274, hzEnd: 0, ms: 70, volume: 255}
    - {wave: pulse-25, hz: 0, hzEnd: 0, ms: 45, volume: 0}
    - {wave: pulse-25, hz: 3520, hzEnd: 0, ms: 120, volume: 255}
  lock:  # the Sticky locks: the earlier firmware's fall two octaves up, on the full square
    - {wave: pulse-50, hz: 4186, hzEnd: 0, ms: 45, volume: 255}
    - {wave: pulse-50, hz: 0, hzEnd: 0, ms: 15, volume: 0}
    - {wave: pulse-50, hz: 3136, hzEnd: 0, ms: 45, volume: 255}
  unlock:  # the Sticky unlocks: the same pair rising
    - {wave: pulse-50, hz: 3136, hzEnd: 0, ms: 45, volume: 255}
    - {wave: pulse-50, hz: 0, hzEnd: 0, ms: 15, volume: 0}
    - {wave: pulse-50, hz: 4186, hzEnd: 0, ms: 45, volume: 255}
components:
  status-bar:  # the device's own state on `chrome`, with the keyline on every word and glyph; no title and no rule
    backgroundColor: "{colors.chrome}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption-strong}"
    height: "{spacing.status-bar}"
    padding: "{spacing.md}"
  title-bar:  # a full-glass screen's title on white over a hairline: the keyboard's and the kit page's
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    height: "{spacing.status-bar}"
  footer:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    height: "{spacing.footer}"
    padding: "{spacing.md}"
    gap: "{spacing.sm}"
  nav-tile:  # one of the footer's five icon buttons: the device's own chrome, a 64 px rounded square with a black glyph and the keyline; no edge
    backgroundColor: "{colors.chrome}"
    textColor: "{colors.text-primary}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    width: "{spacing.target}"
  count-badge:  # a count on a row, a black pill with white digits centred by their ink — a pill at every count, never a circle; a figure, never a state
    backgroundColor: "{colors.badge}"
    textColor: "{colors.text-on-fill}"
    typography: "{typography.caption}"
    rounded: "{rounded.full}"
    height: "{spacing.xl}"
    width: "{spacing.2xl}"  # the least, so one and two digits are 48 wide and a lone digit is a pill, not a circle; wider when the digits' advance and `padding` either side need it, so three digits are 64
    padding: "{spacing.sm}"
  row-divider:  # the dotted rule between a menu's rows: the light dither, in the middle of the gap
    backgroundColor: "{colors.band}"
    height: "{spacing.stroke.hairline}"
  banner:  # a one-bit shape: a semicircle at the left, `rounded.md` at the right, its words with the keyline
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    height: "{spacing.banner}"
  button-action:
    backgroundColor: "{colors.surface-action}"
    textColor: "{colors.text-on-fill}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    width: "{spacing.button-width}"
    padding: "{spacing.md}"
  button-outline:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    width: "{spacing.button-width}"
    padding: "{spacing.md}"
  list-row:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.list-row-height}"
    padding: "{spacing.sm}"
  list-row-supporting:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-secondary}"
    typography: "{typography.caption}"
  list-row-chosen:
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
  menu-list:  # Home's menu: a column of compact rows, each a destination, `spacing.step-gap` apart and `spacing.xs` in from the column's sides, `spacing.step-gap` inside; hit across `spacing.target`, 2 px a side beyond the 60 drawn
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.headline}"
    rounded: "{rounded.lg}"
    height: "{spacing.list-row-compact}"
    padding: "{spacing.sm}"
  menu-list-focused:  # the row that has focus: black with white words, the ring kept (Exceptions → The menu row's focus fill); no other list does this
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
  pressed-fill:  # a control a finger holds, P-fill (menu row, footer tile, tonal, outline and ghost button, link, chip): black with white words, touch only, for the length of the press
    backgroundColor: "{colors.surface-pressed}"
    textColor: "{colors.text-on-fill}"
  pressed-edge:  # a control a finger holds, P-edge (action button, toggle icon button, segment item, radio row, choice card): a white face inside a `spacing.stroke.default` edge in `outline`, drawn inside the box
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
  sticky:  # the Sticky overlay's card: white, its edge the light dither, floating (Components → Sticky)
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.title}"
    rounded: "{rounded.2xl}"
    padding: "{spacing.card-inset}"
  vibe-check:  # Vibe check's panel: the Sticky's card on the page, flat — its light-dither edge and no offset (Components → Vibe check)
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.title}"
    rounded: "{rounded.2xl}"
    padding: "{spacing.card-inset}"
  tag:  # a black box with white words, in `caption` centred by their ink: a recording's kind on a row, a day's header on the timeline (Components → Tag)
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
    typography: "{typography.caption}"
    rounded: "{rounded.sm}"
    height: "{spacing.xl}"
    padding: "{spacing.sm}"
  timeline-row:  # a recording on the timeline: white, `rounded.md`, `spacing.sm` to the ink on every side (Exceptions → The timeline's row)
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    rounded: "{rounded.md}"
    padding: "{spacing.sm}"
  timeline-rail:  # the line down a day's rows: the light dither, `spacing.stroke.hairline` wide (Exceptions → The timeline's rail)
    backgroundColor: "{colors.band}"
    width: "{spacing.stroke.hairline}"
  timeline-strike:  # the line through a ticked row's transcript: black, `spacing.stroke.default` thick (Components → Timeline)
    backgroundColor: "{colors.text-primary}"
    height: "{spacing.stroke.default}"
  check-mark:  # a completed follow-up's box, the checkbox's look at `spacing.lg`: it tells a state and takes no input
    backgroundColor: "{colors.band}"
    rounded: "{rounded.sm}"
    size: "{spacing.lg}"
  check-mark-on:  # black with a white 16 x 12 check
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.thumb-on}"
    rounded: "{rounded.sm}"
    size: "{spacing.lg}"
  toggle:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    rounded: "{rounded.full}"
    height: "{spacing.toggle-height}"
    width: "{spacing.toggle-width}"
  toggle-on:
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.text-on-fill}"
  toggle-thumb:
    backgroundColor: "{colors.thumb}"
    rounded: "{rounded.full}"
    width: "{spacing.toggle-thumb-width}"
  toggle-thumb-on:
    backgroundColor: "{colors.thumb-on}"
    rounded: "{rounded.full}"
    width: "{spacing.toggle-thumb-width}"
  checkbox:  # the toggle's look as a square: off is the light dither inside a `spacing.stroke.default` outline
    backgroundColor: "{colors.band}"
    rounded: "{rounded.md}"
    size: "{spacing.check-size}"
  checkbox-on:  # black with a white check, the toggle's thumb
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.thumb-on}"
    rounded: "{rounded.md}"
    size: "{spacing.check-size}"
  radio:
    backgroundColor: "{colors.band}"
    rounded: "{rounded.full}"
    size: "{spacing.check-size}"
  radio-on:  # black with a white dot
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.thumb-on}"
    rounded: "{rounded.full}"
    size: "{spacing.check-size}"
  radio-dot:
    backgroundColor: "{colors.thumb-on}"
    rounded: "{rounded.full}"
    size: "{spacing.check-dot}"
  icon-button:  # a square of `spacing.target`; the four button variants, and the toggle icon button black when on
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    rounded: "{rounded.lg}"
    size: "{spacing.target}"
  icon-button-on:
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.text-on-fill}"
    rounded: "{rounded.lg}"
    size: "{spacing.target}"
  button-tonal:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    width: "{spacing.button-width}"
    padding: "{spacing.md}"
  button-ghost:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    width: "{spacing.button-width}"
    padding: "{spacing.md}"
  value-row:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  value-row-value:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-secondary}"
    typography: "{typography.label}"
  detail-row:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-secondary}"
    typography: "{typography.caption}"
    padding: "{spacing.sm}"
  section-heading:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-secondary}"
    typography: "{typography.caption}"
  segment:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.xl}"
    height: "{spacing.target}"
    padding: "{spacing.sm}"
  segment-chosen:
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
    rounded: "{rounded.md}"
  progress-bar:  # round-capped pieces: the black fill, then the light-dither track after a gap of `spacing.sm`
    backgroundColor: "{colors.band}"
    textColor: "{colors.surface-action}"
    rounded: "{rounded.full}"
    height: "{spacing.progress}"
  page-dot:  # a hollow dot; the current page is a black pill `spacing.page-pill` wide
    backgroundColor: "{colors.background}"
    rounded: "{rounded.full}"
    size: "{spacing.page-dot}"
  page-pill:
    backgroundColor: "{colors.surface-action}"
    rounded: "{rounded.full}"
    width: "{spacing.page-pill}"
    height: "{spacing.page-dot}"
  radio-row:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.list-row-height}"  # a floor: the row grows with its words, `spacing.xs` above and below them
    padding: "{spacing.card-inset}"
  choice-mark:
    backgroundColor: "{colors.background}"
    textColor: "{colors.surface-action}"
    rounded: "{rounded.full}"
    size: "{spacing.mark}"
  choice-card:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    rounded: "{rounded.lg}"
    padding: "{spacing.card-inset}"
  text-view:  # no box: its corners shape its ring, and its words stand padding inside the view
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption-loose}"
    rounded: "{rounded.lg}"
    padding: "{spacing.sm}"
  range-slider:
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    rounded: "{rounded.lg}"
    height: "{spacing.slider-height}"
    padding: "{spacing.xs}"
  range-slider-fill:
    backgroundColor: "{colors.surface-on}"
    textColor: "{colors.text-on-fill}"
    typography: "{typography.caption}"
    rounded: "{rounded.md}"
  range-slider-knob:
    backgroundColor: "{colors.knob}"
    rounded: "{rounded.full}"
    width: "{spacing.sm}"
  carousel-card:  # white inside a `spacing.stroke.default` outline; never the light dither
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.body}"   # its title `display`
    rounded: "{rounded.lg}"
    padding: "{spacing.card-inset}"
  roller:  # a value in a long ordered list or range: three rows of 32, 48 and 32, the value between its neighbours
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.2xl}"      # the middle row, the value; the neighbours are `spacing.xl`, 112 in all
  roller-neighbour:  # a row above or below the value; a tap on it reaches `spacing.xs` beyond the roller (Exceptions)
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-secondary}"
    typography: "{typography.caption}"
    height: "{spacing.xl}"
  roller-open:  # the middle row inverted, as `sheet-option-chosen`
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
    rounded: "{rounded.md}"
  scroll-indicator:  # the thumb; the track pieces round it are the light dither
    backgroundColor: "{colors.surface-on}"
    width: "{spacing.scroll-thumb}"
    height: "{spacing.scroll-length}"
  status-block:
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
  dialog:  # elevation 3: a `spacing.stroke.strong` outline, and an offset in the dark dither down and right
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.body}"
    rounded: "{rounded.md}"
    padding: "{spacing.lg}"
    elevation: "{elevation.3}"
  network-row:  # a Wi-Fi network: its name over its facts, its signal at the right end
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    rounded: "{rounded.lg}"
    height: "{spacing.list-row-height}"
    padding: "{spacing.md}"
  network-row-chosen:  # the network in use or being joined: the inversion
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
  network-line:  # the Wi-Fi screen's network: one line, its name in `label`, its marks at the right end
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  network-line-chosen:  # the network chosen: the inversion
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
  text-input:  # the frame of a text or password input; its words `label`, its placeholder `caption`
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.xl}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  text-input-disabled:  # the light dither, no outline, its words and button glyph `text-disabled`
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-disabled}"
    typography: "{typography.label}"
    rounded: "{rounded.xl}"
    height: "{spacing.target}"
  input-icon-button:  # the eye or the cross inside a field: 34 px square (the person's D, 2026-12-22; not a token), square corners, hit across `spacing.target`
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    rounded: "{rounded.none}"
    size: 34px
  key:  # a character key of the keyboard: the light dither, no edge, black words
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.md}"
    height: "{spacing.target}"
    width: "{spacing.target}"
  key-chrome:  # Shift, Delete, 123, ABC, #+= and Space: white inside a `spacing.stroke.default` edge
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.md}"
    height: "{spacing.target}"
  key-chosen:  # Shift while the capitals page is on
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
    typography: "{typography.label}"
    rounded: "{rounded.md}"
    height: "{spacing.target}"
  dropdown:  # a value row with a select chevron beside the value, in the text input's frame: a `spacing.stroke.default` outline
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.xl}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  sheet:  # the select list, elevation 2: full width, anchored to the glass's bottom, a strong outline and an offset up from its top edge
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.2xl}"
    padding: "{spacing.edge}"
    elevation: "{elevation.2}"
  sheet-option:  # a row of the sheet's list view, 64 px at least and growing with its words
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.body}"   # the chosen one `label`
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  sheet-option-chosen:
    backgroundColor: "{colors.surface-chosen}"
    textColor: "{colors.text-on-fill}"
  horizontal-pager:  # a strip of chips that turns by page, with its page in words ("1 of 2") under it — a list view's, when its screen asks, is the same words
    backgroundColor: "{colors.band}"
    textColor: "{colors.text-primary}"
    typography: "{typography.label}"
    rounded: "{rounded.lg}"
    height: "{spacing.target}"
    padding: "{spacing.md}"
  status-line:  # plain words between two rules, no box: the lower rule shows only while news does
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.caption}"
    height: "{spacing.list-row-height}"
    padding: "{spacing.edge}"
  divider:
    backgroundColor: "{colors.divider}"
    height: "{spacing.stroke.hairline}"
  focus-ring:
    backgroundColor: "{colors.focus-ring}"
    width: "{spacing.stroke.focus}"
  focus-ring-edit:
    backgroundColor: "{colors.focus-ring}"
    width: "{spacing.stroke.edit}"
  card-outline:
    backgroundColor: "{colors.outline}"
    width: "{spacing.stroke.default}"
  band:
    backgroundColor: "{colors.band}"
    height: "{spacing.sm}"
  lock-clock:  # the hour over the minute, 160 px figures; the person's choice, closest to the first firmware's 165
    backgroundColor: "{colors.background}"
    textColor: "{colors.text-primary}"
    typography: "{typography.scale-160-bold}"
---

# ALXV Labs FolloUp — Design

FolloUp's design system: the principles behind its screens, and the greys, type, spacing, shapes, motion, words and
components they are built from. FolloUp is a voice-first place to catch an idea, a to-do or a note at the moment it
arrives — Gemini transcribes and summarises it, the MicroSD card keeps it, and the ones that matter stay in view as
stickies on an always-on e-paper glass. It is designed for e-ink first, the reTerminal Sticky's 3.97-inch
black-and-white panel with three buttons, a touch panel and a buzzer, and for everyone who will use it. The firmware
carries its tokens in [design_tokens.h](components/design_tokens/include/design_tokens.h)
([DESIGN_BRIEF §15](.agents/skills/design-system/references/brief.md#15-tokens-in-code)); the glass and its refresh
modes are [STICKY_HARDWARE_SPECS](docs/STICKY_HARDWARE_SPECS.md).

## Overview

### Brand and character

- **A quiet reminder, not another screen.** FolloUp lives on a fridge, a desk or a wall and holds what matters next;
  it never asks to be checked, and it never blinks for attention.
- **Ink on paper.** Black type on a white glass, cut with clean lines and solid shapes — a device that looks printed,
  not lit, and reads the same in sunlight as on a dim desk.
- **Plain and kind.** Short, warm, exact words; one thing at a time; nothing that hurries the person.

### Principles

When two pull against each other, the earlier wins — between options that both meet DESIGN → Accessibility.

1. **Accessible by default.** Every screen works by the UP, DOWN and OK buttons alone, tells every outcome in words
   and in sound, and is sized for the glass, not a laptop. No screen reader runs here, the buttons work with wet
   hands, gloves or a tremor where touch does not, and a size chosen on a laptop is the wrong size on a 3.97-inch
   panel.
2. **Black and white first.** Every screen reads in pure black and white, and grey only adds to it. The panel shows
   four levels only on a greyscale full refresh; every other refresh is one bit a pixel, which turns dark grey black
   and light grey white — except a grey fill, which is drawn as its dither.
3. **Still, and changed sparingly.** The glass changes only when something changed, in as few refreshes and
   over as small an area as the change needs. A full refresh flashes the whole glass for 1 s on a V2.0 and 1.6 s on a
   V1.0; partial refreshes leave traces that build up, and every refresh costs battery.
4. **Glanceable and calm.** A screen is read in a glance from where the device hangs, and stays true with no power:
   one primary item, the largest type that fits, capture one action away — the AI button or a Record button — and a
   designed last frame, because it stays on the glass while the device sleeps.
5. **One system.** Every grey, size, space, stroke, radius and timing is a token here; a value that is not here is
   an exception, argued in DESIGN → Exceptions.
6. **Corners are concentric, always.** A rounded element inside a rounded parent shares the parent's corner centre,
   and so does every focus ring round a rounded element — a button inside a field, an item inside its track, a ring
   round a control: two curves at a corner never run at odds (the arithmetic is DESIGN → Shapes → Corners).

## Colors

### The four levels

- **The glass has four greys and no colour**: `scale.primary` 0 to 3, black to white — the system's one palette.
  Black and white carry the system; the two greys between are dithers on the UI and true greys in images.
- **Only a greyscale full refresh draws all four; every other refresh draws two** — levels 0 and 1 become black, 2
  and 3 white, except a grey fill, which is its dither. Most frames are partial, so a screen is designed in its
  partial-refresh form first.
- **The two greys are for images only** — a photo, an illustration or artwork, drawn with a greyscale full refresh on
  a screen left still; never a UI element, which the next partial refresh would collapse.
- **Every grey on a UI element is a dither** — a fixed black-and-white pattern locked to the glass's pixels, which
  every refresh keeps: `scale.primary.1` as one white pixel in four, `scale.primary.2` as three in four. Three sparser
  patterns, `scale.sparse`, are one black pixel in sixteen, one in eight and one in eight staggered — no panel level, so
  `scale.primary` is the panel's four greys and `scale.sparse` the three patterns beside them. The sixteenth and the eighth
  are for a disabled control's words, the eighth too for elevation 1's offset, and the staggered eighth, `eighth-diamond`, for
  the device's own chrome, the status bar and the footer's tiles (`chrome`). It is every other dot of the light dither's lattice in a
  checker, so it has the eighth's lightness and none of its horizontal ruling.
- **Text and lines are never dithered** — a grey text or line role draws solid: level 1 black, level 2 white — except
  a disabled control's words, `text-disabled` and `text-disabled-page`, which draw in their sparse dither, still one
  bit a pixel (DESIGN → Components → States → Disabled), and the unlit bars of a signal glyph (DESIGN → Exceptions).

### Roles

- **`background`** — white: the glass behind everything.
- **`text-primary`, `outline`, `focus-ring`** — black: every word that must read, every edge, where the buttons'
  focus is.
- **`surface-action`, `surface-chosen`, `surface-on`** — black: the one action a screen is for, a chosen segment item
  or home row, a toggle, checkbox or radio that is on, a slider's fill or a scroll indicator's thumb. Inversion shows what is chosen or on, never focus, which is
  always the ring — but for Home's menu rows, which fill black while they have it, the ring kept (Exceptions → The menu row's focus fill); each job keeps its own role, so one can change without the others.
- **`surface-pressed`** — black: the face of a control a finger holds, for the length of the press and for a touch only (Components →
  States → Pressed). A press is its own job, so it has its own role and can change without the others; it is black because a white
  face says nothing is happening, and a control whose black already says something takes the edge look instead.
- **`text-on-fill`** — white: words on any black surface.
- **`text-secondary`, `divider`** — dark grey: supporting words, timestamps, the rule between rows. Black on every
  product refresh, so never the only difference between two things.
- **`band`** — light grey as a dither fill: a toggle's, segment's or slider's track, a chip's, card's or tonal button's
  fill, a progress bar's track, decoration, on every refresh. Words on it are `text-primary`, black, only; never an
  edge, never the only sign of a state.
- **`chrome`** — the device's own surfaces as a sparse dither, `scale.sparse.eighth-diamond`: the status bar's ground and the
  footer's five tiles' faces, lighter than `band` so the device's state and its way round recede behind the content. Black words and glyphs
  only, each with the keyline; never an edge, never the only sign of a state. A `band` fill is unchanged everywhere else — a track, a chip,
  a card, the banner — which sit beside black controls and words and need the denser grey to read as a surface. **A greyscale full refresh
  reads the chrome as white**, as it reads every sparse code (its top two bits are level 3): the bar's and the tiles' fills vanish and the words
  and glyphs stand on the white glass, 21 : 1 (Exceptions → The chrome on a greyscale refresh).
- **`thumb`, `thumb-on`, `knob`** — a toggle's thumb, black on its dither track when off and white on its black track
  when on, which a checkbox's check and a radio's dot are too; a range slider's knob bar, white on its black fill. Each is the mark that clears 3 : 1 on its own surface
  — the thumb on `band`, the other two on `surface-on` — so each flips with it.

- **`shadow-1`, `shadow-2`, `shadow-3`, `keyline`** — an offset's dither by elevation level — the eighth (one black pixel in
  eight), the light dither and the dark dither — and the white line that rings its outer edge (Elevation & Depth). No words or
  marks stand on an offset, so it needs no contrast pair; it is decoration and exempt.
- **`text-disabled`, `text-disabled-page`** — sparse dithers, one black pixel in sixteen and in eight: the words and
  marks on a disabled control's light-dither face, and a disabled row's name and state word, a disabled slider's knob
  and value, a disabled radio mark's dot on the white. Each is one step lighter than the ground it sits on, so a
  disabled control looks inert; exempt from contrast, as a disabled control is, and never the only sign of a state —
  the reason is in words.

### Contrast floors

**Text meets 4.5 : 1 and a non-text part 3 : 1, on a full refresh and on a partial one.**

| Pair | Full refresh | Partial refresh |
| --- | --- | --- |
| Black on white — text, outlines, the focus ring | 21 : 1 | 21 : 1 |
| Dark grey on white — supporting text, dividers, on a greyscale frame only | 7.5 : 1 | 21 : 1 |
| White on black — words on a chosen row, a pressed face or the action button | 21 : 1 | 21 : 1 |
| Dark grey on black | 2.8 : 1 — never painted | 1 : 1 |
| Black on `chrome` — the status bar's words and glyphs, a footer tile's glyph | 18.4 : 1 (21 : 1 on a greyscale refresh, which reads the chrome as white) | 18.4 : 1 |

- **These are the levels' ratios, not the glass's** — e-paper's white is paper grey and its black is not ink black,
  so each ratio is an upper bound on the device. That is why words are only ever black on white or white on black.
- **A disabled control is exempt** — its words are 1.23 : 1 on the light-dither face and 1.14 : 1 on the white (the
  patterns' averages in linear light), held by nothing but legibility on the glass and the reason in `caption`, solid
  `text-secondary`, beside or under it.
- **Every pair, with its proof on both refreshes, is in
  [CONTRAST §2](.agents/skills/design-system/references/contrast.md#2-contrast-pairs).**

## Typography

### Face

- **Bitcount Single, compiled into the firmware** — a pixel font, each letter built from square cells, under the SIL
  Open Font License; at one bit a pixel its strokes are the glass's own pixels.
- **Weights 600 and 700, and a 400 at two sizes.** A lighter weight breaks up at one bit a pixel, so the regular weight is cut at
  two sizes only: `body`, 30 px, whose 3 px strokes keep its gaps open at 40 px of line, and `caption-regular`, 26 px, for a
  supporting line under `body` or `title` words. Its strokes are thinner than the 600's and the 700's at the same size, so it is
  held to a supporting line and judged on the glass; no screen sets it yet. Hierarchy comes from size and weight, never from
  grey alone. Below 50 px the 600 and 700 look alike, so size carries the hierarchy there, and `body`'s 400 against `label`'s
  700 is the one pair at 30 px that differs by weight; at 26 px `caption-strong`'s 700 over `caption`'s 600 is the one pair
  that does.
- **Every size is a multiple of 10 px, but the smallest, 26** — the font's cell is a tenth of the em, so each cell is whole
  pixels. At 26 px a cell is 2.6 px, so its cells fall 2 and 3 px wide, unevenly, and a digit or a letter reads a little
  ragged at one to one. The person took it over 20 px, which read too small on the glass (agent-jam-sticky, 2026-11-26, after
  both on a V1.0; taken here 2026-12-01 on mock 6). There is no size between 26 and 30, and none under 26.
- **Glyphs are drawn at one bit a pixel** on every refresh, so a stroke is solid black, never a grey edge that
  thresholds into a ragged one — a disabled control's words are the one text in a dither (`text-disabled`), and
  still one bit a pixel: every stroke pixel is the pattern, with no grey edge.
- **"p" and "q" are one cell deeper than the typeface draws them** — Bitcount gives "p", "q", "g", "y" and "j" one cell below the
  baseline. On a thin "p" that stub, 3 px at 26 and 30 px, reads as a backwards "a" on a V1.0 (the person, 2026-12-25: "the bottom of
  the letter "p" on the device is clipped making it look like a backwards "a"").

  `deepen_descenders.py` adds one more cell under the stem of "p" and of "q" in copies of the three TTFs before `make_fonts.sh`
  compiles them. Those two then go a cell below "g", "y" and "j" (the person, 2026-12-25, on `preview_pq_label_x4.png` and `preview_settings_before_after.png`: "I think the change looks good lets go with
  that extended stem"). The cost is in the line. A compiled font's height and baseline come from its deepest glyph, so every size's
  `line_height` and `base_line` grow, by 2 to 3 px at 26 and 30 px ([TYPOGRAPHY §18](.agents/skills/design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)). FitLineBox centres the font's box in the
  role's line, so it seats a word higher: 1 px for `label`, `caption`, `title` and `body`, 2 for `headline` and `display`, 3 for `hero`.
  `ui::SeatWord` lowers the words of a list row (the menu rows, the network rows) by that lift, so the count badge and the glyphs beside
  them keep their centre. What is placed by a word's ink elsewhere (the timeline's box and glyphs, the record line) follows the word. No
  token or role changes; the roles' line pitches stay.

- **Chinese falls back to Noto Sans SC** — Bitcount has no Chinese, so each Bitcount size words are set in names a Noto
  cut as its fallback (the person, 2027-01-01: "I think C looks the best and most legible"). The Latin letters, the
  figures, the line box and the baseline stay Bitcount's. Which weight takes which cut, and what each holds, is
  [TYPOGRAPHY §18](.agents/skills/design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)'s.

### Scale and roles

At 235 ppi a pixel is 0.108 mm and a point is 3.26 px.

- **The scale is the primitives** — 26 px, then 30 to 80 px in steps of 10, and 100, 120 and 160 px for figures, each at 600 and
  700 (`typography.scale-30-semibold` and its siblings). Lines are 1.2 em apart up to 40 px and closer as the size
  grows: 56 px at 50, 64 at 60, 72 at 70 and 80 at 80, each on the 4 px grid and never under the font's own height.
  Figures sit on the height of their digits: 68 px at 100, 80 at 120 and 108 at 160. Thirty px also comes at 400,
  `typography.scale-30-regular`, and `body` sets it on a 40 px line; 26 px comes at 400 too, `typography.scale-26-regular`,
  which `caption-regular` takes on its 32 px line. A screen takes a role, never a primitive. No screen
  shows the primitives themselves.
- **A role is one primitive:**

| Role | Primitive | Size | Use |
| --- | --- | --- | --- |
| `hero` | `scale-60-bold` | 60 px, 18.4 pt | A figure or a word taken in at a glance — never the clock, which has a size of its own |
| `display` | `scale-50-bold` | 50 px, 15.3 pt | One per screen at most: a sticky's words |
| `headline` | `scale-40-bold` | 40 px, 12.3 pt | A screen's title |
| `body` | `scale-30-regular` on a 40 px line | 30 px, 9.2 pt | Everything people read: a transcript, a summary, a note; a row's state and value words; a status block's description |
| `label` | `scale-30-bold` | 30 px, 9.2 pt | A title bar's title, buttons, hints, tags, a row's title, a choice card's name, every option of a select sheet, a field's typed text, a Wi-Fi network line's name — `body`'s size, in bold |
| `title` | `scale-30-semibold` | 30 px, 9.2 pt | A heading or a small chip's words: `label`'s size one weight lighter, so it reads between `body` and `label`; a card's words read at length — the Sticky's, Vibe check's |
| `caption` | `scale-26-semibold` | 26 px, 8 pt | Timestamps, the date line, the tracker's words, a count badge's digits, a field's placeholder, a Wi-Fi network's name and its facts, the status band's news — the smallest words on the glass, 16 px a character |
| `caption-strong` | `scale-26-bold` | 26 px, 8 pt | `caption`'s size, bold: the status bar's clock and percentage; a name one size under `label` over a line in `caption`; a card's date over its counter |
| `caption-regular` | `scale-26-regular` | 26 px, 8 pt | `caption`'s size at `body`'s weight: a supporting line under `body` or `title` words. No FolloUp screen sets it yet |
| `caption-loose` | `scale-26-semibold` on a 40 px line | 26 px, 8 pt | A text view's lines: `caption` on a line 1.5 em apart (39 px), rounded to the 4 px grid, easy to follow back |

### Reading

- **24 characters of `body` a line** across the content width — wrap, never truncate, words people read.
- **A Chinese line never starts with closing punctuation, never ends with an opening mark, and never parts a figure from
  its unit** — no line starts with "，" or "。" or ends with "“", and "30" stays with "秒". The break moves back instead.
  It is applied in dialogs, toasts, banners, carousel cards' titles and words, text views, empty blocks and Vibe check's
  reason ([APP_ARCHITECTURE §13](docs/APP_ARCHITECTURE.md#13-language)).
- **Truncate only a label whose full words are one press away.**
- **`hero` and `display` are large text** for contrast — WCAG's 14 pt bold.
- **`hero` and `display` set one or two lines** — a third line is `body`.
- **Figures keep their width** — every character is the same width — so a changing number, the clock, the battery, a
  recording's timer, "3 of 5", redraws the same area.

## Layout

### The one glass

- **480 × 800 portrait, one to one** — the 3.97-inch 800 × 480 panel turned on its side, at 235 ppi. Nothing adapts,
  because the glass never changes size; every screen keeps the same regions in the same places, but for the optional status band.
- **A mock is drawn at 480 × 800 px in both its full-refresh and its partial-refresh form**, and judged on the glass of
  a V1.0 and a V2.0 board.

### Regions

- **The status bar** — `spacing.status-bar` along the top edge, on `chrome`, with no title and no rule: the device's own state, on every
  screen. At the left is the clock ("--:--" while it is not set). At the right, left to right: the power mark once the power-off dialog's Ok is
  chosen, or in its place the sleep mark while the Sticky sleeps; the Gemini star while Gemini is ready; the Wi-Fi glyph; the battery glyph and its
  percentage. Each word and glyph has the 2 px keyline. A screen's title is its `headline`,
  the first line of its content. It redraws on the minute (`motion.clock-tick`) and with any redraw that happens anyway, and waits
  while an overlay covers the screen. The keyboard and the kit page keep a **title bar** instead — a title on white over a hairline
  (Exceptions → The kit page).
- **The status band** — optional: a screen that can get news reserves `spacing.list-row-height` between its title bar and its
  content, and leaves it white until news comes, so nothing moves when it does; its words stand between the title bar's
  rule above and a `spacing.stroke.hairline` rule below that shows only with news, no box and no fill. A screen that
  cannot get news has none; it is the one region on some screens and not others, by the person's decision.
- **The content** — one column inside `spacing.edge` margins, `spacing.content` wide, one primary item per screen.
- **The title is the first line of the content, and the status bar is no block beside it** — the bar is the device's own and
  belongs to no screen, so no gap is read between it and a title: the title's place is its own spot, `kPort`, `kColumn` or
  `kSettings` in `widgets::TitleSpot` (`components/widgets/include/widgets/layout.h`). Follow-ups, Summary, Vibe check and Details stand
  at `spacing.port` from the left and `spacing.md` under the bar; Wi-Fi, Network details and Time at `spacing.edge` and `spacing.lg`;
  Settings at `spacing.edge` and `spacing.md`. Each is one of the approved screens as built, and a screen takes its spot from the
  kit and never writes its own x and y.
- **A view with a sheet or a dialog open is measured on its top layer** — the sheet's or the dialog's own words and boxes are the
  view; the screen under it is measured by its own view, so its edges are never read twice.
- **The footer** — `spacing.footer` along the bottom edge, 96 px so a 64 px button has 16 over and under it and its ring leaves 8 px to
  the glass's edge. It holds the mic status glyph at the left and the global navigation at the right — five `nav-tile`s (icon buttons on `chrome`), Settings, Wi-Fi,
  Time, Sticky and Home, `spacing.sm` apart — on every screen but Welcome. A screen's own action buttons stand in its content, above
  it, two at most. The tile of the screen the person is on only ticks; Home pressed on Home is a manual clear of the glass, a full
  refresh (Motion). The mic is a status and never a stop: the plain microphone when ready to record, a black tile while recording, the
  slashed microphone only when recording cannot happen (no SD card, or Mic switched off on Settings). The tile is the icon button's 64 px, `rounded.lg`, `surface-chosen`, in the mic's own place (x 16–79, y 720–783),
  the microphone in white on it, with no ring. The names the mic carries are "Ready to record", "Recording", "Can’t record: no SD card" and "Can’t record: mic is off"; with both, the card's. Welcome's carousel footer holds Back and the action button side
  by side at its right end, `spacing.md` apart, the action button last at the right edge; with Back absent, the action button stays
  where it stands. A bottom sheet covers the footer, and its own foot,
  Cancel, stands in the footer's place, but the save sheet's, which has none; so does an overlay that covers it, the Sticky's card, whose foot is Close, Previous and Next. A footer holds no legend of what UP, DOWN and OK do, ever — not on a roller, not on a sheet; a draft never draws one (Accessibility). An open roller leaves the footer as it is.

### Spacing

- **A 4 px base** — `xs` 4, `sm` 8, `md` 16, `lg` 24, `xl` 32, `2xl` 48 px. Related things sit closer than groups.
- **A pair's gap is measured between the two texts' own boxes**, the font's height with no leading, less the cell under the
  baseline that only "p" and "q" use (Typography → Face). It scales with the larger
  text: about 0.3 to 0.5 em, rounded to the scale. A row's label over its one line is `pair-sm`, 8. A title over a wrapped
  description, or a `headline` over `body`, is `pair-md`, 16. A `display` or `hero` over `body` is `pair-lg`, 24. A modal's title
  over its message is a title over a wrapped description, so `pair-md` too. `pair-xl`, 32, has no use now. A pair's gap is always under the gap to the next group.
- **The gaps between components are measured between line or component boxes**, never between font boxes. Row to row and
  button to button is `item`, 16. A dialog's message to its buttons is `group`, 24, and so is a group's name to the heading over
  it and to the group before it. A section heading that follows other content has `section`, 48, over it. The first heading on a
  page keeps `lg` under the page's top padding. The screen's side margins are `edge`, 24.
- **A section heading's words start at `edge`** over boxes and controls, and over the setting rows whose words stand there. They
  start `md` in over rows whose words stand 16 in: value rows, detail rows, list rows, network rows, dropdowns and status blocks.
- **Every touch target is `spacing.target`, 64 px — 6.9 mm.** A control may draw smaller and pad its hit area — a
  toggle draws `spacing.toggle-height`, 32 px, a checkbox or radio `spacing.check-size`, 44 px, and each takes touches
  across 64.
- **Focus stops sit `spacing.md` apart or more**, side by side and stacked: a ring reaches 8 px, so no ring touches a
  neighbour, and a container that holds a stop lets its ring out or pads it.
- **A paged list's extent is its row boxes** — the row a person aims at is its whole `spacing.target` box, not the ink of the
  words on it, so a gap to a block beside a paged list is read from the first and last rows' boxes. This holds for a list only: any
  other block's extent is its ink.
- **The room above a button anchored `spacing.xl` over the footer's tiles is the page's room** — such a button stands where the
  footer's tiles fix it, and the gap above it is what the content leaves, never a step between two blocks that has to be on the scale
  (Network details' Back and Forget, Wi-Fi's Scan and Connect).
- **A list's count line stands at `spacing.edge`, with the list's band and ring** — its left edge is the column's, the same as the
  title's and the band's, whether the rows' words stand 16 in or not ("6 networks found" under Wi-Fi's rows).
- **The kit is the one source of a page's layout** — a margin, a gap, a rule, a title's place, a card's surface and an empty block
  are made by `widgets/layout.h` and `ui::NewRule`, and a screen, an overlay and the kit page ask the kit for each. A screen that
  needs a layout the kit has not got adds it to the kit in the same change, drawn first on the kit page, and the other screens take
  it from there (Components → The kit). The layout check's G7 flags what a screen writes by hand, and the screen audit's frames gate
  fails any audit frame — a screen, an overlay, the status line or a page of the kit — that is not the one the person approved
  (Components → The kit → Layout pieces).

### Paging

- **Content turns by page, never scrolls by pixel** — UP and DOWN move focus, and focus leaving the glass turns the
  page; a swipe up or down turns one page, as the buttons do. A pixel scroll would refresh the glass on every step.
- **A page shows only its own rows** — a row that grew with its words takes the room of more than one, and the next page's
  first row never shows in what is left: a list's band is cut to the page's last row and the focus ring's reach under it.
- **Focus wraps across pages** — DOWN on the last row of the last page goes to the first row of the first page, a page
  turn like any other.
- **A page with nothing to focus is still a stop** — a page of facts takes UP and DOWN as a page of rows does, one press
  a page, and the ring round it shows where the person is. Focus wraps over it like any other stop.
- **A screen of sections moves by rows, never by pixel** — headings and their controls taller than the room between the
  title and the footer move an item at a time. An item is a heading, a row with the words under it, a status block or a
  button. The view always starts on an item's top. It moves only as far as the ring needs, keeping the next stop whole ahead of it
  in both directions, and the first stop shows the page from its top. A swipe moves a screenful less one row. What has
  gone off the top is not drawn; what comes next shows cut at the foot (the person, 2026-12-27; Components → The kit →
  Section view). A list view still turns by whole pages.
- **A wait with a Stop moves the page just far enough to clear Stop** — while Settings scans the card, "Stop" and its focus ring stand
  above the wait toast as it is drawn. The page moves forward one item at a time, as far as that needs and no further, in
  the same refresh as "Stop" and the toast. Where they are clear already it does not move (Focus and input).

## Elevation & Depth

### Flat on white

- **Depth is a line and a hard offset, never a blur or a gradient** — a blur is greys a partial refresh throws away,
  and a gradient bands into four steps.
- **A raised surface — a dialog, a bottom sheet — has a `spacing.stroke.strong` outline and an offset**: its own shape
  `spacing.overlay-offset` away, in the dither of its elevation level (below), never solid black, ringed on its outer side by a
  `spacing.stroke.hairline` keyline in white. Over white the keyline is invisible; over a dithered ground — a disabled field, a
  card, a chip the sheet's edge crosses — it is what keeps the offset an edge. The outline, black on white, 21 : 1, is the
  surface's boundary whatever the offset does: the offset is decoration, exempt from contrast, and never the only sign of
  anything. A full-glass overlay — the keyboard — has no edge to lift off, so it draws neither.

### Elevation

- **A level says how a surface stands over the page, never what is chosen, focused, disabled or busy**; each is a token group
  in the front matter — an outline, an offset's dither, its distance and its keyline — and a component points at its level.

| Level | Surface | Offset's dither | Black share |
| --- | --- | --- | --- |
| `elevation.0` flat | everything on the page: rows, cards, buttons, fields, chips | none; the `spacing.stroke.default` outline where the control has one | — |
| `elevation.1` raised | the surface that floats over the page without taking it over — the toast (Components → The kit → Toast); a popover or a menu would stand here too | `shadow-1`, the eighth | 12.5 % |
| `elevation.2` anchored | the select list's bottom sheet, and any surface anchored to the glass's edge | `shadow-2`, the light dither | 25 % |
| `elevation.3` floating | the dialog, and any surface that interrupts | `shadow-3`, the dark dither | 75 % |

- **Denser is higher** — the offset nearest black is the one the eye reads as farthest from the page. A dialog stands over a
  sheet (a confirmation can open from inside an open sheet, and nothing but the dialog is reachable while it is up), so it takes
  the heavier offset; a sheet touches the glass on three edges, a dialog floats with four free. The sheet's offset is the light
  dither (`shadow-2`, `kElevation2`) and the dialog's the dark dither (`shadow-3`, `kElevation3`), so the two read as two heights.
- **One distance and one keyline for every level** — `spacing.overlay-offset`, 6 px, and 2 px, which together reach 8 px from the
  box, inside the 10 px a focus ring's container lets out. A distance that grew with the level would thin the lightest dither to a
  column of dots.
- **Direction belongs to the surface** — a floating box's offset falls down and to the right; a surface anchored to the glass's
  edge has one exposed edge, so its offset is its own shape moved from that edge: up from a sheet's top.
- **Where an offset cannot be told from its ground** — level 2 over the light dither is the same pattern as the ground, and the
  eighth over it is 1.16 : 1; the keyline and the outline carry the edge there, and on the glass they read.

### Dither

- **A dither is the only grey a UI element shows.** It is a band, a toggle's, segment's or slider's track, a chip's, card's or
  tonal button's fill, a progress bar's empty part with its step in words, a scroll indicator's track, an overlay's offset, a
  disabled control's face, with no outline and the reason in words. It is the chrome too, the status bar's ground and the footer tiles'
  faces, in the lighter staggered eighth. The two denser patterns read as two distinct greys on the
  V1.0's glass, close to the true greys.
- **Every word and mark on a dither carries the keyline**, across the kit: a `spacing.stroke.hairline` ring of `keyline` (white) round its
  ink, with the ink drawn over it. It goes on a tonal button's, a chip's, a segment's, a choice card's and a keyboard key's words, the tonal icon
  button's glyph, the footer tile's glyph, the status bar's words and glyphs, the banner's words. Over white the keyline is invisible; on a dither it keeps the dots
  off the strokes, so the word reads on both refreshes. A mark on white, on a white disc or on a black fill takes none, and a disabled
  control's words take none: they are the sparse dither already. Two keylined marks stand at least `spacing.sm` apart, so 4 px of grey
  shows between their keylines (the status bar keeps `spacing.step-gap`, 8 px clear). The keyline is the silhouette of the ink that is
  drawn (`ui::AddKeyline`).
- **A shape whose edge meets a dither inside it is a hard edge** — the banner's shape and the white disc in it are one-bit masks, never
  anti-aliased, so no edge pixel blends the dither to white (the glass reads the blend as white: a halo). A dithered tile on white shows
  none, because there the blend falls on white.
- **Words sit only on the light dither and on `chrome`, in black** — 16 : 1 against the light dither's average and 18.4 : 1 against the chrome's; never on the dark dither, where
  white words average 3.5 : 1 and their edges break up. A disabled control's words are the one exception: a sparser
  dither than their ground, the sparse patterns of Colors → The four levels, lighter than the face they stand on.
- **Fills are opaque** — a translucent fill blends to other greys and draws solid; a rounded fill's edge pixels draw
  black or white, a one-bit edge.

## Shapes

### Strokes

- **Nothing thinner than `spacing.stroke.hairline`, 2 px** — a one-pixel line breaks up and ghosts on e-paper.
- **`spacing.stroke.default`, 3 px, outlines controls; `spacing.stroke.focus` and `spacing.stroke.strong`, 4 px, the
  focus ring, overlays, a chosen chip's edge and a choice mark's; `spacing.stroke.edit`, 6 px, the ring of a control open
  for editing — the one exception to the focus ring's `spacing.stroke.focus`.**

### Corners

- **Small and few** — `rounded.sm` for stickies and tags, `rounded.md` for an inset item and a checkbox,
  `rounded.lg` for buttons, chips, rows, cards, a text view's ring and a range slider's track (the deck's one base
  radius). The `rounded.xl` radius is for a segment's and `rounded.2xl` for a bottom sheet's top corners. The `rounded.full` radius is for toggles, progress pieces, a radio and its mark, pagination and a count badge, a pill.
  A chip is a rounded box, never a pill: a badge is a figure, not a chip.
- **A nested corner is the outer radius less the gap between them**, never the same radius twice: a slider's fill is
  `rounded.md` inside its track's `rounded.lg` and 4 px of track, a segment's item `rounded.md` inside its track's
  `rounded.xl` and 8 px of track, an icon button inside a field the field's radius less its inset — a text input's
  `rounded.xl`, 16, less the 16 px between button and edge is 0, so the button is square and its ring's outer radius
  `rounded.md` shares the frame's corner centre. A child inset by the parent's radius or more is square.
- **A ring's corner is the control's radius plus the gap out to it** — its offset and its stroke — so the ring shares
  the control's corner centre: its outer corner is 20 round a `rounded.lg` control and its inner edge 16, and round a
  square control its outer corner is 8.

## Motion

### Nothing animates

- **Every motion token is a step** — `steps(1, start)`, no duration: a change is the next frame. No slide, fade, scale,
  spinner, blinking cursor or marquee; e-paper cannot show them, and trying costs refreshes.
- **The refresh is the motion.** A touch's pressed look, and then its result, are a partial refresh each — the pressed frame counts toward
  the twenty like any partial (Press). Every change on either board is one whole partial, or a full: a selection, a ring
  move, a typed character (the person's choice, 2027-01-01: no ghost between pages on the V1.0;
  STICKY_EPAPER_WAVEFORMS §3.5). A change of screen is one too, with no pass through white (the person's choice,
  2026-12-23). A full refresh — the whole glass flashing — is
  kept for these. They are the first frame after waking and the update after twenty partial refreshes. They are also
  closing a full-glass overlay (the keyboard), locking and
  unlocking (both ways, as the earlier firmware locked), and the footer's Home pressed on Home (a manual clear, the
  person's answer). Going to sleep is no full refresh. The sleep mark is drawn by one partial refresh, the size of the
  mark, as the panel sleeps (the person, 2026-12-23: "Quick update"). The first frame after waking is the full
  refresh that takes the mark away. A bottom sheet or a
  dialog is part of the page it stands on, and opens and closes on a partial refresh; it leaves no ghost on the
  glass. While the keyboard is open only the presses that type, and a page switch, count toward the twenty — the ring moving
  between rows and keys does not, but after sixty of those a full refresh is drawn.
- **Grey on screens that take input is a dither** — the true greys of a greyscale full refresh are for images on a
  still screen, and collapse to black or white at the next partial refresh (Colors → The four levels).
- **A refresh that must wait, waits** — it is never dropped, and it shows the latest state when it runs.

### Press

- **The buzzer answers first** — a short tick within 100 ms of every press, before the glass can change; a
  press with no tick reads as missed.
- **A touch is answered twice** — the tick within 100 ms, then the control's pressed look in the next frame (P-fill or P-edge, Components →
  States → Pressed), and the result when the finger lifts: the pressed frame is drawn first, and the press acts once it has landed, on
  both boards. An ignored press — a disabled control, a locked screen, the footer's tile of the screen the person is
  on — gets the tick alone, and no pressed look. A pressed look is for a touch only: OK never draws it, nor a hold of
  OK. No key of the keyboard, no list view's, select sheet's or Wi-Fi network's row, and not the mic status is
  pressed-looked; the keyboard's footer buttons and its field's button are, like any button (Components → States →
  Pressed). A finger that slides off cancels the press at the lift, and the look is undrawn by a second partial. Only
  a hold in progress — the AI button recording — is drawn while it lasts.
- **The pressed frame is a partial, and it costs time.** It counts toward the twenty (a tap that acts is two partials, on a V1.0 as on a V2.0,
  so a full refresh comes after ten such taps, not twenty). The lift waits for the frame to land, so a tap
  that acts is about 425 ms (V1.0) or 290 ms (V2.0) slower than without it, none past a press of half a second. Both figures are a 100 ms tap
  in the host's event-order test against the Keep-waveform partial of STICKY_EPAPER_WAVEFORMS §4.2 (515 ms on a V1.0, 381 ms on a V2.0), so
  the V2.0's is measured on the host's order and not yet on the glass. It is the price of a tell that a tap registered, which the person accepted.
- **Every press ticks, even during a refresh.** UP and DOWN move focus to the latest place; an OK pressed before the
  frame lands waits and acts where the presses before it left focus, and a second OK in that time ticks but is
  ignored. On touch, a double tap during a refresh is two taps. A press or touch made while a hands-free
  recording's save sheet closes itself also ticks and is ignored (Exceptions → The hands-free save sheet saves as Note). So does an OK or a
  touch begun before the frame that ends a scan is whole, on any control: it is meant for "Stop", which is gone (Focus and input).
- **A held UP or DOWN steps at the glass's pace** — after `motion.key-repeat-delay`, then every
  `motion.key-repeat-period`, each step drawn before the next, and each with its tick (Focus and input).

### Waits and things that update on their own

- **A wait shows nothing for its first second** (`motion.wait-indicator`), then still words of what is happening.
- **Nothing updates on its own faster than every 5 s** (`motion.self-update`) — a recording's timer, a wait's progress
  — and the clock once a minute (`motion.clock-tick`), except a masked field's last character, which hides itself after
  `motion.password-reveal`, once per character (Exceptions → A password's last character).
- **A covered screen stops updating itself** — while a sheet, a dialog or the keyboard stands over it, its own updates wait,
  and when it is uncovered it reads again at once.
- **Three things leave on a timer, and nothing else:**
  - A toast's outcome leaves `motion.toast-dwell` after it shows, or sooner at the next button or touch (Components → The kit → Toast;
    Exceptions → The toast's outcome leaves by itself).
  - A masked field's last typed character hides after `motion.password-reveal` (Exceptions → A password's last character).
  - A hands-free recording's save sheet closes and saves the clip as a Note `motion.save-dwell` after it shows, or after the last press or
    touch (Exceptions → The hands-free save sheet saves as Note).

  Every other message stays until the next change of screen or its caller retracts it: the status line, a toast's wait, a dialog, a held
  recording's save sheet.

### Sound

- **Nine words, in the 8-bit style of a game's pulse voices, and nothing else sounds** — `sound.tick`, `sound.at-end`,
  `sound.error`, `sound.success`, `sound.complete`, `sound.recording-start`, `sound.recording-stop`, `sound.lock` and
  `sound.unlock`. A new event takes one of them before it gets a sound of its own.
- **Every sound is short and in the buzzer's band** — a tick at most `sound.tick-max`, any other at most `sound.max`,
  every pitch from `sound.band-low` to `sound.band-high`.
- **The tick answers every press first** (Press). A press whose step can go no further — a page turned past the last
  or the first, a slider stepped past its end — then sounds `sound.at-end`, which cuts the tick: a key's at-end follows
  its tick within one read of the buttons, a swipe's at the lift.
- **An outcome sounds as its words are set** — `sound.success` only once the action has succeeded, `sound.error` when it
  failed, never for a request merely sent; the sound comes as the words are set, so on e-ink it leads them by the
  refresh that draws them. One outcome waits: a recording thrown away as it stops (below). A destructive action
  confirmed has the press's tick alone. News the status line says with no
  press sounds `sound.success` or `sound.error` by its kind, as its words are drawn, and the status line's info is silent (the toast's info kind sounds `sound.success`: Components → The kit → Toast); the status line has no
  sound of its own.
- **Mark complete sounds `sound.complete`** — a celebration, played once when the model takes the change, in Follow-ups
  or To-dos, on a row of any kind (the person, 2026-12-31: "we should play a celebration cue", "Go with B"). On To-dos
  it is the sound of the "Marked complete" toast, in place of `sound.success`. Follow-ups tells no toast, and the sound
  comes with the tick and the struck line. Mark incomplete has no celebration: `sound.success` with To-dos' "Marked
  incomplete", and no sound on Follow-ups. A refusal sounds `sound.error`.
- **A recording opens on `sound.recording-start` and closes on `sound.recording-stop`**; the start sound plays just
  after the recorder starts. The clip drops its first 200 ms, counted from the recorder's start, so the last 35 ms or
  so of the 235 ms sound can be in it, and a little more by as long as the sound starts later. A recording that fails
  closes on `sound.error`. A recording thrown away as it stops — a hands-free clip too short to keep, or any clip whose
  save sheet has no place — draws its "Recording discarded" toast at once. That toast's `sound.success` waits until
  `sound.recording-stop` has played, its 235 ms and a 15 ms margin, 250 ms, so the stop sound is heard (the person,
  2026-12-29: "For the stop sound let's delay the toast sound"). It is the one outcome whose sound comes after its
  words are set.
- **The lock sounds `sound.lock` and the unlock `sound.unlock`** — the second OK of the double press, which they answer in place of
  a second tick as `sound.at-end` answers a step's: a fall for the lock, the same pair rising for the unlock, 105 ms, the earlier firmware's two
  sounds two octaves up into the buzzer's band (the person's B, 2026-12-24).

## Voice & Content Strategy

### Voice

- **Calm, plain and warm.** Short sentences, everyday words, no exclamation marks, no jargon — the glass is read in
  passing.
- **Sentence case** everywhere: titles, buttons, hints, tags.

### Two languages

- **English and Simplified Chinese, both from one table** — every word on the glass and the setup page is
  `components/language/strings.json`'s, written in both ([APP_ARCHITECTURE §13](docs/APP_ARCHITECTURE.md#13-language)).
- **Some names stay English in Chinese** — FolloUp, Gemini, Wi-Fi, UTC, SD, AI, API, IP, GB, MB, KB and the keys' names.
  Each language is named in its own words, "English" and "中文".
- **The Chinese ellipsis on the glass is "⋯" (U+22EF)**, centred on the line (the person, 2027-01-01: "Centred"). The
  setup page keeps "…", left to the phone's Chinese font to centre; that is not seen on a phone.
- **Logic never reads a word** — a recording's kind is kept as data and worded when it is drawn.

### Words FolloUp uses

- **Idea, To-do, Note** — the three kinds of capture; **Follow-up** — one kept in view; **Sticky** — a follow-up shown
  as a card; **Vibe check** — deciding whether an idea is still worth keeping; **Summary** — Gemini's short version.
- **Record**, never "capture" or "dictate", on a button.
- **Mic** — the switch that lets the Sticky record and listen, never "Microphone", "Mute", "Audio" or "Sound"; in a
  sentence, "Mic is off". **Wake word** — the phrase that starts a recording without a hand, never "Hotword" or "Voice
  trigger"; **Voice** is Settings' section for the two. **"Hey Sticky"** — the phrase, with no quotes on the glass.
- **Forget** — leave a Wi-Fi network and remove its saved password, never "Remove", "Delete" or "Unsave"; **Disconnect**
  leaves it and keeps the password.
- **Sync** — ask the network for the time, never "Update" or "Refresh". **Save** on Time keeps the time set by hand.
  It holds until Sync (the person, 2026-12-25, `time_sync_mock1.png`).
- **A signal in words** is Strong, Fair, Weak or Very weak, never "None" beside "Connected"; a network's facts are
  named Network, Status, Signal, IP address and Subnet mask.
- **Archive** — move older recordings out of the lists, still on the SD card, never "Delete", "Remove", "Clear",
  "Hide" or "Clean up" (the person, 2026-12-30, "Keep them as drawn").
- **Scan files** — read the SD card again so the lists match it, never "Re-index", "Sync", "Refresh", "Import" or
  "Restore"; while it runs the same button reads **Stop**.

### Labels and states

- **A button names what happens in one word** — "Save", "Keep", "Discard", "Record" — never "OK" or "Submit" on its
  own; OK is the key's name. A second word only where one would be unclear. Never restate the title or the object it
  names: under "Delete this note?" the button is "Delete". The icon button's closed set names it by its glyph alone
  (DESIGN → Exceptions).
- **A dialog whose title names the action and whose message asks the question confirms with "Ok"** — the title and
  the message already say what Ok does, and Ok answers the question. The power-off dialog is "Shut down device?" over
  "Your device will power off. Do you want to continue?", with Cancel and Ok, the ring opening on Cancel. Where the
  title or the message leaves the action unnamed, the button names it. Ok is a half-width action like any dialog's,
  and its name for a tool stays the action it takes. The person's word, 2026-12-23: '"Ok" this is still a clear word,
  the title of the modal already tells the user it's Shut down process the description is a question the user clicks
  OK to confirm the action.'
- **A button's words fit it on one line** — at `label`'s 18 px a character, a full-width button holds 22, a half
  button 10 and a third 6 (19 and 7 beside a glyph, and a third none); a longer name is shortened, never cut off or
  wrapped.
- **An empty screen says what is empty, and never how to fill it** — "No follow-ups yet", or why: "No to-dos yet" — a
  key or a gesture is taught in Welcome alone (Accessibility)
- **An error says what happened and what to do next** — "Couldn't reach Wi-Fi. Check the network in Settings."
- **A wait says what is happening** — "Transcribing…", never "Loading".
- **An ellipsis is the one character "…", never three full stops** — the fonts hold U+2026, and every word the firmware writes
  uses it ("Connecting…"), but for the Chinese glass's "⋯" (Two languages). The one place three full stops stand is a word LVGL cuts to fit its line
  (`LV_LABEL_LONG_MODE_DOTS`): LVGL writes the dots itself, a full stop each, and offers no way to choose the character.

### Dates, times and numbers

- **"Today, 8:12", "Yesterday", then "Mon 17 Nov"**; the clock in the person's 12- or 24-hour setting; a percentage
  with no space before `%`.
- **In Chinese the 12-hour clock puts the part of day first, "下午2:34"** (the person, 2027-01-01: "12-hour, 下午2:34"),
  and a date runs year, month, day: "2026年11月29日", "11月28日 周六". Home's date line stands the date before the
  weekday. Time's wheels stand in the same order: AM/PM, hour, minute, then year, month, day.

## Components

### The kit

**The kit is the product's one set of controls.** Every control a screen shows is built by `components/widgets`.
`components/ui` holds the theme and the regions — the status bar, labels and dividers — and never a control. A control
a second screen needs moves into the kit in the same change, and every caller takes it from there. Nothing builds a
second version of a kit control. Every control the kit offers has its specimen on the kit page, or on the screen it
serves, reached and used by the keys and by touch.

- **Layout pieces** (`components/widgets/include/widgets/layout.h`, `ui::NewRule`) — what every screen is laid out from, built once, from the
  approved screens as they stand, so the screens and the kit page cannot drift apart. Nothing in `components/folloup` or the kit page
  writes a margin, a gap, a rule, a surface or a title's place of its own: the layout check's G7 flags `pad_*`, `margin_*`,
  `bg_color`, `border_*`, `radius`, `text_align`, `lv_obj_set_flex_flow` and an `lv_obj_create` object placed by `lv_obj_set_pos` there.
  It also flags a number handed to `SpaceAbove`, `SpaceBelow` or a `MakeStack` top, bottom or gap where a spacing token
  belongs. A line that keeps one says `kit-exception` and why. The pieces:
  - **Rule** (`ui::NewRule`) — `spacing.stroke.hairline` high, the parent's width unless the screen sets one, in three looks.
    The `Divider` look is the solid rule between rows and under the status line. The `Dither` look is the light dither
    between a menu list's rows and between Settings' paired toggle rows (Exceptions → The dithered row divider). The `Ink`
    look, `text-primary`, is the short rule `spacing.lg` wide between Home's weekday and its day. A rule is drawn and never pressed: it takes no touch, so a tap on its pixel goes to the control under it.
  - **Stack** (`widgets::MakeStack`) — a column or a row of flex children with a side margin, `spacing.port` (`kPort`, the earlier firmware's:
    Exceptions → The port's side margin) or `spacing.edge` (`kEdge`: Welcome, the kit page), a top and a bottom, a gap, filling its parent or not, letting the rings of its stops
    out or not; a row may wrap, its lines the same gap apart. **Plain** and **Placed** (`MakePlain`, `MakePlaced`) are the bare container and the one placed
    by hand at an x and a y. **Room** (`SpaceAbove`, `SpaceBelow`) is the margin a child keeps on top of the stack's gap, where a name stands nearer what it names or a
    group is set off from the one before it. The glass's own measures — a column's x and width by its side margin (`ColumnX`, `ColumnW`), the footer's tiles (`FooterTilesTop`)
    and a button anchored `spacing.xl` over them (`AnchoredButtonY`) — stand there too, and a screen takes each from the kit, never a copy of its own.
    The kit page's specimen frame (`MakeSpecimenFrame`) is the page's own way to name and ring a widget, no screen's.
  - **Page title** (`widgets::MakePageTitle`, with `TitleSpot`) — the `headline` at one of the three spots (Layout → Regions).
  - **Card surface** (`widgets::MakeCardSurface`) — white, `rounded.2xl`, its edge the light dither at `spacing.stroke.hairline` (Exceptions → The Sticky's card):
    the Sticky's card and Vibe check's.
  - **Empty block** (`widgets::MakeEmptyBlock`, `SetEmptyBlockWords`) — a mark over one wrapped, centred line that says why, the pair centred in
    the view's own box, `spacing.step-gap` apart; no control. Summary's and Details' star, Wi-Fi's glyph.
  - **The frames gate** — the screen audit hashes every frame it draws (Home, every route, the Sticky, Record, the save sheet and the
    power-off dialog; the kit's dialog, keyboard and select sheet; the status line; each page of the kit page) and holds it against
    `tests/host/approved_frames.sha`, the frames the person approved. The audit fails on a frame that differs, one new or one gone. It fails too
    on a record that is missing or empty, or has a line that is no frame or is doubled. A change meant to move a frame goes through the draft
    and the built screen first. Then the run's `build/host/audit/approved_frames.proposed` replaces the record, and the commit says which views
    moved and the person's yes.
  - **On the kit page** — the section "Layout pieces" shows the rule in its three looks, the card surface and the empty block, each a
    specimen with its name over it.
- **Status bar, title bar, status band, footer** — the regions; the status band only where a screen gets news (DESIGN → Layout → Regions).
  The status bar's words are `caption-strong`, the title bar's title `label`, the band's news `caption`.
- **Status bar** (`status-bar`) — the device's own state on `chrome`. The clock and the percentage are in `caption-strong` (26 px, bold), the clock `spacing.md` from the left. From the right, `spacing.md` in,
  stand the percentage, then the battery, the Wi-Fi glyph, the Gemini star while it is ready and, left of them all, the power mark or the sleep mark, each placed by its ink `spacing.step-gap` from
  the next, every word and glyph on the keyline. The star and the Wi-Fi glyph are `spacing.status-glyph` of art; the battery is the earlier
  firmware's 44 px art 1:1, 42 × 22 (41 × 22 charging), as tall as the Wi-Fi beside it. Each is centred on the bar's height and placed by
  its own ink. So the right group is `spacing.step-gap`, 12 px, ink to ink in every state, a charging glyph's one narrower column included
  (held by a host test). It is no stop and takes no press. An unknown battery is the empty glyph and "--%", and Wi-Fi connecting is "not connected": there is no art for either. While the clock is not set it reads "--:--", and its accessible name, kept for a tool and never drawn, is "Time not set" (`StatusBarClockName`).
  - **The power mark** shows only once Ok is chosen on the power-off dialog (`DeviceStatus.powering_off`). The refresh that closes
    the dialog draws it, so the last frame the glass keeps says the device is off (Principles: a screen stays true with no power). On
    USB, which keeps the board powered, the board sleeps until a key, with the same frame on the glass. It is the earlier firmware's
    power glyph, 24 × 26 by the one cut rule, 4 px strokes, centred by its ink on the bar's height, black on the keyline, and no new token.
  - **The sleep mark** shows while the Sticky sleeps (`DeviceStatus.asleep`), in the power mark's place: left of the star while Gemini is ready, left of the Wi-Fi glyph when it is not,
    `spacing.step-gap` ink to ink from it. The refresh that draws it as the panel sleeps (a partial: Motion) leaves it on the glass, so the frame the glass keeps says the device is asleep (Principles:
    a screen stays true with no power), and it stays through both stages of sleep; the full refresh on waking takes it away (Motion). It never shows with the power mark, and if both are set the power
    mark wins. It is the earlier firmware's sleep glyph, a leaf, 24 × 24 at a 34 px art box of its own (Icons), 4 px walls, centred by its ink on the bar's height, black on the keyline (the person's B, 2026-12-23), no stop, no press, no sound, and no new token.
  - **The lock screen's row** is the bar's right group alone, on the glass's white: no `chrome` band and no clock, since the lock screen says the time itself, the star, the Wi-Fi glyph, the battery and the percentage at the bar's places and height, and the sleep mark at its left while asleep. It is the same bar, set with every bar and redrawn only when a glyph or the percentage changed, so the minute's tick leaves it alone.
- **Lock screen** (`lock-clock`) — a full-glass overlay shown by OK pressed twice (Focus and input) and closed by the same, drawn full both ways.
  - **The figures:** the hour over the minute in `scale-160-bold`, 12-hour and two digits, the font boxes (106 px each) `spacing.xs` apart; then `spacing.2xl` under the minute's font box the weekday in `label`, and one line box (36) under it the date in `label` and `text-secondary`. The date draws black, since every product refresh is one bit ([STICKY_EPAPER_WAVEFORMS §3.7](docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)).
  - **The block:** the hour's box to the date's line box, is centred on the glass, and each line is centred by its ink.
  - **Clock not set:** "--" over "--" and no weekday or date.
  - **What it has:** no stop, no control and no instruction.
  - **The minute's tick** redraws the figures that changed, in the one partial refresh the bars take.
- **Global footer** (`footer`) — Layout → Regions' footer, one table for every screen: the mic glyph in a `spacing.target` box `spacing.md`
  from the left, centred by its ink, and five `nav-tile`s `spacing.sm` apart ending `spacing.md` from the right, at fixed places, so
  the drawing order never moves one. A `nav-tile` is an icon button on `chrome`: a `spacing.target` square, `rounded.lg`, with a black
  glyph carrying the keyline and no edge. Its face has no 3 : 1 boundary against the page, which the glyph, the ring and the five at fixed places carry
  (Exceptions → The global footer's tiles); disabled it takes the kit's disabled face, though no tile is ever disabled. Its walk is the screen's own controls, then Settings, Wi-Fi, Time, Sticky, Home, wrapping. Settings,
  Wi-Fi and Time replace what is above Home, so they never stack; Home pops to Home; Sticky opens its overlay over any screen.
- **Count badge** (`count-badge`) — a count on a row. It is a `badge` (black) pill, `rounded.full`, `spacing.xl` high and the digits' advance and
  `spacing.sm` either side wide, `spacing.2xl` (48) at least, so a single digit is a pill as wide as two, never a circle (48 for one and two digits, 64 for three). Its white digits are in `caption` (26 px), centred by their ink, not their line box, to the half
  pixel the grid allows. A digit is 13 × 18 px of ink. The ink stands 7 px from the top and the bottom for every count (3, 12, 5, 99, 128). It stands
  left and right within a pixel of each other, the odd pixel on the left (18 and 17 px for a lone digit, 10 and 9 for the others), at rest and focused alike. The pill's caps leave the ink's
  box corners well inside the arc. On a focused menu row it
  inverts: a white pill, the box less a 2 px border in its own black (radius 14, concentric with the box's 16), with black digits (Exceptions → The menu row's focus fill).
  A figure and never a state; it is no stop (Exceptions → The count badge).
- **Menu list** — a column of compact rows, each a destination: `spacing.list-row-compact` high, `rounded.lg`, its title in `headline`, one
  line, `spacing.step-gap` apart (the earlier firmware's 72 px pitch). The column pads `spacing.xs` a side, so on Home's 448 px each row, its
  fill, ring and pressed fill, is 440 wide; the row pads `spacing.step-gap` inside, so its words stand where they stood and the badge ends 12 in.
  A move of the ring then repaints under 15 % of the glass, the most a bench scan preset draws by scans, with little to spare: the worst of the four row moves repaints 56,840 px,
  14.80 % of the glass, 760 px under the cap of 57,600. The screen audit (`tests/host/screen_audit_lvgl_test.cpp`, its ring-move check)
  measures the first move on each view; it holds Home's, Follow-ups to Summaries, at 56,787 px (14.79 %) and fails a first move over the cap.
  The first row stands `spacing.md` under the tracker or the banner. A `row-divider` (the light dither, `spacing.stroke.hairline`)
  stands in the middle of each gap, `spacing.xs` in from either side, painted under the rows so a ring always covers it (Exceptions → The
  dithered row divider). A row with a count carries a count badge at its right end. A focused row is black: `surface-chosen` under
  `text-on-fill` words, `rounded.lg`, with the focus ring kept round it — the one list whose focus is a fill (Exceptions → The menu row's
  focus fill). A row whose screen is not built yet is a stop that ticks and opens nothing.
- **Banner** (`banner`) — one thing said in words, not a control: a one-bit `band` shape `spacing.banner` high, a semicircle at the left
  and `rounded.md` corners at the right. A white disc `spacing.banner-disc` across, `spacing.sm` in from the end, holds the task-start
  glyph (44 px of art, drawn 1:1). Its words stand in `caption` `spacing.md` after the disc, wrapped and centred on the banner's height, with
  the keyline. Its words box is 358 px, 22 characters of `caption` a line, and the words are two lines at most, never three: copy is
  written to 22 characters a line (the person, on mock 6). The edge is a hard edge (Elevation & Depth → Dither).
- **The primary action is the black action button; a secondary or supporting one is the outline.** The eye reads a
  screen, or any window or container with a border, as a Z, so its information ends on the primary action. It stands
  last, at the right of a pair or the end of a footer, with Cancel, Back or Deny before it. The person, 2026-11-28: "a
  primary action or CTA should always be the black primary button while a secondary or supporting action is the outline
  … the Z pattern always flow information to end with the primary action". A screen's one call to action stands alone
  in black; a lone way out — Cancel, Dismiss, Back — is the outline.
- **A screen holds two boxed buttons at most** (the person, 2026-11-27: "there should never be 3 buttons on screen"). A
  third option is the ghost button, a link with no box, or a chip in the content's body under the words it acts on. It
  is never a third boxed button beside the two or over them. A boxed button is the action, outline or tonal button with
  words; the keyboard's keys, chips, rows and the icon buttons inside a field or a row are not. Settings, with Scan files
  and Archive recordings, is the one screen with a third and a fourth (Exceptions → Settings' third boxed button).
- **Button** — the action button (black, one per screen, `button-action`), the outline button (`button-outline`), the
  tonal button (the light dither, black words, `button-tonal`), never a screen's second
  action, and the ghost button (words alone, `button-ghost`), which reads as a link. A compact button is any of them as
  wide as its words. The ghost's link form is a link in `caption` words, as the carousel's Skip is, until a screen needs a larger one. Its box is as big as its
  words, with no padding and no reserved edge, and takes `rounded.md`. Its focus ring is round the words. Its hit area is padded out
  to `spacing.target` on every side, as the icon button's is. The standard
  one is `spacing.button-width` wide, `rounded.lg`, with a `spacing.stroke.default` edge reserved on every variant so
  none changes size. Its padding is `spacing.md` either side, inside the edge, in any button of a set width, and
  `spacing.lg` in a compact one. The words are centred and are never clipped: a half button's ten characters (180 px) are
  wider than the 170 px its padding leaves, so they sit over the padding, 11 px from the edge, and a third's six (108 px)
  over 95 px, 9 or 10 px from it. A destructive action is the action button: its words and its dialog carry the danger, never a
  colour. A button may have a glyph before its words: `spacing.icon` of art, its ink then `spacing.md` of white from the
  first letter, the glyph and the words centred as one group in the words' colour. A half button holds 7
  characters beside one: beside the widest, Retry's 32 px, 32 + 16 + 7 × 18 = 174 px sit 2 px into the padding each
  side, unclipped, as longer words do. A full-width button holds 19. A footer third holds
  none, so it takes the word alone or an icon button. The glyphs beside words are Record (the microphone), Play, Back
  (the arrow), Save (the check) and Retry (the refresh); one glyph means one thing everywhere. The icon button is a
  square of `spacing.target` with a glyph and no words, in the button's four variants; the tonal one's glyph carries the keyline
  (Elevation & Depth → Dither). The toggle icon button is a
  tonal tile that goes black when on, its glyph the current state. Both are in the closed set of DESIGN → Exceptions. A
  toggle icon row says the state in words beside the tile, as a toggle row does. A button's pressed look is
  Components → States → Pressed: for a touch only, never for OK.
- **Toggle** — a pill track `spacing.toggle-width` by `spacing.toggle-height` with a pill thumb
  `spacing.toggle-thumb-width` wide inset `spacing.xs`: off is the light dither with a black thumb left, on a black
  track with a white thumb right. Its state also in words beside it. A toggle row is its name, the state in `body` words and
  the toggle at the content's right edge, and the whole row toggles. A disabled row shows its reason in words under the name,
  `spacing.xs` below it, and grows to hold it (a line of `caption` is 32 px, so one line makes the row 72 px high and two
  lines 104 px), `spacing.target` high at the least.
  - **Settings' Voice section** — Mic and Wake word, under Network. Mic off keeps every recording off and slashes the
    footer's mic; Wake word is then disabled, showing its remembered On or Off dimmed with "Mic is off" under its name, and
    the keys skip it.
- **Checkbox row, radio button row** — the toggle's look as a square or a disc, `spacing.check-size` across (44 px, where the
  toggle's track is 32 high; a column of toggles and boxes shares one right edge): a checkbox `rounded.md`, a radio
  `rounded.full`. Off is the light dither inside a `spacing.stroke.default` outline — the one place it parts from the
  toggle, whose black thumb is the part that identifies it: a dither alone is 1.3 : 1 on the white glass and could not be
  found. On is black with a white mark in `thumb-on` — the check of the glyph set, or a dot of `spacing.check-dot`, small
  enough to read as chosen (a larger white dot in a black disc reads as an empty ring). The ring is round the control
  alone, not the row. A row is its name in `label`, left, growing and wrapping to 20 characters a line, never cut. The
  control stands at the content's right edge, `spacing.lg` after the name, centred in a row `spacing.target` high at
  least. A row has **no state words**: a check and a dot are shapes, so the state is never a grey alone. The whole row
  acts: a tap anywhere on it, or OK on the control, flips a checkbox, or chooses a radio and clears the other rows of
  its group — a group is rows sharing one parent, `spacing.target` apart, its name in `caption` over it; a radio never
  unchooses itself. A disabled row shows its reason as a toggle row does. A choice that is one setting among settings,
  or a short list beside toggle rows, is a checkbox row or a radio button row; a question that is the screen's one
  task is a radio row; an answer that needs a detail line is a choice card.
- **Value row, detail row, section heading** — a setting's name left and its value right in `text-secondary`. Its words stand
  `spacing.md` in from the row's outer edge, and a value row reserves its `spacing.stroke.default` edge inside that. A value
  that does not fit ends in LVGL's dots (three full stops, the one place they stand; Voice & Content) when its full words are
  one press away. A value row's value is in `body`. A fact's name in `caption` over its value is never focused. Both wrap to 25
  and 22 characters a line and are never cut, since nothing is one press away.
  A section heading is a group's name in `caption` above its group. `spacing.section` of room stands over it, which sets it off
  from the content before. The first heading on a page keeps `spacing.lg` under the page's top padding. A group's name under a
  heading stands `spacing.group` under it and over the group before it. Its radio button rows stand `spacing.item` apart.
- **A row's content is centred on its height** — one line or more: a toggle, checkbox, radio, value, home, network or list-view
  row, a choice card, a dropdown field and a select sheet's option all keep their words and controls on the row's
  vertical axis, and a row that grows with its words grows about its centre. A host test holds it ([row_centring_lvgl_test.cpp](tests/host/row_centring_lvgl_test.cpp)).
- **List row** — a title and a supporting line in `spacing.list-row-height`, 80 px, `rounded.lg`: `spacing.sm` above
  and below, `spacing.md` either side, `spacing.md` from the next row and no rule between; a one-line row is
  `spacing.target`, 64 px. The ring and the gap separate rows.
- **Timeline** (`timeline-row`, `timeline-rail`) — one list of recordings grouped by day, newest first, under a screen's title (Follow-ups): a day's
  header, a rail down its rows, and its rows. It is walked recording by recording across every day and turned by page, as a list view is: the
  focus leaving the last row on the glass turns the page and the next page's first row takes the ring; a swipe up or down turns one. A day that
  runs onto the next page is headed again with its header and "continued" beside it, and the rail stands on every day but the timeline's last. A
  page holds the whole rows that fit the 530 px window under the title — four at 26 px — and the band is cut to its last row, so the next
  page's first never shows. Day headers, the rail and the counter are no stops.
  - **A row** is `rounded.md` and 81 px high — `spacing.sm` to the ink on every side: the record line, `spacing.xs`, one line of words — and 414 wide,
    its ring 8 px clear of the rail. Rows are `spacing.step-gap` apart. It carries the checkbox's mark at `spacing.lg` (Checkbox mark, below),
    then the record line, then one line of the transcript cut with LVGL's three full stops; "Transcribing…" or "No transcript" stands in its place.
    **A ticked row's transcript is struck through** (`timeline-strike`): a black line `spacing.stroke.default` thick on the middle of the font's
    x-height, from the words' left edge to the end of their ink, the full stops included. The time, the length, the pin and the tag are not struck,
    nor are "Transcribing…" and "No transcript", which are not the person's words. The words' cut and place are as on an open row.
    The row has no pressed look: a vertical drag that starts on it is the page's swipe. A tap on it is OK on it. It opens the actions sheet.
    **Notes' row has no box:** the record line and the words stand at the row's `spacing.sm` inset, where the box stood, and the line is that much wider. To-dos' rows have the box: ticked when the to-do is done.
  - **The record line** is `spacing.xl` high, on `caption`. It holds a glyph for what the recording holds (a transcript or audio only), the time,
    a 4 px dot, its length, the pin every follow-up carries and a tag for its kind. The glyph and the pin are centred by their body on the digits. On a row the pin
    stands by its ink `spacing.xs` before the tag, since the line has no room to spare ("10:42 AM · 10 s" and "To-do" leave 5 px); on the Sticky
    card, whose line is wider, the pin has a 32 px box of its own. The two approved drafts also round the half pixel the tag's words leave over opposite ways —
    left on a row and on a day's header, right on the card (`TagRound`) — so a tag's words stand a pixel apart between the two. A recording is 10 s at most, so a length is "1 s" to "10 s".
  - **The counter** is a band `spacing.xl` high across the rows, `spacing.step-gap` under the page, in the light dither with a `keyline` rule on top.
    Its words are `caption` with the keyline, `spacing.step-gap` in, black on the dither at 21 : 1 at the stroke.
    "3 of 12" counts the recording the focus is on, or the page's first, out of every recording, completed ones included.
  - **Empty** is the empty state, no header, no rail and no counter; **no card** is the same with the slashed mic.
- **Tag** (`tag`) — a recording's kind (To-do, Idea, Note) at the right of its line, and a day's name above its rows: a black box `surface-chosen`,
  `rounded.sm`, `spacing.xl` high, as wide as its words and `spacing.sm` either side, its words in `caption` and `text-on-fill` centred by their
  ink. It says one thing and is no stop and takes no press. It is the black label the chosen inversion makes, drawn as a tag; it never means chosen.
- **Checkbox mark** (`check-mark`) — the checkbox's look at `spacing.lg`, `rounded.sm`, that tells a state and takes no input: off is the light dither
  inside a `spacing.stroke.default` outline, on is black with a white 16 × 12 check, 4 px clear left and right and 6 above and below. It has no ring,
  no stop and no hit area; a completed follow-up's is on, and the row keeps its place and is never greyed, its transcript struck through (Timeline,
  above). The way to change it is the row's own action (Mark complete, Mark incomplete).
- **Empty state** — one mark and one line of words in `caption`, `spacing.step-gap` apart, centred in the room a list or a card leaves: what is
  empty, said as what is true — "No follow-ups yet", "No SD card" — and never how to fill it (Accessibility). It is no control. The follow-up
  pages' mark is the pin at a 64 px art box (Exceptions → The empty-state pin).
- **Actions sheet** — the select sheet for the actions a row offers, with no field under it and no option chosen.
  - The row's name is its title ("Today, 9:15 AM"). Each action is an option in `label`, with no check and no inversion. Cancel stands alone in the foot.
  - A follow-up's actions are Open, Mark complete (Mark incomplete on a completed one) and Delete. Delete asks first, in a dialog that opens on Cancel.
    Mark complete sounds `sound.complete` with the tick, and Mark incomplete is silent there (Motion → Sound).
  - A note's actions are Open, Follow up (Remove follow-up on one that is a follow-up), Make it a to-do and Delete (Components → Notes).
  - A to-do's actions are Open, Follow up (Remove follow-up), Mark complete (Mark incomplete on a done one) and Delete (Components → To-dos).
  - It opens with focus on the first option. On close, focus goes back to the row, ringed if the row had a ring.
- **Chip, segment** — a chip is a rounded box `rounded.lg` as wide as its words, on the light dither, chosen with a
  black edge of `spacing.stroke.strong` and the fill unchanged. It is the deck's chip, never a pill. A segment is up to
  four choices on one light-dither track `spacing.target` high, with `spacing.sm` round the items and between them. Its
  chosen item is a black pill behind its white word. Every item is a focus stop. A segment is for tabs only, the views
  of one screen, as Summary's Notes and To-dos. A setting's choice is a dropdown, with two options as with fifteen.
- **Sticky** (`sticky`) — one follow-up at a time as a card, an overlay over whichever screen's footer Sticky tile opens it, with its own focus group while it is open.
  - **The card** is a floating surface: `background`, `rounded.2xl`, and an edge in the light dither (`band`) 2 px wide, the one edge drawn in a
    dither (Exceptions → The Sticky's card). It takes elevation 3's offset and keyline.
  - **Its place:** `spacing.md` from the glass's sides, under the status bar (which stays showing), and the same from the glass's foot.
  - **Inside**, `spacing.card-inset` (20) all round, from the top: the day (`caption-strong`) at the left, with the counter ("2 of 5", `caption`)
    at the right from two follow-ups; `spacing.step-gap` under it, the record line; then the words; then the foot.
  - **The words** are a text view of thirteen whole lines of `title`, the lines `spacing.sm` inside it, with 28 px spare over the foot. A lane
    stands inside its right edge when the words run past a page.
  - **Reading:** OK opens the words for reading. UP and DOWN or a swipe turn a page, and the last line of one page is the first of the next.
  - **The foot:** Close at the left (tonal), and Previous (tonal) and Next (the black action) at the right, `spacing.step-gap` apart. Previous
    and Next wrap, from 5 of 5 to 1 of 5. With one follow-up they are absent.
  - **The walk** is the words, Close, Previous, Next. Opening puts the focus on the words, and Close gives it back to the footer's Sticky tile.
  - **None, or no SD card,** is the empty page, the pin and one line, with Close alone.
  - **Behind it:** the page behind is out of the walk and shows no ring, and a touch outside the card is eaten. The card does not time out, and the
    device does not sleep while it is open. A toast raised while it is up is the toast's own.
- **Vibe check** (`vibe-check`) — one idea at a time, a routed screen on the Sticky's template: the status bar, the title in `headline`, the panel, the global footer.
  - **The panel** is the Sticky's card, `spacing.md` in from the glass's sides, `spacing.lg` under the title and ending at the footer, flat on the page: the same `band` edge, 2 px, and
    `rounded.2xl`, with no offset and no keyline (the person, 2026-11-30). It is no stop.
  - **Inside**, `spacing.card-inset` all round, from the top: the date (`caption-strong`) at the left and the counter (`caption`) at the right; `spacing.step-gap` under it, the record
    line; then the words; then the foot. The counter is the number of ideas left, alone: "6", and "1" on the last.
  - **The words** are a text view of nine whole lines of `title`, 408 wide, the lines `spacing.sm` inside it, with 20 px spare under the last line: it ends `spacing.card-inset` over the foot. A page
    is the nine, and the last line of one is the first of the next. OK opens it for reading, UP and DOWN or a swipe turn the page.
    The words that say there is no transcript ("No transcript", "Transcribing…") are the lighter `body`, 30 px regular, a weight under the transcript's `title`, as the approved draw sets
    its "Audio only note" under the transcript; they stand on `body`'s 40 px line, a few lines on the one page. With no Wi-Fi or Gemini the cause stands under "No transcript"
    as a block of its own, in the same type and the words' width, half of `body`'s line, 20 px, below it (Exceptions → Vibe check's half-line gap).
  - **The foot** is `spacing.target` high, `spacing.card-inset` under the words' box and the card's side and bottom padding alike. Delete stands at the left, in a group of its own (tonal).
    At the right stand Refresh (tonal) and Follow up, the black action, when there is a transcript; with an audio-only idea, Refresh, Follow up (tonal) and Transcribe (the black action, last). The buttons stand `spacing.step-gap` apart, their rings 4 px clear.
    A press on Delete asks first, in a dialog that opens on Cancel, and deletes the idea it asked about, by its id. Follow up flags the idea with the pin and keeps its kind. Refresh shows another idea,
    and with one idea does nothing and stays enabled, as the earlier firmware's did. Transcribe sends the recording to Gemini.
    Transcribe is disabled while its own transcription runs, the toast showing its linked reason (Components → States → Busy). It is disabled too with no Wi-Fi or Gemini; the box
    says why under "No transcript", after the half-line gap — "To transcribe it, connect to Wi-Fi." or "To transcribe it, add Gemini’s key on the FolloUp setup page." — and those words are its linked reason.
    While another recording is being transcribed, outside this screen, it is disabled with no toast of Vibe check's own: the same place says "Another recording is being transcribed. Try again when it’s done.",
    broken before "it’s done.", after Wi-Fi's and Gemini's causes; when the idea on show is the one being transcribed, "Transcribing…" in its box is the linked reason, with no line.
  - **The walk** is the words, Delete, Refresh, Follow up, Transcribe when there is one and it is enabled, then the footer's five; it opens on Refresh, on Transcribe for an audio-only idea, on Follow up
    when Transcribe is disabled, or on the footer's first tile when nothing is left.
  - **News** is the toast (Components → The kit → Toast): a wait while its own transcription runs, then its outcome, and the outcome of Delete and Follow up. It covers the foot, and what
    becomes of the ring under it is Exceptions → The toast covers what is under it. When an outcome replaces the wait, Components → States → Busy says what follows.
  - **None, or no SD card,** is the whole panel kept, with the bulb (Exceptions → Vibe check's empty bulb) and one line, and the toast, if there is one, at its foot.
- **Notes** (`notes`) — every note and idea, a routed screen on the timeline: the status bar, the title "Notes" in `headline`, the timeline's window, the counter and the global footer.
  - **The list** is the Timeline (above) with no checkbox on its rows. A row that is also a follow-up shows the pin before its tag; the pin says it is one, and the recording keeps its kind.
    The counter reads "1 of 11" as it opens, with no word after it. The focus opens on the first note with no ring, and the walk is every note, then the footer's five tiles.
  - **The actions** (OK or a tap on a note) are the actions sheet, titled "Today, 9:15 AM": Open, Follow up or Remove follow-up, Make it a to-do, Delete, and Cancel in the foot.
    Follow up sets the pin and Remove follow-up clears it; the note stays in Notes. Make it a to-do is the one action that changes a kind: the note leaves Notes. Delete asks first ("Delete this note?", opening on Cancel).
  - **The news** is the kit's Toast over the counter and the foot of the window, its foot `spacing.lg` over the footer's tiles: "Note deleted", "Added to follow-ups", "Removed from follow-ups", "Moved to to-dos", a refusal's error, and a transcription's wait, done or error.
    While a toast covers the focused note its ring is off and the focus stays; an outcome leaves after 5 s or at the next press, and the ring shows again (Exceptions → The toast covers what is under it).
  - **Empty** is the empty state with the bulb (Exceptions → Vibe check's empty bulb) and "No notes yet"; **no card** is "No SD card" with the slashed mic.
- **To-dos** (`todos`) — every to-do, a routed screen on the timeline: the status bar, the title "To-dos" in `headline`, the timeline's window, the counter and the global footer.
  - **The list** is the Timeline (above) with the checkbox's mark on its rows: off is the light dither in its outline, done is black with the white 16 × 12 check, and a done to-do keeps its place, is never greyed and has its transcript struck through.
    A row that is also a follow-up shows the pin before its tag. The counter reads the focused to-do's place, "1 of 9" as it opens, with no word after it; it does not count done to-dos. The focus opens on the first to-do with no ring, and the walk is every to-do, then the footer's five tiles.
    A to-do has one done state: ticked in To-dos or in Follow-ups, it is ticked in both and counts in Home's tracker.
  - **The actions** (OK or a tap on a to-do) are the actions sheet, titled "Today, 9:15 AM": Open, Follow up or Remove follow-up, Mark complete or Mark incomplete, Delete, and Cancel in the foot.
    Follow up sets the pin and Remove follow-up clears it. Mark complete ticks the box and Mark incomplete unticks it, in place. Neither changes a kind or a place. Delete asks first ("Delete this to-do?", opening on Cancel).
    Mark complete sounds `sound.complete` (Motion → Sound).
  - **The news** is the kit's Toast over the counter and the foot of the window, its foot `spacing.lg` over the footer's tiles: "To-do deleted", "Added to follow-ups", "Removed from follow-ups", "Marked complete", "Marked incomplete", a refusal's error, and a transcription's wait, done or error.
    While a toast covers the focused to-do its ring is off and the focus stays; an outcome leaves after 5 s or at the next press, and the ring shows again (Exceptions → The toast covers what is under it).
  - **Empty** is the empty state with the task mark (Exceptions → To-dos' empty task mark) and "No to-dos yet"; **no card** is "No SD card" with the slashed mic.
- **Details** (`details`, with a recording's id) — one recording, a routed screen with no card: the status bar, the title, the header line, the words, the foot and the global footer.
  Open on Follow-ups, Notes and To-dos reaches it, and Back returns to that list.
  - **The title** is the recording's day in the day-header form, "Today" or "Sat 28 Nov" or "Wed 26 Nov 2025", in `headline`, `spacing.md` under the status bar; with no date it reads "Details".
  - **The header line** is the record line `spacing.md` under the title: the transcript or audio glyph, the time, the length, the pin for a follow-up, and the recording's kind as the black tag at the right end. With no time it reads "Time not set".
  - **The words** are the text view in the `title` role, `spacing.step-gap` under the line, 448 wide with no outline, twelve whole lines a page, `spacing.sm` inside, the lane inside the ring.
    OK opens reading mode, UP and DOWN turn its pages and OK closes it. Back stands `spacing.lg` under the words, on the footer's room.
  - **Audio only** has the Gemini star over "No transcript yet" in `caption` in the words' place (Exceptions → Summary's empty star). Back and Transcribe stand beside each other, 216 wide each, `spacing.md` apart: Back the outline, Transcribe the black action, last.
    Transcribe sends the recording to Gemini once at a time; it is disabled while the request runs, the toast showing its linked reason (Components → States → Busy), and while Gemini is not ready,
    when the box says "Transcribing needs Gemini. Check its key on the FolloUp setup page." and those words are its linked reason, never a toast.
  - **The walk** is the words, Back, Transcribe when it can work, then the footer's five; it opens on the words, on Transcribe for audio only, or on Back while Transcribe is disabled.
  - **News** is the toast (Components → The kit → Toast): the wait "Transcribing…", then "Transcript saved" or its error, over the foot, its foot on Back's.
    What becomes of the ring under it is Exceptions → The toast covers what is under it. A transcript that arrives fills the page in place, with Back alone; the focus goes to the words, the ring on them, when it was on the words, Back or Transcribe, and a footer tile keeps its focus.
    One transcription runs at a time, so Transcribe is disabled while another recording is being transcribed, and its linked reason is the box's line, "Another recording is being transcribed. Try again when it’s done."; Details shows a wait or an outcome only for the recording on show.
    When Back returns, the list applies its rows again, so its row shows the transcript at once and a running wait shows on the list again.
- **Carousel** — onboarding, one card at a time. The card is white in a `spacing.stroke.default` outline, `rounded.lg`, filling
  the content's height, `spacing.card-inset` in. Its title is `display` and its words `body`, `spacing.pair-lg` under it. Its page
  in words ("2 of 4", `caption` `text-secondary`) stands with the page dots beside it, an indicator and never a control, on a row
  `spacing.xl` high. Skip, on every card, is the ghost link in `caption` at that row's right end, flush with the card's edge, its
  ring round the word and its hit area padded to `spacing.target`. In the footer Back (outline) and Next (Done on the last
  card, the action button) stand side by side at its right end, `spacing.md` apart. Each is a third of the content wide. Next is last,
  at the right edge, and in the same place on every card. Back is absent on the first card and leaves its place empty. The stops run
  Skip, Back, Next. A swipe left or right turns one card on the lift,
  with `sound.at-end` past either end. A turn is one partial refresh. Skip leaves at any depth.
  A screen may set the card's title and words in other roles, with its own gap between them. It may open the carousel on a card other than the
  first. It may give a card an illustration, standing on the card's inner foot at its left or centred, with labels in `caption`
  over it, each at a place the screen gives. Welcome does all three: its title is `label` and its words `caption`, `spacing.pair-md`
  apart, over the six illustrations of Components → Icons → Art (FOLLOUP_UI_PORT §18). A card's words and its picture's first ink stand
  `spacing.pair-lg` or more apart. The screen writes each label's line breaks, and a label that overruns the card is caught by the screen's test.
  The illustration and its labels are decorative, no control and no stop; their names are for a tool and are never drawn.
- **Dialog** — a decision the person must make now, with one action button and Cancel, Cancel at the left and the action last at
  the right, so the walk is Cancel, then the action. A destructive action is
  one verb under a title that names what it destroys ("Delete", under "Delete this note?"), and its dialog opens with
  focus on Cancel, as does a dialog a held key can open by accident ("Shut down device?", which the held chord opens, whose
  own OK press is still down); any other dialog opens on its action, last at the right. It sits
  in the middle of the glass, `spacing.edge` from its sides, behind a catcher the size of the glass. It stands on a `spacing.stroke.strong`
  outline, `rounded.md`, `spacing.lg` inside, its title in `label` and its message in `body` `spacing.pair-md` under it, and `spacing.group` over the two buttons, half width
  `spacing.item` apart. Its offset, `spacing.overlay-offset` down and to the right in `shadow-3`, stands inside the page's margin
  (Elevation & Depth). A touch outside it is eaten (Focus and input).
- **Network row** — a Wi-Fi network in `spacing.list-row-height`, 80 px, `rounded.lg`, `spacing.md` either side and `spacing.sm`
  above and below. Its name and its facts line are both `caption`, the name up to 21 characters and then LVGL's dots. An open
  network says "Open" and a secured one carries a padlock before "Locked". The padlock is the 23 × 28 variant (Components → Icons), whole in
  the 32 px facts line with 2 px clear above and below, its ink centre the word's, and `spacing.sm` from the word's box (10 px ink to ink).
  The connected one carries a check before "Connected" and then its padlock or "Open", and the one being joined says "Connecting…". At the right end stands its signal, a glyph alone
  with no word, centred on the row's height. The lit bars are black and the unlit bars the light dither, drawn under them on the
  same canvas (DESIGN → Exceptions). The connected network and the one being joined are the chosen inversion, with their words,
  glyphs and lit bars white and the unlit bars the dark dither. They differ by the check and the words. A failed join is no row
  state: the row goes back to rest and the screen says why (the Wi-Fi screen's toast). Rows are `spacing.md` apart in a list view, no box.
- **Network line** — a Wi-Fi network as one line, `spacing.target` 64 high, `rounded.lg`, in a list view of five a page, `spacing.md` apart (FOLLOUP_UI_PORT §16). It is the Wi-Fi
  screen's row; the two-line network row above is drawn by no screen.
  - **Its name** is `label`, `spacing.md` in from the row's left edge. It takes the room the marks leave less `spacing.md`: 356 px, 19 characters, on an open network; 328 px, 18, on a secured one;
    320 px, 17, on the one in use and open; 292 px, 16, on the one in use and secured.
  - **Its marks** stand at the right end, centred on the row's height, `spacing.sm` apart and the last `spacing.md` in from the edge. From right to left they are the signal, the padlock
    of a secured network and the check of the network in use. Their sizes are Components → Icons'.
  - **The unlit bars** of a weaker signal stand under the lit ones in the light dither, the dark dither on the chosen row.
  - **No word stands beside the marks** (Exceptions → The check and the lock without words).
  - **Chosen and in use are two things.** The chosen network is the inversion, `surface-chosen`, with its name and marks in `text-on-fill`. The one in use carries the check, white or inverted by whether it is
    chosen, so the one in use may stand white while another is chosen.
  - **A name too long for the room** is a plain cut at rest, whole characters and no mark. While its row has the focus ring it pages by whole words (Exceptions → A long network name's pages).
  - **A secured network chosen opens the keyboard**; an open one and the one in use are chosen with no keyboard. A join is no row state: the kit's Toast says how it went.
  - **The one in use, chosen by OK or a tap, also opens Network details** (below).
- **Network details** (`settings.wifi.network`) — the network in use, a routed screen over Wi-Fi: the status bar, the title "Network details" in `headline`, five facts in detail rows (a name in `caption`
  over its value, never focused), Back and Forget, and the global footer (FOLLOUP_UI_PORT §16).
  - **The facts** are Network, Status, Signal, IP address and Subnet mask, in that order. Signal says its bars in words: Strong, Fair, Weak, Very weak. A long name wraps in its row.
  - **When the network drops** the page stays and Signal, IP address and Subnet mask go, in one partial with no sound; Network and Status ("Not connected", "Wi-Fi is off") stay.
  - **Back and Forget** stand where Wi-Fi's Scan and Connect do: Back the outline button, Forget the action button. Back is the first stop, and the page opens with no ring.
  - **Forget asks first** in the Dialog, on Cancel, with one consequence: "You’ll need its password to join again." Done, the page pops and Wi-Fi's Toast says "Forgot" and the name.
- **Keyboard** — a full-glass overlay with Cancel and one action named for what it does ("Join", "Done"). It types into a text
  input or a password input in the slot at its top, which it leaves for the field.
  - **Keys:** six a row, each `spacing.target` square, `spacing.key-gap` apart, four pages of six rows, each key `rounded.md`.
    The pages are letters in the order of the alphabet, then digits with common punctuation (123), then the rest of the
    punctuation (#+=).
  - **Look:** a character key is the light dither with no edge, black words; Shift, Delete, 123, ABC, #+= and Space are white inside a
    `spacing.stroke.default` edge, and Shift, while capitals are on, is the chosen inversion. Shift is the word alone.
  - **Bottom row:** three keys of equal width, 140 px across the 444 px grid, each label centred with 25 px (Shift, Space) or
    43 px (123, ABC, #+=) either side.
  - **Walk:** Focus and input's.
  - **Typing:** a key types once however long it is held, and the caret is a still bar at the end, so a mistake is Delete. A touch
    on a key types it on release, as a page key acts, and a finger that slides off the key cancels it; the tick sounds on contact.
  - **Page switch:** it keeps the place, the same row and the same slot.
  - **Count line:** under the field, it says how much is typed and why the action waits.
  - **No hint line:** a keyboard is known, and a band of white stands between the keys and the footer.
  - **Refresh:** while the keyboard is open only the presses that type and the page switches count toward the full refresh, with a
    ceiling on the moves that do not (Motion).
  **The number pad** is the keyboard's one other page, for a field that takes a number — BYTE-90's layout, `1 2 3 −`, `4 5 6 +`,
  `7 8 9 Del`, `. 0 , OK`, four columns of keys 99 wide by 102 high, `spacing.key-gap` apart both ways, filling the content and the
  letter pages' 444 px of grid, with no page key and no Space, so a number field never reaches letters. The digits are white inside
  the `spacing.stroke.default` edge, the keyboard's look turned over: − + Del . , and OK are the grey chrome, the light dither with no
  edge, their words black in `label`. Del reads "Del" so it stands in the type of OK; its accessible name is "Delete" and is never drawn.
  OK is the one commit — the keyboard's action, answered true — so the footer holds Cancel alone, in its centre. It has no count line:
  the grid moves up into the line's place, `spacing.md` under the field. A caller limits it to digits, when − + . , stay where they
  are, in the one disabled look, and the buttons skip them; the caller checks the value (a range, one point, a minus first). The
  walk is the keyboard's: the field, its button, every key row by row, Cancel.
- **Text input, password input** — BYTE-90's input and password input: a white frame `spacing.content` × `spacing.target`,
  a `spacing.stroke.default` outline, `rounded.xl` — a field is no longer the base 12, because the button inside it is
  concentric with its corner (Shapes → Corners) — with its words in `label` `spacing.md` in from the edge and a
  placeholder in `caption` in `text-primary`, after a still bar caret 3 px wide that never blinks. The placeholder is a
  hint, never the field's name: the name is a `caption` in `text-secondary` over the field, `spacing.sm` above it. A
  value longer than the field's 19 characters shows its tail with the caret in view. The frame takes the ring round all of
  it; on a page the caret shows only while it is focused and OK or a tap opens the keyboard, in the keyboard the caret
  always shows (its stops are Focus and input's). At its right end is an icon button, ghost, 34 px square, with square
  corners. 34 is `spacing.xl` and `spacing.stroke.hairline`, the eye's own size and not a token (the person's D,
  2026-12-22). It stands 15 px from the frame's right, top and bottom edges, so 4 px of white stand between its ring
  and the outline. It is hit across the `spacing.target` square at the frame's right end (Exceptions → The icon button).
  A text input's is the cross, shown only while the field holds text and is enabled, which empties it; a password
  input's is the eye, which shows the action a press takes — the open eye while the text is hidden, the slashed eye while
  it shows. A password input masks each character with a bullet and keeps the last typed one in the clear for
  `motion.password-reveal` (Exceptions → A password's last character). A disabled input is the light-dither face with no
  outline, its words and glyph `text-disabled`, no cross, and its reason in `caption` `text-secondary` under it
  (States → Disabled). BYTE-90's leading icon is not ported.
- **Dropdown, select list** — a dropdown is a value row (a setting's name left, the chosen option right in `text-secondary`)
  with a select chevron `spacing.md` after the value, in the text input's frame. The frame is a `spacing.stroke.default` outline at `rounded.xl`
  at rest as well as focused, the ring outside it, and none while it is disabled. Its other form puts the name above it, as Time's time
  zone does: the name in `caption` `text-primary`, `spacing.pair-sm` over the field, which then holds the value alone, left, in
  `text-primary`, for a value as long as a zone's. Its third form draws no name (`DropdownName::kNone`): the field alone,
  its value left, under a section heading that names it; the name still titles the list. Settings' Language section is
  the heading "Language" and, `spacing.xs` under it, that field, first in the page and in the walk. Welcome's first card
  carries the Language drop-down with its name above it, under the card's words, and that card's picture stands lower to
  keep its room. The person chose a drop-down over a segment for a setting's choice (2027-01-01), and the first card
  for the first run. OK or a tap opens the select list, a bottom sheet. The sheet is full
  width, anchored to the glass's bottom and hanging off its sides and bottom, so only its top edge shows: a
  `spacing.stroke.strong` outline round the top edge and its `rounded.2xl` corners, and the offset rising from it in
  `shadow-2`, elevation 2 (Elevation & Depth). From its top: the outline, `spacing.md`, the field's name in `label`, `spacing.md`, a list view of
  rows `spacing.md` apart, `spacing.md`, and its foot, `spacing.footer` high, in the footer's place. It holds Cancel alone, never a key legend (Accessibility). A row is an option in `label`, 20 characters to a line,
  wrapping to a second line and growing — never cut — with 64 px as its floor. The chosen row is the inversion with the
  check at its right end (DESIGN → Exceptions). A page holds four whole rows, or three when four would cover the field that
  opened it. The test is the field's bottom, the ring, white and the offset above the sheet's top: a field ending at y 290
  or higher takes four, one lower takes three, never fewer. The sheet keeps its height, and the scroll indicator shows from the second page.
  It opens with focus on the chosen row, on its page. The page behind is out of the walk, and a touch above the sheet is
  eaten. OK on a row chooses it and closes, the field reporting one change. Cancel or the chosen row closes
  with nothing changed. Focus goes back to the field. It appears and closes on a partial refresh. One field moves it on:
  on Welcome's first card, a language the Sticky saved puts the focus on Next (`[P]` 2027-01-01,
  [FOLLOUP_UI_PORT §18](docs/FOLLOUP_UI_PORT.md#18-how-welcome-is-built)).
  - **The save sheet** is the same sheet as an actions sheet with no field and no foot (Exceptions → The save sheet has no Cancel). "Save recording as" opens over the screen on top when a recording ends, on Note,
    with Note, To-do, Idea and Discard. It is `spacing.stroke.strong`, `spacing.md`, the title in `label`, `spacing.md`, four rows `spacing.md` apart, and `spacing.edge` to the glass: 400 px, its top edge at y 400, its rows at y 472, 552, 632 and 712.
    The rows stand `spacing.edge` in from the sides. A row chooses and closes it: Note, To-do and Idea save the recording as that kind, and Discard throws it away with no question. Only a row closes it, or, for a recording "Hey Sticky" started,
    its clock. The clock saves the clip as a Note `motion.save-dwell` after the sheet shows, or after the last press or touch, with nothing on the glass to show it (Exceptions → The hands-free save sheet saves as Note). A held recording's sheet waits. What a close with no row does is Exceptions → The save sheet has no Cancel.
- **Horizontal pager** — a strip of chips, or any focus stop, that turns by page, never by pixel: a page is the whole items
  that fit `spacing.content`, `spacing.md` apart, the next page starting with the next item, so no item is cut at the edge;
  the page in words alone ("1 of 2", `caption` in `text-secondary`, left-aligned at the strip's left edge) sits `spacing.md`
  under the strip — no page dots. UP and DOWN walk the items and the strip
  turns when the focus leaves a page; a swipe left or right turns one page, decided when the finger lifts as a vertical swipe
  is; a vertical drag that starts on it is the page's. OK on an item does what the item does and never turns a page.
- **Icons** — a meaningful icon always has its word beside it ("Home", "Wi-Fi"), except the icon button's closed set
  of glyphs (DESIGN → Exceptions); no icon stroke under `spacing.stroke.hairline`. The glyphs are BYTE-90's art at one
  bit on the 44 px `spacing.icon` box, and the earlier firmware's art, all in the widgets component alone. Each is in its words' colour or a
  button's, never a grey.
  - **One stroke weight, 4 px** — `spacing.stroke.strong`, twice the hairline floor, the earlier firmware's own weight at its 44 px art. A
    glyph is cut by one rule, which `make_marks.py` carries and documents. The earlier firmware's art is used 1:1 at 44 px, and BYTE-90's
    128 px art is area-averaged to 44. An ink pixel is one the art covers by 16 of 255, the earlier firmware's threshold, which keeps an
    edge's pixel. Close and Refresh come out at 6 px by it, so they are cut at 112 of 255, about half, which takes them to 4. The Wi-Fi glyphs
    are cut by the same rule, never redrawn: they are mock 6's cut. A fill — the star, the stop, the play
    triangle, the pause bars, a Wi-Fi glyph's dot — is a shape, not a stroke. The agent deck's status check, clock and link-off keep the
    weight they have, about 8 px of an 85 px box (the same 9 % of it). The Sticky foot's three glyphs, Close, Previous and Next, share one weight.
    It is about 4.9 px across a 45° arm (a horizontal run of 7), the nearest the cut comes to the rule on a diagonal.
    One weight keeps the cross from reading smaller and lighter than the chevrons beside it (the person, 2026-12-21,
    "the X icon in the close button doesn't match the size and weight for the Prev and Next Chevrons", option C).
  - **For the buttons:** an arrow, a cross, play, pause, stop, the speaker on and off, a check, the microphone and a refresh.
  - **Each cut to a box of its own:** a signal in three strengths (42 × 32, on one canvas, so the unlit bars register under the lit),
    a padlock (32 × 40), a check for a row's facts line, a select chevron, and the open and slashed eye. The eyes share one 34 × 30 box,
    cut at a 36 px art box. That is the largest eye the field's 34 px button holds whole: it touches the button's sides, with 2 px clear
    above and below. A larger box clips it, and a smaller one is too small to read. 36 and 34 are the eye's own sizes, not tokens
    (the person, 2026-12-22, option D). The padlock is mock 6's
    cut. A network row's 32 px facts line is shorter than that. Its padlock is the same art through the same rule at a 31 px art box, 23 × 28
    (strokes 3 to 4). It is centred by ink on "Locked" with 2 px clear above and below, so the line shows it whole. The 32 × 40 padlock stays for a
    line taller than 40 px, and no screen draws it today.
  - **FolloUp's own, from the earlier firmware's art** cut the same way: Settings (a cog), Wi-Fi (the signal with a gear), Time (a clock),
    Sticky (a note) and Home (a house) — the global footer's five, each one meaning; the microphone slashed, for when recording cannot
    happen; the Gemini star, beside the greeting and in the status bar; the banner's task-start icon.
  - **Vibe check's:** the bin (30 × 34) and the empty-state bulb (38 × 56 of ink in a 64 px art box), cut from the earlier firmware's art; its foot's other three are glyphs the kit already has.
  - **The Wi-Fi network line's:** BYTE-90's signal in three strengths, its padlock and its check (`make_marks.py`, FOLLOUP_UI_PORT §16), cut at their own 28 px art box, `ROW_ART`. It is not a
    spacing token, as `LOCK_SMALL` (31) and `SD_CARD` (40) are not. The signal is 28 × 21 and the padlock 20 × 26 by the kit's rule
    (ink at 16 of 255). The check is 28 × 20: BYTE-90's check scaled to the signal's width at about half coverage (112 of 255).
    The signal stands about as high as the 20 px capitals of `label` beside it, and the padlock a little over it.
    The arcs run 4 px and the padlock's walls and shackle 3 to 4. No pixel of the three stands under a 2 × 2 block,
    so none is under the 2 px floor (the person, 2026-12-21, "A is good", wifi_marks_mock1 option A). The three signals share one canvas size,
    so the unlit bars register under the lit ones.
  - **Settings':** the SD card, cut from the earlier firmware's 40 px art at a 40 px art box with the half threshold (112 of 255), 26 × 34 of ink (`glyph_sd_card`). It stands centred in the
    `spacing.icon` 44 px box beside the storage bar, with the words "SD card" under the bar (FOLLOUP_UI_PORT §15).
  - **A follow-up's:** the record line's transcript, audio-only and pin glyphs (28 × 27, 26 × 18 and 21 × 28), cut from the earlier firmware's art at
    a 32 px art box so they stand whole on the 32 px line. The Sticky's Previous and Next are the earlier firmware's chevrons at a 38 px art box and half coverage (19 × 32).
    Close is BYTE-90's cross, `glyph_close`, cut from its ink box to 30 × 30 at the same weight (sticky_close_mock1, option C).
    It is the one cross in the product: the foot's Close, the bench screen's and a text field's clear button draw it
    (the person, 2026-12-21: "Use new X everywhere"); the toast's error mark is the warning (Exceptions → The toast's marks).
    The transcript and audio glyphs carry meaning and have no word beside them, and the pin is decorative: every row is a follow-up (Exceptions → Glyphs
    without a word on a follow-up). The empty pages' pin is cut at a 64 px art box, 42 × 56 (Exceptions → The empty-state pin). The 24 px checkbox
    mark's check is BYTE-90's, box-averaged to 16 × 12 (`glyph_check_s16`).
  - **The status bar's set:** the Gemini star, the four Wi-Fi glyphs — connected, not connected, off and phone setup (32 × 22, 32 × 22, 32 × 27 and 28 × 24) — the power mark (24 × 26),
    which shows only once the power-off dialog's Ok is chosen, and the sleep mark (24 × 24), which shows while the Sticky sleeps (Components → Status bar).
    The star, the power mark and the Wi-Fi glyphs are cut from the earlier firmware's art at `spacing.status-glyph` (32 px) of art. The sleep mark, the earlier firmware's leaf, is cut at a 34 px art box of its own, `SLEEP` in
    `make_marks.py` (the person's B, 2026-12-23). That box is not a spacing token, as `LOCK_SMALL` and `ROW_ART` are not. It keeps the leaf's walls at the 4 px weight
    the bar's other outlines have; at 32 px it cuts 22 × 22 with 3 px walls. The battery has five levels — 10 % or under, 30, 50, 75 and above —
    and charging, 1:1 from the 44 px art, 42 × 22. Each means one thing; the network row's signal glyph is another.
  - **The footer's five and the mic** are drawn at 44 px, native: a 64 px tile leaves 10 px or more each side of the ink, the ring's reach
    inside the footer's own.
  - **Any other** glyph needs the person's yes and a place here.
  - **Art** is not an icon: the FolloUp wordmark, whole (260 × 93) and halved (130 × 47), and the
    six Welcome illustrations (392 wide at most) are the earlier firmware's one-bit pictures, compiled into the widgets component alone
    and drawn solid in `text-primary`. A logotype and decorative pictures are no control, take no focus and carry no meaning a
    word beside them does not.
  - **An illustration** has its baked-in words erased, and the screen that shows it re-letters them in `caption`
    from the compiled fonts.
- **Status line** — news that asks nothing, as plain words under the title. It is `spacing.list-row-height` high and
  `spacing.content` wide, in `caption`, left, wrapped to two lines and never cut. Copy is 54 characters at most — two lines of 27 at 16 px
  a character, and written to fit two lines, since a long word can spill a third before the cap: past them LVGL
  ends the second line in dots and the log says so. It has no glyph, no box, no fill and no edge, so nothing about it can be taken
  for a control. A `spacing.stroke.hairline` rule closes it while news shows. Info, success and error look alike: the words, and the
  sound, tell them apart. Only a screen that can get news reserves it. It is no stop, takes no press and no focus, and never
  covers a control. The newest replaces the one showing in one partial refresh. The same words again redraw nothing but still sound
  their kind, so a press always hears its outcome. It leaves at the next change of screen or when its caller retracts it, never
  on a timer. News that arrives while a dialog, sheet or the keyboard is open is held, then drawn and sounded when it closes.
- **Toast** — news that a screen without a band gets, as a white card that floats over the page.
  - **The card** is `elevation.1`: the `spacing.stroke.strong` outline, `rounded.md`, and the eighth's offset 6 px down and right with its 2 px keyline.
  - **Inside it** is `spacing.md` of room all round, a 32 px mark (`spacing.xl`), `spacing.step-gap` (12 px; the person's choice on toast_icons_mock1, gap option A, 2026-12-25), then the words in `caption`. They wrap in what is left of the width
    (372 px, about 23 characters a line at the 26 px scale) to three lines, and the card grows to hold them. Nothing is cut and no line ends in dots (the person,
    2026-12-06). No approved string takes a fourth line; one that did would still get its room, and the log would say so.
  - **Its size and place:** 448 wide, `spacing.md` in from the glass's sides, 64 high on one line, 96 on two and 128 on three (2 × `spacing.md` and the lines at
    32 px). Its foot stands `spacing.lg` above the screen's lowest controls (Summary's button, the footer's tiles on Home), so the card and its offset clear
    those controls' rings and it grows upward from there. A toast over a screen's foot buttons stands elsewhere: a recording's news over Summary, Details or Vibe check, and any toast over Time or Wi-Fi, whose foot is the buttons' foot (Exceptions → A recording's news covers a screen's foot buttons).
  - **What it covers:** whatever is under it, content and controls, with their rings. A wait covers what is under it until its outcome replaces it, and an
    outcome covers it until it leaves, after its 5 s or at the next press, which takes it away in the same refresh (the person, 2026-12-06 and
    2026-12-27). The layout does not move for it: on Summary it stands over the view's last lines (Exceptions → The toast covers what is under it).
  - **Kinds:** a wait and an info (the info mark), a done (the task mark) and an error (the warning mark; Exceptions → The toast's marks). A done says a thing worked;
    an info says the thing asked for is done and nothing went wrong, and is used for "Disconnected from" a network, "Forgot" a network, "Recording discarded" and "Gemini
    key deleted". The mark is
    centred on the first line's capitals. Done and info sound `sound.success` and an error `sound.error` as the words are drawn; a wait is silent.
    One done toast names its own sound: "Marked complete" sounds `sound.complete` (Motion → Sound).
    One toast's sound waits: "Recording discarded", told as a recording stops, sounds once `sound.recording-stop` has
    played (Motion → Sound). The toast is drawn at once, and a newer toast, or this one's leaving, drops a sound still
    waiting.
  - **How it lives:** a wait stays until its outcome replaces it, in place; it has no timer. An outcome, done, info or error, leaves by itself
    `motion.toast-dwell`, 5 s, after it shows (the person, 2026-12-27: "The toast should ALWAYS dismiss on it's own after a few seconds"; "5 seconds";
    "Waits stay"). Sooner, the next button or touch takes it away, which still does its own job, in the same refresh, or the screen changes; a press on
    the control that raised it keeps it (below). A new toast has its own 5 s, and so has the same news told again. Leaving by itself is leaving as at a
    press: one refresh, the ring back on the control it covered (below, the buttons being the input), no sound, and a busy control's wait shown again
    where it replaced one (States → Busy). No countdown or bar shows the time left. While the panel sleeps with the glass held, no toast is on it, so
    one that arrives then has its whole 5 s from the wake's frame on the glass, whatever wakes it: a pickup, USB plugged in, or a press. While such an outcome waits unseen,
    the waking press — UP, DOWN, OK or a touch — only wakes, and takes nothing away; the next press does what any press does (the person,
    2026-12-27, chose "Keep it for 5 s"). The Sticky does not sleep while an outcome still has time to stand (Focus and input). The same kind
    and words again draw nothing and still sound. It is no stop and takes no focus. A hold of OK that starts a recording takes an outcome away and
    leaves a wait, which a busy control's linked reason needs.
  - **A finger on the toast** only takes an outcome away, as a button's press does: nothing under it is pressed or swiped. A wait stays, and nothing
    under it is reached either. The box has no action and no pressed look (the person, 2026-12-27: a tap on a toast only takes the toast away).
  - **A press on the control that raised it** — Summarize's cause toast, raised by pressing Summarize — leaves it standing, by OK's key-down or a finger
    landing on it (on a toggle, anywhere on its row). The press's job comes at the release and says the same news again, which draws nothing and sounds again.
    So there is one draw for the toast and no refresh for the second press. Taking it away as the press begins and drawing it again at the release would
    refresh twice and blink (the person, 2026-12-27, "Toast stays on tap"). The press starts its 5 s again, so it cannot leave under the finger: a finger's
    as it lands, and OK's at its release, since no 5 s run while OK is down. It leaves, in the press's own work, when the focus moves off that control
    (UP, DOWN) or a finger lands anywhere else. A button on any other control takes it away: UP and DOWN at the key-down, OK at its release. No 5 s
    takes an outcome down while OK is down, even one told after OK went down, so an OK that went down while the toast stood never presses the covered control. A hold of OK presses
    nothing. A hold that starts no recording and tells nothing leaves the outcome standing and starts its 5 s again at the release; one refused with an
    error, Mic off or a recorder that won't start, replaces the outcome with that error. Where the toast stands over the control that raised it, the control has no focus
    for a button to press: any button takes the toast away, rings the control and presses nothing. A finger on whatever part of it still shows leaves the toast up; a finger on the toast is
    the toast's (Exceptions → The toast covers what is under it). A press on it that now does a different job takes the toast down: Format SD's,
    once a card is in, asks to format, Archive recordings', once it can, asks to archive, and Scan files', once it can, starts the scan.
  - **An outcome is told once** — a screen built again after Home shows it quietly, with no toast and no sound; a wait shows whenever the screen is built while it
    lasts (FOLLOUP_UI_PORT §9).
  - **The status line is the band, the toast the card.** The status line stays as it is — the flat band under the title, `spacing.list-row-height`, drawn by no
    FolloUp screen, only the kit page's `kit.status`; a screen that gets news uses one or the other, never both. Summary and the screens ported after it use the toast.
  - **Cost:** showing or hiding it is one partial refresh of its box, an outcome's leaving by itself among them: it counts toward the twenty like any
    partial (Motion).
- **Wait indicator** — still words and a segmented progress bar, stepping no faster than every 5 s.
- **Progress bar, step bar, page dots** — round-capped pieces `spacing.progress` high (the one that runs out first
  `spacing.progress-lead`): a black fill from the left, `spacing.sm` of white, the rest of the track in the light dither;
  its end moves the same distance every step, so 100 % ends short of the track's end, as the deck's does; up to five
  steps `spacing.step-gap` apart, done black, running part-filled, failed a hollow outline and said so in words; page
  dots a hollow `spacing.page-dot` circle, the current page a black pill `spacing.page-pill` wide, `spacing.sm` apart —
  an indicator beside its words, never a control: the deck's dots are no tap target either. Each steps, never glides.
- **Radio row, choice card** — a card on the light dither, `rounded.lg`, its words `spacing.card-inset` in, with a
  `spacing.mark` ring (one choice) or box (many) at the right. A radio row is at least `spacing.list-row-height` high, its `label`
  name wrapping to 18 characters a line and never cut, `spacing.xs` above and below so one line and two both stand 80, three
  116 and four 152, with no detail line. A choice card at least the mark and two `spacing.md` high with a `label` name over its detail in `caption`.
  Chosen is the mark alone: the ring's `spacing.mark-dot` dot, the box's check — the card does not change.
  A group is the rows and one-choice cards that share a parent, as a radio button row's. Choosing one — OK on it, or a tap
  on the lift — clears the rest of its group and sends `LV_EVENT_VALUE_CHANGED` on it, after they are cleared. A chosen
  row chosen again sends nothing (a radio never unchooses itself), and the programmatic set sends nothing. A many-choice
  card is a group of one and sends it on each flip. Moving the focus never chooses. A choice that is the screen's one task
  applies at once: the screen stays, its status line says what is set, and there is no Save. Choosing another is the undo.
- **List view, section view, text view, scroll indicator** — rows, sections or text taller than their band, no box, that turn a page, or a section view its rows, and never scroll by pixel.
  - **A list view's band** holds whole rows `spacing.md` apart and turns when the focus leaves it.
  - **A section view** holds a screen's sections, each a heading with its controls, which may differ in height, and moves by
    rows (Layout → Paging). The keys' focus moves the view only as far as keeps the ringed control and the stop on each side
    of it whole, in the same refresh as the ring; a finger's focus never moves it. A swipe moves a screenful less one row,
    stops at the ends with `sound.at-end`, and drops the ring; the focus stays on its control if that is still whole in
    view, else goes to the first control whole in view, and a footer tile keeps it. A control the view cuts at its foot
    takes no tap until it is whole. It draws the scroll indicator, never the page in words. Settings is the one screen with
    it.
  - **A text view** is `caption-loose` text, or a role and a width a screen gives it: the Sticky's is `title`, 408 wide, thirteen lines; Vibe check's is `title`, 408 wide, nine lines with 20 px spare under the last. Summary's is
    `caption-loose`, 448 wide, nine lines and `spacing.sm` round them (376 px) in a view 404 px high. It ends `spacing.md` over Summarize, as the approved draft has
    it. The 28 px the whole lines leave stay inside it, blank, under the last line, with its ring reaching to the foot. A page is still nine whole lines, the next
    page's first line never showing in the spare. The lane stands 4 px inside its right edge as the Sticky's does, with no box.
    - The ring alone shows it. Its words stand `spacing.sm` inside the view on every side, so the first glyph is 12 px from the ring's inner edge and a page never shows a part of the line beside it.
    - It turns when OK has opened it for reading and UP or DOWN is pressed, the last line of one page the first of the next.
  - **A swipe up or down** turns one page of the list view or the text view, and the page behind does not move.
  - **A page with no row that takes focus** — a page of detail rows or plain text — is **one stop**.
    - The ring, as every control's, stands round the page's rows from the first row's top to the last row's bottom, in the screen's focus order beside the real rows.
    - UP or DOWN leaving it turns the page as leaving a row does; OK on it ticks and does nothing; it is no mode and takes no press and no touch.
    - A page that holds a row that takes focus has no stop of its own, and its facts show with it.
  - **The page in words** ("1 of 2", `caption`, `text-secondary`, at the rows' left edge, `spacing.md` under the view's whole height, so it stands in one place on every page) shows when a list view has more than one page and its screen asks for it, as the horizontal pager's does.
  - **The scroll indicator** is the deck's lane, `spacing.scroll-thumb` wide and `spacing.scroll-length` long at most, `spacing.scroll-x` from the glass's left, of separate round-capped pieces.
    - Pieces: a short track piece in the light dither, `spacing.sm` of white, a black thumb (`surface-on`), `spacing.sm` of white, the rest of the track. It is hidden when everything fits.
    - The thumb is the view's share, never under a dot. The first page stands at the top end and the last at the bottom end; every page between stands a gap and a dot of track in from them — in proportion for a short list, spread evenly once the steps would be under that, so every page turn moves it.
    - The share is of whole pages, the last one completed, in a list view and in a text view. The Sticky's text view is the one exception: its thumb is the view's share of the text's own lines, as the approved Sticky draws it.
    - It is centred on the glass's height, the same on every page, for a view that fills the content (Home's list), and on the view itself for one inside a page that holds more things (the kit page's), where the glass's middle is not the view's.
    - The Sticky's lane stands inside its view, 4 px in from its right edge and 8 clear of the ring, and takes 12 px from the words beside it while the text runs to more than a page.
- **Range slider** — a light-dither track `spacing.slider-height` high with a black fill inset `spacing.xs`, a white
  knob bar at the fill's end and the value in `caption` beside the knob, right-aligned in the fill, white on it and
  black on the track when the fill is too short ("60%", "Off" at the bottom); its name in `caption` above it. OK
  opens it for editing, UP and DOWN step it, one partial refresh a step, and OK closes it; a finger's drag lands its
  value on lift.
- **Roller** — a value in a long ordered list or range, in three rows: the value between its neighbours, which stand as still
  words (`caption`, `text-secondary`, never a grey or a fade); at an end of a list that does not wrap the missing neighbour is a
  blank row. The rows are 32, 48 and 32 px: a neighbour is `caption`'s 32 px line, which fills its row, and the value is
  `label`'s 36 px line in `spacing.2xl`. Its name stands in `caption`, centred over it, `spacing.step-gap` above it, always. It grows
  to share its row: rollers stand in one row `spacing.sm` apart and divide it equally, inside a `spacing.stroke.hairline` outline,
  `rounded.lg` — no width of its own. OK or a tap opens it. UP steps to the value above and DOWN to the one below, one partial refresh a
  step. OK keeps, the field reporting one change. There is no Cancel and no hold-to-revert: a value stepped past is stepped back. A press
  that takes the focus elsewhere — a tap on another control — closes it keeping the value, as the range slider's edit does.
  Open, the ring is `spacing.stroke.edit` and the middle row is the chosen inversion — the value OK will keep. The
  footer does not change while it is open: no Cancel, no key legend. A roller its caller marks circular (hours, minutes, months)
  wraps with the tick alone; any other stops at its ends with `sound.at-end`. A list whose length follows another value, a Day roller
  of 28 to 31 by the month, is given its new length by its screen (`SetRollerCount`, read back by `RollerCount`). A value past the new end comes in to the new
  last one, and the roller reports no change. A tap on a neighbour steps one, reaching
  `spacing.xs` beyond the roller's edge so its 32 px take a tap across 36 (Exceptions → The roller's neighbour rows), one vertical swipe
  steps one on the lift, and nothing follows a finger. Use it for one value in a list of up to about 60; under about eight named
  options use the select list, for a level the range slider.
- **Status block** — a heading in `label` over a line in `body`, `spacing.pair-md` apart between their own boxes. The deck's mark
  stands beside them: a check, a clock or a link-off, `spacing.status-mark` of art at one bit, compiled into the widgets component
  alone, drawn 85 tall and compiled at most 73 wide. The mark stands flush left in a slot `spacing.status-mark-slot` wide, and the words follow a
  `spacing.lg` after the slot, so every block's words stand at one x (`edge` + slot + `lg`, 121 px on the glass), whatever its mark.
  It marks an empty or a done state. With no mark the slot stays empty, and the words stand where they would after a mark. A
  heading may stand alone with no line under it: an empty state names what is empty and never how to fill it.
- **Recording indicator** — "Recording" and its time, with a distinct tone at start and stop.

### States

- **Focused** — the `spacing.stroke.focus` ring on every control, always (open for editing, below, is the one
  exception): `spacing.focus-offset` outside its outer edge, following its corners, black, with white between — a button,
  a chip, a row, a card, a toggle, the control of a checkbox or radio row, an icon button, a range slider, a text
  view, a text input — its ring round the whole frame, and a page of facts — its ring round the page's rows, the same ring at the same offset; the icon button inside it has its own ring, inside the frame. A segment's ring is round the focused item, inside its
  track: the track's `spacing.sm` is the ring's reach, so its outer edge is the track's. A focused, chosen control shows
  both: its chosen mark and the ring round it. Focus stops sit `spacing.md` apart or more, and a container that holds one
  lets its ring out; the footer's 16 px over and under its buttons keep it off the glass's edge.
- **Open for editing** — a control that takes UP and DOWN as its own, a range slider, a roller or a text view open for reading,
  draws its ring at `spacing.stroke.edit`, 6 px, still `spacing.focus-offset` outside it: the weight says the buttons
  now change the value or turn the page. The look says it, not words: the heavier ring, and a roller's
  inverted middle row; the footer does not change.
- **Chosen** — inverted: `surface-chosen` with `text-on-fill` on a segment's item and a chosen list row. A chip is chosen by
  a black edge, a card or radio row by the dot or check in its mark, a checkbox or radio by its black fill and its
  white check or dot, never a grey alone.
- **Pressed** — a control under a finger, touch only, drawn in the next frame and undrawn when the finger lifts or slides off
  (Motion → Press). Two looks, chosen by one rule: **where black already says something, a press must not be black.**
  - **P-fill** (`pressed-fill`) — the face goes `surface-pressed` (black), its words and glyphs `text-on-fill` (white), and the keyline, which a
    dither alone takes, goes with the dither. For a control whose black says nothing: a menu row, a footer tile, a tonal, outline or ghost button,
    the link (its words' box grown `spacing.xs` a side, drawn only, nothing moves — Exceptions → The link's pressed box) and a chip (whose
    chosen mark is an edge, never a black face). A menu row's count badge inverts as on a focused row: a white face, black digits, a
    `spacing.stroke.hairline` border in its black. A pressed menu row has no ring.
  - **P-edge** (`pressed-edge`) — the face goes `background` (white) inside a `spacing.stroke.default` edge in `outline`, drawn inside the box,
    its words and glyphs `text-primary`. For a control whose black says the action, on or chosen: the action button, the toggle icon button
    (the glyph stays its current state), a segment's item (a chosen item pressed goes white too and returns to its pill). For a control whose
    mark a black face would invert: a radio row, a choice card (the mark keeps its own look). A radio never unchooses itself; the result frame puts the
    state back.
  - **No pressed look** on a keyboard's key (typing is the most frequent press and would cost a frame a character), a list view's or select
    sheet's row or a Wi-Fi network row (a vertical drag that starts on one is the page's swipe), or the mic (a status). Nor on the footer's tile of the
    screen the person is on (including Home on Home, whose full refresh is its answer), nor on a disabled control or a locked screen's. A menu row whose screen is not
    built yet is pressed-looked like any row: its press ticks and the look lifts to rest, nothing opening. A pressed look is never the only sign of anything: the tick and the result
    say it too (WCAG 1.4.1). Pressed against focused: a focused control is the ring, outside; pressed is the fill or the edge, inside.
- **Disabled** — one step lighter than the ground, with no outline: the control keeps its size and its place, its face
  the light dither (a button of any variant, a chip, a card, a row, a toggle's, segment's, slider's or checkbox's
  track), and **no edge of any kind**; every black part — a toggle's thumb, a chosen segment item, a slider's fill, a
  check, a dot — is a white part knocked out of that face; a text input is that face with its outline gone. Its words, and a check, dot or glyph on the face, are
  `text-disabled`, the sparse dither of one black pixel in sixteen; a row's name and state word on the white page, a
  slider's knob and its value in the white fill, and a radio or card mark's dot on its white disc are
  `text-disabled-page`, one in eight. A disabled control looks inert, not faded: it is exempt from contrast, is never
  reached by the buttons and never has a ring, and a disabled tonal button differs from an enabled one by its words
  alone — so the reason says why, in words, solid `caption` in `text-secondary` under the control, `spacing.xs` below
  a row's name. Where the words cannot stand under it, a line the screen already shows says why and is linked to the
  control (the keyboard's count line, for its action). Prefer explaining over disabling.
- **Busy** — the label says what it is doing. A button whose request is in flight is disabled while it waits and reads "Summarizing…", its words greyed
  as Disabled says; the wait's toast is its reason, linked to it. The ring leaves it for the segment's chosen half, as a disabled control's does, and comes back
  only when a request ends, and then only if the button is enabled again and the ring still rests, shown, on the half it moved to at the press. A button disabled for a cause, or by a request that ended into one (Wi-Fi lost), gets no ring back when the cause clears (Summary's Summarize;
  the person, 2026-12-06). Vibe check's Transcribe is the same: disabled while its own transcription runs, the toast showing its reason (the wait's, or an outcome that replaces it).
  When that outcome goes, after its 5 s or at the next press, and the transcription still runs, the wait shows again, so a Transcribe busy with its own request always has a toast on screen as its reason (the person, 2026-12-06).
  Summarize's, Format SD's and Archive recordings' waits come back the same way, after a recording's outcome has replaced them; Scan files' comes back
  the same way, and its button, reading "Stop", is never disabled.
  The focus waits on Follow up beside it and goes back when the request ends. With no Wi-Fi or Gemini it is disabled too, the cause under
  "No transcript", a half line below it, its linked reason. Another recording's transcription disables it in the same way, as a cause: no focus comes back when it ends, and its reason is the line
  there, or "Transcribing…" in the box when the idea on show is the one (Components → Vibe check).
- **Done** — in words ("Done"), never a grey.

## Do's and Don'ts

- Do design every screen in its partial-refresh form first, and check it reads in black and white alone.
- Do show focus with the ring and what is chosen with an inversion — never one for the other, never a grey alone. The one exception is a focused menu row, which fills black as well as ringed (Exceptions → The menu row's focus fill).
- Do give every touch target 64 px, and every action a path by the buttons.
- Do let the buzzer answer a press before the glass does.
- Don't animate anything — no slides, fades, spinners or blinking cursors.
- Don't put words on the dark dither, or white words on any dither — a disabled control's words, in a sparse dither,
  alone sit lighter than their ground; don't rely on a 1 px line.
- Don't use a weight under 600, except `body` and `caption-regular` at 400, or a size under `caption`. A lighter weight breaks up at one bit a pixel;
  `body`'s 3 px strokes keep its gaps open (Typography → Face).
- Don't time anything to leave — but a toast's outcome, a password's last typed character and the hands-free save sheet (Exceptions).
- Don't trigger two full refreshes back to back — one full refresh's own time apart at the least.

## Focus and input

### Buttons and touch

- **UP and DOWN move focus, OK acts** — on every screen, including the overlays; anything touchable is reachable this
  way. The one exception is a control OK has opened for editing — a range slider, a roller, a text view being read: UP and DOWN
  are its own until OK closes it, keeping the change; the open look says so.
- **A page of facts is one stop** — UP and DOWN leaving it turn the page, OK on it ticks (Components → The kit → List view).
- **Holding OK records, on every screen** — OK is the AI button: a hold records and its release opens the save sheet. A hold never goes
  back or cancels; Back, Cancel and Skip on the glass do. The recording starts when the hold is taken, at 1 s, with no preview of the tile before it, and ends at its release or at 10 s.
  The footer's mic becomes the black tile while it runs, and a standing outcome toast goes; a standing wait stays, as it
  does for a press. A hold does nothing while a dialog, a sheet, the keyboard or the Sticky is open, or with no SD card.
  It does nothing while the card formats or recordings archive, nor while a recording is being written or a
  transcription runs; the last two sound `sound.error` at the 1 s, and the others make no sound. A save sheet that
  closes with no row chosen is Exceptions → The save sheet has no Cancel's.
  The one exception is the lock screen: locked, a hold does nothing. The hold's length, and how a hold is told from a press, a wake and power-off, are open (DESIGN → Open items).
- **OK pressed twice locks and unlocks**; locked, UP, DOWN, a single OK and a touch do nothing, and unlocking returns to
  the screen it covered. "Twice" is two presses 180 ms apart at most, the earlier firmware's window, and means something only with no
  dialog, sheet, keyboard or Sticky open: there a single OK acts at once, and everywhere else it acts 180 ms after its release, the first OK of a pair
  pressing nothing. Each press ticks except the second of a pair, which the lock or unlock sound answers (Motion → Sound). **Holding OK and UP together asks to turn FolloUp off**, from any screen, by key only: UP held while OK goes down opens
  the dialog "Shut down device?" with "Your device will power off. Do you want to continue?", Cancel and Ok, the ring on Cancel.
  The chord's own keys, still down, do nothing when released, and the chord does nothing while another dialog or the keyboard is open. Ok sounds the press's tick alone and the
  status bar shows the power mark (Components → Status bar); on USB, which keeps the board powered, it sleeps until a key (STICKY_HARDWARE_SPECS §5.3).
  A touch cannot open it.
- **While the SD card formats, nothing responds** — from Format in "Format SD card?" to the format's outcome, every key and touch is dropped
  with no tick, "Hey Sticky" starts no recording and the Sticky never sleeps. So nothing locks the Sticky, leaves Settings or opens over it (the
  person, 2026-12-28: "the user should not be able to navigate away from the page or be able to lock the screen until formatting is done").
  The wait says so: "Nothing responds." Once the card is asked to format, the Sticky waits for its outcome however long it takes, since a slow
  card and a stuck one look the same, and tells it with its toast and sound (the person, 2026-12-28: "Wait for the card"). A slow card keeps
  "About N seconds" past N: the glass cannot redraw while the card holds the shared bus (the person, 2026-12-28: "Leave it"). Only a format that
  never asked the card gives up, past three times its estimate and at least 2 minutes. The card is untouched, so it says "Couldn’t format the
  SD card. Try again." with its sound, and presses act again. The person, 2026-12-28: "It should fail and give up, show a toast and allow the
  user to ether try again or move on".
- **While recordings archive, nothing responds**, the same way — from Archive in "Archive recordings?" to its outcome (the person, 2026-12-30:
  "Blocking, like Format SD"). Its wait counts, "Archiving… 40 of 105. Nothing responds.", a step no faster than `motion.self-update`. Only an
  Archive whose wait never shows whole on the glass gives up, after 2 minutes, as "Couldn’t archive. Try again."
- **While the card is scanned, only Stop responds** — from Scan files to the scan's outcome (the person, 2026-12-30: "Yes, with Stop
  (Recommended)"). For the first second nothing is drawn and every press is dropped, and a scan that ends inside it shows its outcome alone. Then, in one
  refresh, the same button reads "Stop" and the wait counts "Scanning… 40 of 206", a step no faster than `motion.self-update`. Stop takes a press
  once "Stop" is on the glass: a tap on it, or OK with the ring on it; with no ring, UP, DOWN or OK first rings it and presses nothing.
  Every press away from Stop is dropped with no tick — a tap or a swipe elsewhere, UP and DOWN once it is ringed, the power chord — "Hey Sticky"
  starts nothing, and the Sticky never sleeps. A press on Stop ticks at once. OK draws no frame of its own, so the outcome is the next; a tap draws
  the pressed look first (Motion → Press). OK held on Stop ticks as it goes down, then stops nothing and records nothing. With the ring on Stop, the first OK
  of a double stops the scan. As a scan that showed "Stop" ends, an OK or a touch begun before the outcome's frame is whole does nothing on any control, so a press
  made at "Stop" never starts a new scan; UP and DOWN still move the ring.
- **Asleep, the glass keeps what it showed** — the screen stays unchanged, with the sleep mark added to the status
  row; the lock screen's clock, when locked. The Sticky sleeps in two stages (the person's, 2026-12-23), and never while USB is plugged in:
  after 3 minutes still and untouched it sleeps, the panel off and the glass keeping its frame with the sleep mark, and a key, a touch or picking the Sticky up wakes it —
  OK's waking press does nothing else, while UP, DOWN and a touch act as they would awake (the earlier firmware's), unless an outcome toast that arrived while it
  slept is waiting: then any waking press only wakes (Components → The kit → Toast). After 30 minutes it
  sleeps deeper, and only OK wakes it, and that press does nothing else. It never sleeps while a toast's outcome still
  has time to stand. The sleep waits for the toast to leave, and the 3 minutes count again from then (Components → The
  kit → Toast).
- **The first button press shows the focus ring and moves nothing**; the next moves it, and focus wraps at the ends of
  a list. With no ring on the glass — a screen just opened, a sheet or a dialog opened by touch, or after a touch — the
  first UP, DOWN or OK rings the focused control and moves and presses nothing; only the next acts, so the
  first OK never presses what the person cannot see is chosen. The press still ticks. When the focused control is off the
  glass, the first press rings the first control in view instead. A control open for editing takes its keys at once.
- **A touch shows no ring and drops the one showing, and shows its pressed look** — the ring is the buttons'; a finger's mark is the control's
  pressed look, never OK's or a hold's (Components → States → Pressed). The place stays: the next button press rings the control the finger
  last pressed, and walks on from there.
- **A press acts on the lift, on the control** — a finger that slides off what it pressed, past its hit area and
  `spacing.md`, presses nothing (WCAG 2.5.2). Lifting off a range slider that way leaves its value as it was when the
  finger went down; a lift on the track, or within `spacing.md` of it, lands the value there.
- **A held UP or DOWN walks on** — once held `motion.key-repeat-delay`, 600 ms, it steps again every
  `motion.key-repeat-period`, 500 ms, each step only once the last one is on the glass and no refresh is running, so the
  walk never runs ahead of what is drawn. Letting go stops it at once; no step is kept for later. Each step ticks, as a
  press does. A control open for editing steps its value the same way. OK never repeats: held, it is a hold, which records.
- **A swipe up or down on a list view, a section view or a text view turns one page, as DOWN and UP do** — on a section
  view a screenful less one row (Components → The kit → Section view). It is decided
  when the finger lifts: 64 px of travel (`kTouchSwipeDistance`, one target), or a flick at the end of a drag of 24 px or
  more. One swipe turns one page, however far or fast. A drag pulled back, or a finger that rested before lifting,
  places and turns nothing.
  Nothing follows the finger, the page behind never moves, and at either end nothing wraps (the buttons wrap) — the
  press's tick is the answer. A vertical drag that starts on a slider is the page's, never the slider's: the slider has
  no drag of its own, so the page takes it and the slider ignores the release after it. A horizontal drag lands the
  slider's value on lift, and the buttons do everything a swipe does (the thresholds and the rules as built are
  [INPUT §7](.agents/skills/input-and-feedback/references/input.md#7-touch-on-the-glass) and
  [§11](.agents/skills/input-and-feedback/references/input.md#11-the-firmwares-input-paging-and-swipe)).
- **A text input is a stop and its button the next, on a page and in the keyboard alike** — the field's ring alone, then the
  next move puts the ring on the button alone. On a page OK on the field opens the keyboard; in the keyboard OK on it
  does nothing but tick. The button is one press, no second level: OK acts; the keyboard's Cancel cancels it. The eye keeps
  the focus after it toggles; the cross empties the field and goes, and focus passes to the next stop.
- **The keyboard walks key by key** — UP and DOWN step through the stops in the order of the glass: the field, its button,
  every key from the left of row 1 to the end of the bottom row, Cancel, the action, and wrap. OK types the focused key, each
  key has the ordinary `spacing.stroke.focus` ring and none is open for editing.
  The keyboard opens on the first key, so typing starts at once; UP reaches the field.
- **An overlay takes focus when it opens and gives it back to what opened it when it closes** — with the ring if it wore
  one when the overlay opened, without if it did not; every overlay closes with Cancel or Back.
  The save sheet is the one exception: a row closes it (Exceptions → The save sheet has no Cancel), or, for a hands-free recording, its clock.
  A press or touch made while that sheet closes itself, until the closed sheet is on the glass, ticks and is ignored
  (Exceptions → The hands-free save sheet saves as Note).
- **Going back is on the glass** — a screen's Back, an overlay's Cancel, the carousel's Skip; a control open for
  editing closes with OK, keeping its value. Holding OK never goes back: it records.
- **A touch outside a dialog or a sheet is eaten** — the tick, and nothing else: no tap reaches the page behind and no drag
  moves it. A sheet has no drag, throw or handle: a swipe on its list turns a page, and its way out is Cancel, or for the save sheet a row.

### Hit areas

- **64 px, 6.9 mm, the floor for anything touchable** — above WCAG's 6.35 mm, the AA floor, though under the 9 mm a
  fingertip is comfortable with; a footer button, a list row, a key on the keyboard.
- **A text input's button is hit across a 64 px square** — the button, drawn 32 px, and `spacing.md` round it, so the
  square's right, top and bottom edges are the field's; the frame's left of it is the field's own hit area.
- **Indicators are no hit area** — page dots, a scroll indicator, a progress bar and a status block take no press; the
  page they say is turned by the buttons or a swipe.

## Accessibility

- **The interface implies its interactions; no screen carries running instructions** — a button looks pressable, a
  roller shows its neighbours, an open control has its heavier ring and, on a roller, an inverted middle row. A screen
  names things and says outcomes; it does not say which key does what. A closed device has no screen reader, and words
  on the glass do not stand in for one (EN 301 549 5.1.3.1 asks for speech or touch, not text).
- **No key legend or instructional text is ever drawn, on any screen** — "UP or DOWN steps", "OK keeps", "Hold OK
  cancels", "Tap each corner mark", "Press Listen" and their like appear in no footer, sheet, roller, dialog, empty
  state or caption. They appear in no mock and in no build, and not "until Help ships". That covers every screen: the sleep and power-off screens and the kit page included, whatever their audience. This is an
  embedded device, not a web page: an accessible name is never drawn as on-screen text. Where the kit's code draws a
  legend today, that is a defect to remove, never a precedent to copy. The one exception is Welcome, the onboarding
  carousel: it teaches the keys and the device like an instruction manual, in plain steps, and only there. A screen
  states what is true — "Asleep", "Turns on in 60 s", "No tap yet" — and never which key or gesture does what.
- **The key conventions are taught once** — UP and DOWN move or step, OK presses, holding OK records, held keys repeat,
  the first press shows the ring and moves nothing. The rule is to teach them once, at first run in the Welcome
  carousel, and keep them on one Help screen, always in the same place (WCAG 3.2.6). No other screen restates them.
  The product's Welcome is built over the model (`components/folloup/welcome.cpp`): six cards, opened at the first run and from
  Settings' Setup guide, with no Help screen yet.- **No hint stands for an interaction, unusual or not** — the person's decision: there are no allowed hints. The leaving
  screens say what is true, such as "Asleep" and "Off", and never which key wakes the board; an
  empty state names what is empty and never how to fill it. Welcome alone teaches a key or a gesture.
- **WCAG 2.2 AA where it applies, and EN 301 549's closed functionality where the hardware allows** — the device has
  a buzzer and no speaker, so it cannot speak, and a person who cannot see the glass is not served today. What is not
  met is declared in the conformance table below, not worked round.
- **Every outcome in words, and the ones Motion → Sound lists in sound too** — a success, a failure, a wait and a
  recording's start and stop each have words on the glass, and so has a status line's news, in the band a screen that
  can get it reserves. Sounding today: every press's tick; the end of a list, text view, section view, pager, slider, carousel, roller and timeline; a recording's
  start and stop and its failure; and a status line's or a toast's success and failure — reading the card's, on the bench. A wait's sound
  is an open item, and the product's own outcomes — a capture saved, a sync — have none until they exist. A setup page
  write sounds on the Sticky with its words on the page, not the glass (Exceptions → A setup page write sounds on the
  Sticky).
- **The status line is a fixed band under the title, not near the focused control** — it keeps a ring from being covered
  (WCAG 2.4.11), and what a control did is also in place. The toast does not: it covers what is under it until it leaves (a wait at its outcome, an outcome after 5 s or at the next press), rings
  included (Exceptions → The toast covers what is under it).
- **A page of facts has a stop, so the keys reach every page** — WCAG 2.1.1; the ring is the ordinary one, black on
  white at 21 : 1, round the page, never covered by the status band above or the footer below (2.4.7, 2.4.11).
- **Contrast** — DESIGN → Colors → Contrast floors, on both refreshes.
- **Text size** — nothing under `caption`; a larger text setting that steps every role up one is open.
- **No time limits** — no control or entry times out but a hands-free recording's save sheet (below). A recording has limits: a clip stops at 10 s, held or not
  (`recording_service::kMaxRecordingMs`; Focus and input). A hands-free recording also ends after 1.5 s of pause once speech
  is heard, or after 4 s with no speech (`record_rules.h`'s `kPauseMs` and `kLeadInMs`; FOLLOUP_UI_PORT §20). Three things leave on a timer:
  - a password's last typed character, which is feedback and loses nothing when it hides (Exceptions → A password's last character);
  - a toast's outcome, 5 s after it shows, a declared exception (Exceptions → The toast's outcome leaves by itself);
  - a hands-free recording's save sheet, which chooses for the person. 5 s after it shows, or after the last press or touch, it saves the clip
    as a Note. It does not meet WCAG 2.2.1, and is a declared exception (Exceptions → The hands-free save sheet saves as Note).
- **Flashing** — a full refresh is rare and never repeated back to back; whether one counts as more than three flashes
  a second is open.
- **Plain language** — one task per screen, and a destructive action asks first in a dialog.
- **Sleep never loses work** — the device does not sleep while an overlay, a typed entry or a recording is open, except
  on a low battery, when it says so in words, keeps what is open, and then sleeps.

### Conformance

Ratings, in the style of an accessibility conformance report (VPAT 2.x): Supports, Partially supports, Does not
support, Not applicable, with a reason on every row. A closed device is rated by WCAG2ICT and EN 301 549 clause 11.

| Criterion | Rating | Reason |
| --- | --- | --- |
| WCAG 1.1.1 Non-text content | Partially supports | Icons and marks have visible words or are conventional; no programmatic or spoken alternative exists on a closed device |
| 1.3.1 Info and relationships | Partially supports | Structure is shown by titles, groups, the ring and the chosen inversion; it is not exposed programmatically and there is no audio |
| 2.4.2, 2.4.3, 2.4.6, 2.4.7, 2.4.11 | Supports, with one declared exception | A title on every screen, one focus order, descriptive labels, a ring on every stop never covered by a pinned bar (ACCESSIBILITY §5, FOCUS §6); the toast alone covers what is under it, until it leaves (Exceptions → The toast covers what is under it) |
| 2.2.1 Timing Adjustable | Partially supports | No control or entry has a time limit but a hands-free recording's save sheet. A recording stops at 10 s, and a hands-free one after 1.5 s of pause or 4 s with no speech, with no setting to lengthen either (Accessibility → No time limits). A toast's outcome leaves 5 s after it shows, with no setting to turn it off or lengthen it (Exceptions → The toast's outcome leaves by itself). A hands-free recording's save sheet saves as Note 5 s after it shows, or after the last press or touch, with no warning or setting (Exceptions → The hands-free save sheet saves as Note) |
| 1.3.3 Sensory characteristics | Supports | Keys are named ("UP", "OK"), never by their position or shape |
| 2.5.1, 2.5.2, 2.5.7, 2.5.8 Pointer inputs and target size | Supports | Every gesture has a key alternative; a touch target is at least `spacing.target` |
| 3.3.1 Error identification | Partially supports | An error is said in words on the glass; there is no spoken form (EN 301 549 5.1.3.15) |
| 3.2.6 Consistent help | Partially supports | Optional; one Help screen is planned and not built |
| 2.5.3 Label in name | Not applicable | There is no programmatic name; the visible label is the name |
| 3.3.2 Labels or instructions | Partially supports | Every input has a label, and no screen but Welcome draws an instruction (Accessibility, above). Welcome is built and teaches the conventions once, on the glass; Help is not built; no key legend or hint is drawn elsewhere |
| 4.1.2 Name, role, value | Not applicable | Closed software with no assistive technology (EN 301 549 11.4.1.2.2); state is drawn |
| 4.1.3 Status messages | Not applicable | EN 301 549 11.4.1.3.2; the status line and its sounds are good design, not a claim |
| EN 301 549 5.1.3.1 Non-visual access | Does not support | No speech or tactile output; the buzzer sounds event tones only, with no labels. 5.1.3.2 to 5.1.3.16 follow: not applicable |
| EN 301 549 5.1.4 Closed functionality: text size | Partially supports | The smallest role is `caption`, 26 px; the visual angle at a stated viewing distance is not computed (Open items → The viewing distance) |
| EN 301 549 5.1.5 Visual identification of audio | Partially supports | Every outcome sound has words on the glass, but a setup page write's, whose words are on the page (Exceptions → A setup page write sounds on the Sticky). A press's tick and the end-of-list double tick have nothing on it (Open items → A press answered without sound) |
| EN 301 549 5.5.2 Identification of controls | Partially supports | The three keys are found by touch; the touch screen and the AI button's role are not |
| EN 301 549 5.7 Key repeat | Does not support | A held UP or DOWN repeats after `motion.key-repeat-delay`, 600 ms, then every `motion.key-repeat-period`, 500 ms, and neither can be adjusted or turned off (Open items → A setting for the keys' repeat) |
| Section 508 402.2 Speech output | Does not support | A display screen with no speech output; not a status-indicator-only screen |

## Exceptions

A value off these tokens is argued here — what, where and why — before a screen uses it.

### The kit page

`tests/host/kit_page.cpp` — a fixture drawn only on the host, for the screen audit and the `ui-designer`; no firmware builds
it and no screen of FolloUp's is one. It adds the routes `kit`, the page, and `kit.status`, a "Storage" page whose title has
the status line under it.

- **What:** the page keeps these outside the rules.
  - **The UI kit page:** it shows every widget of the kit live, with each state beside the others, on one long page.
  - **The title bar and its own Back footer:** it stands on a white `title-bar` and keeps its Back in a footer of its own,
    with no global footer and no device status bar; the audit reaches it by route.
  - **Scrolling by pixel:** the page scrolls by pixel, with no animation, momentum or overscroll.
  - **Focus stops for reaching a sample:** the art specimens — the wordmark and the six illustrations, which are no control on
    a screen — are each a focus stop, so UP and DOWN reach them.
  - **Coming into view:** each focused widget comes into view at once, as on every screen that scrolls
    (the theme's `ui::ShowWhenFocused`).
  - **Paging inside the page:** the list view and the text view on the page still turn pages, as they do everywhere; only the
    page that holds them scrolls.
  - **The buzzer's sounds beyond the nine, outside the page:** the console's `sound band`, held pitches across the band.
- **Why:** the page shows every widget and its states beside one another for the person to judge on the host's frames, more
  than one page holds, so Nothing animates, A screen takes a role, Content turns by page and Nine words cannot hold there.
- **Where it stops:** a size that matches a token uses the token; text, colours by role, focus and hit areas follow
  this file; nothing outside `tests/host/kit_page.cpp` uses the exception. The page shows every button variant with words,
  so it is outside the two-boxed-buttons and Z rules (Components → The kit); a FolloUp screen is not.
- **Not this exception:** A `touch-exception` marker in `components/widgets` is the touch check being told that a line
  keeps a rule of this file by a way the check cannot see. Two cases: no momentum and a claimed band, which is how a swipe
  turns one page and nothing scrolls by pixel (Layout → Paging). And no pressed look for a row of a sheet or list view
  or a field (Components → States → Pressed). The
  line follows the rule; it spends no value off the tokens, so none of it needs arguing here.

### The icon button

The deck's lone glyph on a button, and the toggle with a glyph for each state.

- **What:** a glyph with no word beside it, on a square button `spacing.target` a side — drawn and hit alike, never a
  smaller glyph in a padded hit area — against Components → Icons' "a meaningful icon always has its word beside it"
  and Voice & Content Strategy → Labels and states' "a button names what happens".
- **Why:** the deck's kit has it — a Back in a bar, a player's controls — where a word would crowd a row that holds
  little else, and these glyphs are widely understood conventions, so the shape is the name. The device has no screen
  reader (DESIGN → Accessibility), so what the glass shows is a button's only name. The exception holds only where the
  glyph alone is that name. The focused icon button's action is told in words where a screen has room, such as its
  title or status line. The keyboard has none, and its eye and cross are known by their glyphs alone.
- **Where it stops:** a closed set, which grows only here —
  - Back (an arrow pointing left), and Close (a cross), which only dismisses what holds no unsaved work, such as a
    notice. Close never deletes, and an overlay still closes with Cancel or Back (Focus and input → Buttons and touch).
    One use is the exception: a text field's clear, the cross inside a field's right end, empties that field. It is the
    one deleting use of Close (the person's decision), never the only way, since the keyboard's Delete is the other.
    Every Close and every clear draws the one 30 × 30 cross, cut at the chevrons' weight (Components → Icons);
  - Show and hide, the eye, an icon button inside a password field's right end, two glyphs showing the action, not the
    state — the open eye while the text is hidden (a press shows it), the slashed eye while it shows — unlike the sound
    toggle, which shows its state; the field itself shows the state (bullets or letters);
  - Play, Pause and Stop;
  - sound on and off as a toggle's two glyphs: the glyph shows the current state, never the action a press takes, and
    the state is also in words beside it (Components → Toggle);
  - Settings, Wi-Fi, Time, Sticky and Home — the global footer's five `nav-tile`s, each naming a destination by its glyph alone (the
    person's decision, 2026-11-29): a cog, the signal with a gear, a clock, a note and a house, one meaning each, never anywhere but
    the footer (Exceptions → The global footer's tiles). The mic beside them is no icon button (Exceptions → Status glyphs without a word);
  - Previous and Next, two chevrons, the Sticky card's foot (the approved Sticky draft): they step through its follow-ups and wrap, one meaning each,
    never anywhere but the Sticky. Next is the black action, Previous tonal; they stand `spacing.step-gap`, 12 px, apart with their rings 4 px clear
    (Exceptions → The Sticky's card);
  - Delete (a bin), Refresh (the refresh glyph), Follow up (a check) and Transcribe (the Gemini star), Vibe check's foot (the approved Vibe check draft): one meaning each, never anywhere but
    Vibe check. Delete never acts alone: it opens the dialog that asks first. Delete and Refresh are tonal; Follow up is the black action, or tonal beside Transcribe, the black action
    of an audio-only idea. They stand `spacing.step-gap` apart (Components → Vibe check).

  An icon button inside a field is the one drawn smaller than its hit area, against "drawn and hit alike": a 64 px button
  and its 8 px ring cannot sit inside a 64 px field with white between them and the outline. It is drawn 34 px, the
  smallest square that holds the eye whole, 34 × 30 of ink (the person's D, 2026-12-22). 34 is `spacing.xl` and
  `spacing.stroke.hairline`, the eye's own size and not a token. It is square (`rounded.none` on a field of
  `rounded.xl`), and hit across the `spacing.target` square at the field's right end, itself and `spacing.md` on every
  side. Only the cross and the eye take it.

  Disabled, it is the light-dither tile with its glyph in `text-disabled`, in all four variants alike, and the reason in
  words beside or under it.

  Any other glyph has its word beside it. Each glyph means one action everywhere; it is never the only way to a
  destructive action, nor a dialog's action. In every other way it is a button — the focus ring, a variant from
  Components → Button, no stroke under `spacing.stroke.hairline` — and a toggle's state is never a grey alone.

### A password's last character

A masked field shows the last character typed in the clear for a moment, and then a bullet.

- **What:** the last typed character of a password field shows in the clear for `motion.password-reveal`, 1500 ms, and
  then becomes a bullet, one redraw by a timer. That goes against Motion → Waits and things that update on their own
  ("nothing updates on its own faster than every 5 s"). It is one of the three timed leavings that Accessibility → No
  time limits allows, and that Do's and Don'ts' "don't time anything to leave" names.
- **Why:** the key-by-key walk gives no other proof of what was typed, and a wrong character costs five to nine refreshes to
  find and fix; BYTE-90 does it, with LVGL's own password show time of 1.5 s (the person's decision, superseding the
  keyboard's earlier "no last-character reveal"). The eye shows the whole password at any time, so the timer hides nothing the
  person cannot ask for.
- **Where it stops:** a masked field only, its last character only, once per character and never repeating. The time ends
  at once on the next typing press, Delete, the eye or the keyboard closing. No other word or message leaves on a timer
  but a toast's outcome (The toast's outcome leaves by itself) and a hands-free recording's save sheet (The hands-free save sheet saves as Note). It is feedback and not a limit on a task: nothing the
  person needs expires (WCAG 2.2.1). The hide is no press: it counts none toward the partial limit (Motion).

### The unlit bars of the signal glyph

A Wi-Fi network's signal shows every bar of the glyph, the lit ones black and the unlit ones in the light dither.

- **What:** the unlit bars of the signal glyph are dithered strokes — the light dither on the white page, the dark dither on
  the inverted row — against Colors → The four levels' "Text and lines are never dithered".
- **Why:** the count of lit bars carries the signal, so the unlit bars are decorative and meet no contrast floor; they say
  how much is missing by being faint, as the deck's `wifi_indicator` shows a quiet tint under the lit part, and at one bit the
  only quiet is a dither. A 3 to 4 px arc in a dither is a dotted band — faint on the glass.
- **Where it stops:** the signal glyph on a network row and a network line, and nowhere else; its unlit bars read as faint grey strokes on a V1.0 and a
  V2.0, so there is no outline and never another grey.

### The signal glyph without a word

A Wi-Fi network's signal is shown by its glyph alone, with no "Strong", "Fair", "Weak" or "None" beside it.

- **What:** a glyph with no word beside it, against Components → Icons' "a meaningful icon always has its word beside it".
- **Why:** the bars' count and the unlit bars in the light dither are the reading — three lit bars are strong, none lit is no
  signal — as the signal glyph is on every phone and in the deck's own list. A word under it costs the name 32 px of room (the name
  takes 21 characters instead of 19), and the row's facts line already says the state in words ("Connected", "Locked", "Open").
- **Where it stops:** the signal glyph on a network row and a network line, and nowhere else; a signal that must be read in words, say on a screen
  of its own, says them.

### The check and the lock without words

A Wi-Fi network line's check and padlock stand without their words "Connected" and "Locked".

- **What:** two glyphs that carry meaning with no word beside them, against Components → Icons' "a meaningful icon always has its word beside it" — as the signal glyph does (above).
- **Why:** the person's ruling (2026-11-30) for five networks a page on one line each. The line's room goes to the name, and a word beside each mark would cost it about 200 px. The check and the lock
  are read on every phone and in the earlier firmware's own list.
- **The other sign:** the chosen network is the inversion, the one in use carries the check, and the lock's shape is the padlock; the marks are never the only sign of the chosen row.
- **Where it stops:** the network line, and nowhere else.

### A long network name's pages

A network name too long for its line pages by whole words while its row has the focus ring, a step every `motion.self-update`, one pass.

- **What:** text that changes on its own timer in place, against Motion's "nothing animates". It is the one thing on the screen that moves, a step of the name, with no scroll by pixel.
- **Why:** the person's ruling (2026-11-30): a long name on an unfocused row is a plain cut, and it shows in full when focused ("Looks good", on the motion study). A focused row has the ring, so the
  person is reading it. Each page is whole words with "…" at a cut, so no word is ever half drawn. Each step is a partial refresh of one row, every 5 s, and the pass ends on the first page: the name does not move
  for ever, and nothing the person needs expires (WCAG 2.2.2: the pause is the focus moving off, which puts the plain cut back).
- **Where it stops:** a network line with the ring on it, and nowhere else. A press on the row starts its pass again from the first page.

### The select sheet's check alone

The chosen option of a select sheet is marked by the check, without its word.

- **What:** a glyph with no word beside it, against Components → Icons' "a meaningful icon always has its word beside it".
- **Why:** an option may run to two lines and 20 characters a line, and the row has no room for a word as well. The chosen row
  is also the inversion, so the check is never the only sign of the state.
- **Where it stops:** a select sheet's chosen row, and nowhere else.

### The rollers side by side

A row of rollers stands `spacing.sm`, 8 px, apart, so their rings touch and an open ring overlaps its neighbour's outline.

- **What:** two rollers 8 px apart. A focused ring is `spacing.stroke.focus`, 4 px, `spacing.focus-offset`, 4 px, outside the
  roller, so it reaches the next roller's outline and no more; an open ring is `spacing.stroke.edit`, 6 px, and overlaps the
  next roller's outline by 2 px. Both are against Layout → Spacing's "focus stops sit `spacing.md` apart or more".
- **Why:** three rollers, a time or a date, must share the 432 px of the content with room for their values: at 16 apart each is
  about 133 px wide, and at 8, 139 (the person, 2026-11-30: the width is worth the rings touching and overlapping).
  Only one ring is drawn at a time, and the open one is the heavier, so the one the buttons are on is never in doubt.
  A row of three sets the widths itself, 139, 138 and 139: the odd pixel goes to the outer two, so the third roller's left edge stays at the draft's x
  (Time's rows). The kit's flex share would give it to the second; the kit's flex is unchanged.
- **Where it stops:** rollers in one row, as Time's two rows of three; nothing else sits under 16 from another stop.

### The roller's neighbour rows

A tap on the row above or below an open roller's value has a hit area under the 64 px floor.

- **What:** the neighbour rows are 32 px, and a tap reaches `spacing.xs`, 4 px, beyond the roller's edge, so each takes a tap across
  36 px — against Focus and input → Hit areas' "64 px for anything touchable" (the person, 2026-11-30). The middle row, which a tap keeps,
  is 48 px, drawn and hit as drawn.
- **Why:** the roller is a control of 112 px, far over the floor, and its rows are positions inside it, not controls of their own. The
  same steps are UP and DOWN, or a swipe, which WCAG 2.5.8 accepts as an equivalent. 36 px is above its 24 CSS px, 36 panel px at 235 ppi.
  The 4 px reach falls into the gap under the name and the one between two rollers, where each roller takes half of the 8 px and none
  overlaps another.
- **Where it stops:** the roller's neighbour rows, and nowhere else.

### Time's gap above Save

The gap between Time's date row and Save is 20 px.

- **What:** 20 px, off the spacing scale, under the rows' `spacing.lg`, 24, and over `spacing.md`, 16, which stops keep between them. The
  date row's rollers end at y 603 and Save stands at y 624.
- **Why:** the 26 px scale's 32 px `caption` lines push the time and date rows down, 16 and 24 px against the draft, while Save stays `spacing.xl`
  over the footer's tiles, where the person put it ("Don't move the button up, leave it where it was"). The person accepted the gap that is left
  (2026-12-07, "Accept 20 px").
- **Where it stops:** Time, between the date row and Save.

### Time's Sync off with no reason in words

With no network joined, Time's Sync is disabled, and the status bar's Wi-Fi mark is the only cause the screen shows.

- **What:** Sync in the disabled face, with no `caption` under it and no linked line. The bar's not-connected or Wi-Fi-off
  mark changes in the same partial as Sync's face. A touch on it gets the tick alone; the keys step over it.
- **Why:** the person decided Sync is disabled offline ("sync with no wifi saves nothing, should be diabled button") and that a
  disabled element answers no tap ("yes no tap on disabled elements", 2026-12-25). Time has no room for a line: the gap over the
  buttons is 20 px, under a 32 px `caption` line, and a toast would cover both buttons.
- **Where it stops:** Time's Sync while no network is joined. Every other disabled control keeps its reason in words.

### The global footer's tiles

The footer's five `nav-tile`s stand `spacing.sm` apart, so each focused ring touches its neighbour's edge, and their face is `chrome`, which has no 3 : 1 edge.

- **What:** tiles 64 px square 8 px apart. A ring is `spacing.stroke.focus`, 4 px, `spacing.focus-offset`, 4 px, outside its tile, so
  it reaches the next tile's edge and no more — against Layout → Spacing's "focus stops sit `spacing.md` apart or more" (16).
- **Why:** the earlier firmware's footer is six 64 px boxes 8 apart in 424 px; at 16 apart the mic's box and the five tiles need 464 px
  of the 448 the content leaves (the person, 2026-11-29, who took the old footer back). Only one ring is drawn at a time, whole, over the
  neighbour's edge and not over its glyph, so the one the buttons are on is never in doubt.
- **The face's edge:** A tile's fill is `chrome`, not `band`. The staggered eighth averages `#F0F0F0`, which is 1.14 : 1 against the white page
  where `band` is 1.31 : 1, under WCAG 1.4.11's 3 : 1, as `band`'s own is (the person, 2026-12-01, who chose the paler tile and accepted its
  edge, with no outline). The face is not the part that identifies a tile, as a track's edge is not one ([CONTRAST §2](.agents/skills/design-system/references/contrast.md#2-contrast-pairs)): the black glyph does,
  18.4 : 1 on the face, the ring when focused, 21 : 1, and five tiles at fixed places in a row. A tile's extent reads at arm's length on a V1.0 and a V2.0, with no moiré,
  and the count badge's pill, 48 by 32 even for one digit with a 3 px first step, reads as a pill at 235 ppi
  (the person, 2026-12-07, "Both look right"; FOLLOUP_UI_PORT §3).
- **Where it stops:** the global footer's five tiles, and nowhere else.

### The chrome on a greyscale refresh

The status bar's and the footer tiles' fill is a sparse dither, and a greyscale full refresh reads it as white.

- **What:** `chrome` is `scale.sparse.eighth-diamond`, one of the sparse codes whose top two bits are level 3, so on a greyscale refresh the bar and the
  tiles have no fill. Their words and glyphs stand on the white glass, 21 : 1, with the keyline invisible. `band`, which it replaces on the bar and the tiles,
  is the panel's true level 2 there.
- **Why:** the person chose the lighter chrome (2026-12-01) and accepted this. No screen draws a greyscale refresh, so nothing visible is lost ([STICKY_EPAPER_WAVEFORMS §3.7](docs/STICKY_EPAPER_WAVEFORMS.md#37-the-refresh-policy-what-counts-what-draws-full-what-waits)). Every pair holds: black words on white are 21 : 1, higher than on the dither.
- **Where it stops:** the status bar and the footer's tiles, and a screen that one day draws an image in a greyscale frame knows that its bar reads white there.

### Status glyphs without a word

The status bar's glyphs and the footer's mic carry no word beside them.

- **What:** the Gemini star, Wi-Fi, battery, power and sleep glyphs, and the mic, each a glyph alone — against Components → Icons' "a meaningful icon
  always has its word beside it" — as the signal glyph is (Exceptions → The signal glyph without a word). The battery has its percentage
  beside it in words.
- **Why:** each is a status the glass shows at a glance, a conventional shape; none is a control, so no press depends on knowing it.
  Each is no stop and takes no press, so the exception to a button's name does not apply, and what it says is repeated where it matters:
  a banner says there is no card, and Settings and Wi-Fi say the rest.
- **Where it stops:** the status bar's set, the power and sleep marks included, and the footer's mic.

### The count badge

A count on a row is a black pill with white digits.

- **What:** `components.count-badge` is the `badge` colour, black, a `rounded.full` pill with `text-on-fill` digits, `spacing.2xl` wide at least so a lone digit is a pill and never a circle
  (the person, 2026-12-01: "keep the badges a pill shape even when there's 1 digit, right now it looks like a circle"). It goes against Colors' "inversion means chosen".
- **Why:** it is a figure, never a state: it says how many, on a row that is itself white; black is the earlier firmware's, the person's
  choice (2026-11-29: "the badges should be black"). White on black is 21 : 1. It is no stop and nothing says it is chosen.
- **Where it stops:** a count at a menu row's right end, and nowhere else; a chosen row is still the inversion.
- **On a focused menu row** it inverts with the row (below): a white face, `text-on-fill`, with black digits, 21 : 1, inside a
  `spacing.stroke.hairline` border in the badge's own black, which the black row swallows, so the visible white is the pill less 2 px a side, radius 14.

### The link's pressed box

A pressed link's black box is drawn `spacing.xs` larger a side than the link, and moves nothing.

- **What:** the link (`MakeLink`) has no padding — its box is its words' own, so a black face the size of the box would clip the letters' edges. Its
  pressed look (`pressed-fill`) draws the black `spacing.xs` (4 px) beyond the box on every side, drawn only: the layout, the hit area (`LinkReach`) and the ring do not change.
- **Why:** the words need room round them to read as white on black; padding the link would change its layout on every screen that has one.
- **Where it stops:** the link's pressed look, and nowhere else.

### The menu row's focus fill

A focused row of Home's menu list is black with white words, and the focus ring stays round it.

- **What:** `surface-chosen` under `text-on-fill` on the one row that has focus, `rounded.lg` (12 px), in `components.menu-list` only — against
  Colors' "inversion shows what is chosen or on, never focus" and "show focus with the ring and what is chosen with an inversion — never
  one for the other". The ring is kept: 4 px, 4 px out, black on the white glass, so focus is still a shape and the fill is a second cue,
  never the only one. The divider beside the row sits under the ring, as always, and never shows inside it. Fill and ring both follow the
  keys' focus (`LV_STATE_FOCUS_KEY`): a touch drops both.
- **Why:** the earlier firmware's selected row is black with white words (`menu_item.cpp`), the person's own look (2026-12-01, on mock 6: "a
  focus on a home page menu item should also make the menu item black like the original firmware", and *also*, so the ring stays). A menu row
  has no chosen state — each is a destination, one press opens it — so the inversion cannot be read as "chosen" there; that is what made the
  rule necessary elsewhere. White words on black are 21 : 1 on both refreshes, and the badge's black digits on its white face are 21 : 1.
- **Where it stops:** the menu list, and nowhere else. A kit list row, a network row, a select sheet option, a segment or a chip inverts to
  say *chosen*. A focus fill there would make a focused row read as chosen, and a focused chosen row look like an unfocused one but for
  the ring. A card, a chip or a tonal button stands on a dither, where white words never stand. The ring stays on every stop and stays the one
  focus cue the whole kit shares.

### The dithered row divider

A menu's rows have a dotted rule between them.

- **What:** `components.row-divider` is the light dither, `spacing.stroke.hairline` high — against `divider`'s solid line, which is
  `text-secondary`, black on every product refresh.
- **Why:** the earlier firmware's rows are separated by a dotted rule, and the person kept it (2026-11-29). It carries no meaning and
  nothing is drawn on it. It lies under the stroke of a focused row's ring (the gap's two rows share the band the ring covers), so it is
  never seen inside a ring.
- **Where it stops:** the menu list's rows and the rules between Settings' Wi-Fi and Access point rows and between its Mic and Wake word rows (the
  kit's `Dither` rule), and nowhere else.

### The port's side margin

Home's content stands `spacing.port`, `spacing.md`, 16 px, from the glass's sides, not `edge`, 24; so do Follow-ups', Summary's, Vibe check's, Details' and the
Sticky card's. `spacing.port` is the
token that names it, an alias of `spacing.md`, and a screen's column takes it by `widgets::SideMargin::kPort`.

- **What:** the content column of Home is 448 px wide, against Layout → Spacing's "the screen's side margins are `edge`".
- **Why:** it is the earlier firmware's own margin, which the five rows, the tracker, the banner and the footer's tiles are drawn to
  (the person, 2026-11-29: the old structure is the structure). Settings keeps 24 (the person, 2026-11-30). Follow-ups' title and day headers
  stand at 16 with Home's, and the Sticky card stands 16 from the glass's sides (the approved drafts).
- **Where it stops:** Home, Follow-ups, Summary, Vibe check, Details and the Sticky card, as `widgets::SideMargin::kPort` and
  `TitleSpot::kPort` give it; Settings, Wi-Fi, Network details, Time, Welcome and the kit page stand at `edge`.

### The empty-state pin

The pin on the empty Follow-ups page and the empty Sticky page is cut at a 64 px art box.

- **What:** the pin glyph at a 64 px art box, 42 × 56 of ink, with strokes about 6 px.
  - The box is against the glyph boxes the kit has: `spacing.icon`, 44; `spacing.status-glyph`, 32; the padlock's 31.
  - The strokes are against Components → Icons' "one stroke weight, 4 px" (the person, 2026-12-01).
  - `make_marks.py` cuts it as its own box, `PIN_EMPTY`, as it cuts the padlock's `LOCK_SMALL`.
- **Why:** the person chose the larger pin for both empty states (2026-11-29, asked again 2026-12-02): an empty page has one mark and one line, and a
  44 px pin reads small beside them. It is a decorative mark, no control, and carries no meaning the line beside it does not, so the weight is no
  contrast or target matter.
- **Where it stops:** the pin on an empty page, and nowhere else. To-dos' approved empty state draws its task-start mark at 64 too, so the
  exception is for the empty-state mark, and each glyph is named here before it is cut (To-dos' is below).

### The timeline's rail

A day's rows stand beside a rail in the light dither.

- **What:** a line `spacing.stroke.hairline` wide in `band`, against Colors' "lines are never dithered".
- **Why:** the approved timeline (the person, 2026-11-29) draws the rail as a quiet thread that groups a day's rows without the weight of a black
  rule; it shares the dithered row divider's exception. It is decorative and carries no meaning: the day's header and the rows' order say it.
  None stands on the timeline's last day.
- **Where it stops:** the timeline's rail, and nowhere else.

### The timeline's row

A recording's row is `rounded.md`, 81 px high, and 12 px from the next, beside the kit's `rounded.lg` rows.

- **What:**
  - `timeline-row` is at `rounded.md` (its ring 16 outside, 12 inside), against `list-row`'s `rounded.lg` and the kit's 20 and 16.
  - It keeps `spacing.sm` to the ink on every side, so it is 81 px high — 8, the record line's 32, `spacing.xs`, the words' ink to its descenders, 8 —
    against `list-row-height`'s 80.
  - Rows stand `spacing.step-gap` apart, against `item`'s 16.
  - The day header is black, neither the kit's chip nor a stop.
  - The transcript's one line is cut at 22 characters.
- **Why:** the approved timeline (the person, 2026-11-29) draws it so: four rows and two headers fit a page, the ring clears the rail by 8, and the
  rows read as one thread. The row is 81 high because the transcript's line is 32 and its ink runs 29 down to the descenders: 8 + 32 + 4 + 29 + 8.
- **Where it stops:** the timeline's rows and headers; the kit's other rows keep `rounded.lg`, and whether they move to `md` is the person's (open).

### Glyphs without a word on a follow-up

The record line's transcript and audio glyphs carry meaning, and the pin carries none, with no word beside them.

- **What:** a glyph with no word beside it, against Components → Icons' "a meaningful icon always has its word beside it".
- **Why:** the line holds a time, a length and a tag, and a word for the glyph would crowd it. The row's name says it (the transcript glyph "Transcript",
  the audio glyph "Audio only"), and the line below is "Transcribing…" or "No transcript" where there is no transcript, so the glyph is never the
  only sign. The pin is decorative: every row is a follow-up.
- **Where it stops:** the record line on a timeline row and on the Sticky card, and nowhere else.

### The Sticky's card

The Sticky overlay is a floating card with an edge in a dither and a foot of two icon buttons 12 px apart.

- **What:**
  - The card's edge is `band` at `spacing.stroke.hairline`, against Colors' "band, never an edge".
  - Previous and Next stand `spacing.step-gap`, 12 px, apart, against `item`'s 16 between stops. The rings, 4 px wide and 4 px out, stay 4 px clear.
  - The words' box stands 48 over the foot: the card's inset and 28 spare, the 13th line the last whole one.
  - The words' box stands `spacing.step-gap` under the record line, under the 16 to 24 a group asks.
- **Why:** the person approved the card's light-dither edge, over elevation 3's offset and keyline (the approved Sticky draft, mock 5); two buttons and Close
  need the card's 408 px with the words' room; the 28 px spare is what a 30 px line costs when a whole line must fit.
- **Where it stops:** the Sticky card.

### The toast's marks

A toast carries one of three marks, the person's own art, against Components → Icons' one meaning for each glyph: the cross is Close and is not a toast's mark.

- **What:** three marks beside the words, each centred in the 32 px mark slot by its ink, with `spacing.step-gap` (12 px) from the slot to the words. A wait and an info draw the
  info mark, a circle with an i. A done draws the task mark, a circle with a check. An error draws the warning, a triangle with an exclamation mark. `make_marks.py` cuts
  the person's three PNGs by name at the 32 px art box, with ink where the alpha is at least 16 of 255 (`TOAST_COVER`; the person's "Heavier cut" of their weight-600 art, 2026-12-25).
  Trimmed, they are info 28 × 28, task 28 × 28 and warning 28 × 25. So 2 px of the slot stand either side, and the ink is 14 px from the words. The sizes follow the art:
  replacing the PNGs re-cuts them.
  The strokes run 3 to 4 px, and the warning's exclamation stem 2 px, the floor.
- **Why:** the person chose them (2026-12-25): the three kinds read apart at arm's length by their shapes, and the cross is Close alone. The info kind and its mark go on the toasts that tell the thing asked for is done, not that it worked: "Disconnected from" a network,
  "Forgot" a network, "Recording discarded" and "Gemini key deleted". An info sounds `sound.success` (the person: "Info icon, success sound").
- **Where it stops:** the toast. The check and the cross as controls stay Save and Close.

### The toast covers what is under it

The toast floats over the page and covers whatever stands under it — content, controls and their rings — until it leaves: a wait when its outcome replaces it, an outcome after 5 s or at the next press.

- **What:** a focusable control, or part of its ring, can be hidden by the toast while it stands, against the kit's rule that a ring is never covered by anything
  pinned (Accessibility; WCAG 2.2's 2.4.11). On Summary the toast stands over the view's last lines and its ring's lower edge, 26 px type and nine lines
  with no room spared for it. On Vibe check it stands over the foot's buttons. A focused control the toast stands over, or whose ring it reaches, is not focused while
  it stands, unless it is open for editing. The toast takes the ring off it as it comes and keeps its place. It gives the ring back to the same control in
  the refresh that takes the toast away
  (the person, 2026-12-06; 2026-12-27: "while the toast is up no ring is shown because button is no longer focused until the toast hides the button gets refocused").
  A button that takes an outcome away only rings that control and presses nothing. A finger takes the ring as it does anywhere, so none comes back after a touch.
  A wait stays, and a press shows the ring over it. On
  Home it stands over the rows above the footer. The toast's foot stands `spacing.lg` above the lowest controls, so those stay clear, and the layout does not
  move for it. Over Welcome the lowest controls are Back and Next, which stay clear; the toast covers Skip, the counter and the dots, which stand above them. A focused Skip loses its ring while the toast covers it, as a focused note does on Summary and Vibe check; the focus stays, and the outcome leaves after 5 s or at the next press, and the ring shows again (the person, 2026-12-07, "Match Summary").
- **Why:** the person accepted it (2026-12-06) rather than move the layout or shorten the approved words. The news is transient. A wait ends
  with its outcome. An outcome ends 5 s after it shows or at the next press, and a press on the control that raised it keeps it (Components → The kit → Toast).
  Its going brings the ring back, so an outcome never hides a ring past 5 s or the person's next act. On Summary a wait can, until its outcome lands. The toast takes no focus, so the walk is unchanged, and a finger on it reaches nothing under it. Its words are whole on the glass.
- **Where it stops:** the toast, on every screen that uses it. The status line, a band, still never covers a control or a ring.

### A recording's news covers a screen's foot buttons

A recording's toast over Summary, Details or Vibe check, and any toast over Time or Wi-Fi, stands over the screen's foot buttons and covers all of them.

- **What:** a toast that hides controls outright, which the toast's foot rule (Components → The kit → Toast: its foot `spacing.lg` above the lowest controls) otherwise forbids. The recording's news
  stands with its foot on the foot of the buttons, so the card, 448 wide at x 16, covers them whole at any height of toast and no corner or edge shows round it. The buttons and their feet:
  - Summarize, and Details' Back alone or beside Transcribe, stand at y 640–703; the toast's foot is at y 704.
  - Vibe check's Delete, Refresh, Follow up and Transcribe stand at y 620–683, the card's inset above the footer; the toast's foot is at y 684.
  - Time's Sync and Save and Wi-Fi's Scan and Connect stand at y 624–687, `spacing.xl` over the footer's tiles; the toast's foot is at y 688, so a one-line toast, 64 px, is as tall as they are and covers them with no strip showing. Two lines and three grow upward from it. The news of a recording over these two screens stands there too.

  Over every other screen the news stands at the footer's tiles as before. The buttons' rings and presses are out of reach while they are covered, as under any toast (Exceptions → The toast covers what is under it).
- **Why:** the person chose it (2026-12-06, "Cover it, as an exception", "Cover Back too"; 2026-12-07, "Cover them too", and for Time and Wi-Fi "Cover the button, both"): a recording's news can arrive over any screen, and the foot rule would have left a button's
  edge showing round the card. The news is transient and goes after 5 s or at the next press.
- **Where it stops:**
  - The news a recording tells (its saved, discarded, failed and transcribed words) while Summary, Details or Vibe check is on top.
  - "Archive older recordings in Settings.", and "Recordings on the card." with "Scan files in Settings." under it, over those three. Each stands at that screen's own toast spot, as the approved Archive mock's spec states for the first.
  - Every toast Time and Wi-Fi tell.

  Summary's, Details' and Vibe check's own toasts stand as their sections say.

### The toast's outcome leaves by itself

A toast's outcome leaves 5 s after it shows, with no press.

- **What:** a message removed by a timer, against "no time limits" (Accessibility; WCAG 2.2's 2.2.1 Timing Adjustable): a done, an info or an error
  leaves `motion.toast-dwell`, 5000 ms, after it shows. No setting turns it off or lengthens it, and no countdown shows the time left.
- **Why:** the person asked for it (2026-12-27, "The toast should ALWAYS dismiss on it's own after a few seconds", then "5 seconds" and "Waits
  stay"), superseding the 2026-11-30 rule that nothing on the glass leaves on a timer. A toast covers content and controls, and one left standing
  kept them covered until someone pressed. What it cost: a person who looks away, or reads slowly, can miss the words; the outcome's sound still says
  a thing worked or failed, and nothing is taken back.
- **Where it stops:** a toast's outcome only. A wait has no timer and stays until its outcome. The status line, dialogs, sheets, empty states and
  the words linked to a disabled control stay as they are, but a hands-free recording's save sheet (The hands-free save sheet saves as Note). A press on the control that raised a toast starts its 5 s again (Components → The kit →
  Toast).

### Summary's empty star

Summary's empty view and Details' empty block draw the Gemini star at a 64 px art box, 56 × 56 of ink, over their one line.

- **What:** the star as its own cut, `glyph_star_empty`, for a decorative empty-state mark, as the empty pin is (Exceptions → The empty-state pin);
  `make_marks.py` cuts it from the earlier firmware's star at `PIN_EMPTY`.
- **Why:** the earlier firmware's empty Summarize page drew the star over "Summarize your thoughts", and the approved draft keeps it. The line says
  what is empty, so the star carries no meaning of its own and no contrast or target matter.
- **Where it stops:** Summary's empty view and Details' empty block. The 44 px star beside Home's greeting is another glyph.

### Vibe check's empty bulb

Vibe check's empty panel draws the idea's bulb at a 64 px art box, 38 × 56 of ink, over its one line.

- **What:** the bulb as its own cut, `glyph_idea_empty`, for a decorative empty-state mark, as the empty pin and Summary's star are (Exceptions → The empty-state pin);
  `make_marks.py` cuts it from the earlier firmware's idea art at `PIN_EMPTY`.
- **Why:** the earlier firmware's empty Vibe check page drew the bulb over its line, and the approved draft keeps it. The line says what is empty, so the bulb carries no meaning
  of its own and no contrast or target matter.
- **Where it stops:** Vibe check's empty panel and Notes' empty state.

### To-dos' empty task mark

To-dos' empty page draws the task mark, a circle with a check and a plus, at a 64 px art box, 59 × 50 of ink, over its one line.

- **What:** the mark as its own cut, `glyph_task_empty`, for a decorative empty-state mark, as the empty pin, Summary's star and Vibe check's bulb are (Exceptions → The empty-state pin);
  `make_marks.py` cuts it from the earlier firmware's `task-start` art at `PIN_EMPTY`. The 44 px `glyph_task_start` on the first-capture banner is another glyph.
  - The strokes are about 6 px (the most common run across the mark in `d6_empty_full`), against Components → Icons' "one stroke weight, 4 px", as the empty pin's are. The mark is decorative.
- **Why:** the earlier firmware's empty To-dos page drew this mark over its line, and the approved draft keeps it at 64. The line says what is empty, so the mark carries no meaning
  of its own and no contrast or target matter.
- **Where it stops:** To-dos' empty page.

### Vibe check's half-line gap

Vibe check's cause stands half of `body`'s line below "No transcript", 20 px today, a gap taken from the type and not from the spacing scale.

- **What:** a gap derived from a line box (`ui::LineBox` of `body`, halved), against the rule that every gap is a spacing token. It follows `body`'s line if
  the type changes.
- **Why:** the person chose it (2026-12-06) so the status and its reason read as two blocks in one type. A paragraph break in running text is measured in
  lines, and half a line sets it apart from the cause's own line spacing.
- **Where it stops:** the cause under "No transcript" on Vibe check. Any other gap stays a spacing token.

### The save sheet has no Cancel

The select sheet that opens when a recording ends has no foot, so no Cancel, and only one of its rows closes it.

- **What:** an overlay with no Cancel, against Focus and input's "every overlay closes with Cancel or Back" and the select sheet's foot (Components → The kit → Select sheet).
  Holding OK, a touch above the sheet and Back do nothing, and only a row answers it — or, for a recording "Hey Sticky" started, its clock, which saves the clip as a Note
  (The hands-free save sheet saves as Note). Its size and rows are Components → The kit → Select sheet → The save sheet.
  A sheet that closes with no row chosen — for any reason, as a screen change — throws the clip away at once and tells "Recording discarded". So does a sheet that cannot open because another overlay holds the glass.
  The clock's close saves, and is no close with no row chosen.
- **Why:** a recording just made is the person's work, and the earlier firmware's "Save recording as" has no Cancel either: its list carries its own way out, Discard, which throws the clip away
  and says so. A Cancel would be a second way to throw it away, with no word for what became of it. The person approved the draw, mock 2, with this sheet.
- **Where it stops:** the "Save recording as" sheet, and nowhere else. Every other select sheet keeps its foot and its Cancel.

### The hands-free save sheet saves as Note

The save sheet of a recording "Hey Sticky" started saves it as a Note 5 s after it shows, or after the last press or touch.

- **What:** a choice made by a timer, against "no time limits" (Accessibility; WCAG 2.2's 2.2.1 Timing Adjustable,
  which this sheet does not meet). `motion.save-dwell`, 5000 ms, counts from the end of the sheet's frame on the glass. Each
  press or touch starts it again, and it does not run while a key or a finger is down or a dialog covers the sheet. A
  press on a row acts at once. When it ends, the clip is saved as a Note, whatever row has the ring, and is
  transcribed like any other; a press or touch before the closed sheet is on the glass is ignored. Nothing on the
  glass warns of it or counts down. No setting turns it off or lengthens it.
- **Why:** the person asked for it (2026-12-28, "so the user doesn't have to reach for the device"), then chose "5 s",
  "Keep "Save recording as"" and "Restarts the wait". What it costs: a person who is slow or looks away loses the
  choice of kind, and a Note cannot be made an Idea. A person who cannot see the glass also gets a Note. A false
  "Hey Sticky" that hears talk is kept as a Note and, with Gemini ready, sent to be transcribed with nobody pressing.
- **Where it stops:** the save sheet of a hands-free recording. A held recording's sheet, and every other sheet and
  dialog, waits. The timer never discards.

### Welcome's words in `caption`

Welcome's six cards set their words in `caption`, 26 px on a 32 px line, where the approved mock 5 set `caption-loose`, 40 px.

- **What:** running words in `caption` under a `label` title, against the type table's `caption-loose` for lines a person follows back, and against Typography's 1.43 to 1.5 line height for body
  text (`caption`'s is 1.23). The title and words are `label` 30 over `caption` 26, a size ratio of 1.15, with `spacing.pair-md` between them.
- **Why:** at the 26 px scale the longest words take six lines on cards 2 and 3 and five on card 6, 24 characters a line (an advance of 16 px in 392). In `caption-loose` the six lines end at y 346, past the first ink of card 3's illustration
  at y 330, and card 6 leaves 5 px. In `caption` card 3 clears the ink by 24 px, `spacing.pair-lg`, card 6 by 33 and card 2 by 53, each from the row under the words' last line. The person chose it over smaller art: "Tighter lines, 32 px" (2026-12-07).
  Card 3's picture stands 5 px below the card's inner foot (y 624, in the card's 20 px inset, its edge clear at 639) to keep the 24 under its words, which end 5 px
  lower with the deeper "p" and "q" (Typography → Face); the person chose "Lower picture 5 px" (2026-12-25).
- **Where it stops:** Welcome's cards, through `CarouselOptions`. The words read right on a V1.0 and a V2.0 (the person, 2026-12-07, "Both look right"; FOLLOUP_UI_PORT §18).

### A setup page write sounds on the Sticky

A setup page write sounds on the Sticky with its words on the page.

- **What:** a sound with no words on the glass, against Accessibility's "every outcome in words" on the glass. Each write the phone's setup page
  makes but a scan sounds once its outcome has happened: `sound.success` when it took, `sound.error` when it failed. A join sounds when it lands or fails.
  Its words are the page's, beside the person's finger. The glass draws no new toast; what changed shows where it lives, such as the bar's Wi-Fi mark or
  Time's rollers. With Settings on top a key's own toast sounds instead, once. With another toast standing on Settings the cue sounds, and the
  key's toast waits and is told, with its own sound, when that toast goes (the person, 2026-12-28, "Show it after"). Nothing sounds while a
  recording is open: no cue, and a key's toast is dropped as when Settings is covered.
- **Why:** the person asked for it (2026-12-27, "There should be a sound cue on device with any change in the web portal", then "Success + error"): the
  person at the phone hears that the Sticky took the change without looking up. The words stand on the page they are reading.
- **Where it stops:** the setup page's writes (FOLLOUP_UI_PORT §19, The setup page's cue). An outcome of the glass's own keeps its words on the glass.

### Settings' third boxed button

Settings holds four boxed buttons: Scan files, Archive recordings, Format SD and Setup guide.

- **What:** a third and a fourth boxed button, against Components → Button's two at most. Scan files and Archive recordings are outline buttons the
  column wide, under the SD card's status, Scan files first, `spacing.md` above and below it. By touch, with the page at its end, all four show at once.
- **Why:** the person's choices of 2026-12-30: "B: full-width button" for Archive recordings, over a chip under the status, and "Scan files should be
  full width like the other buttons". Each reads as one of the storage's actions, and its box is as large as its neighbours'.
- **Where it stops:** Settings' Scan files and Archive recordings alone (FOLLOUP_UI_PORT §15). The one black button stays Format SD.

## Open items

- **A setting for the keys' repeat** — holding UP or DOWN repeats after `motion.key-repeat-delay` every
  `motion.key-repeat-period`, with no setting to slow or stop it; EN 301 549 5.7 asks for one where a key repeats, so the
  conformance table rates it Does not support. Add the setting once a Settings screen exists.
- **The viewing distance** the sizes are set for — `hero`'s 60 px figures read at about 35 cm and `display` at about
  29 cm.
- **The AI button** — its name on the glass (AI or OK), a hold's length, and how a hold, a wake and power-off differ.
- **The clock's cost** — a minute tick makes a full refresh every twenty minutes on a still screen — and whether the
  lock screen's clock is 24-hour or shows AM and PM, wherever the device's own state is said.
- **A spoken mode** — none is possible on this hardware; who that leaves out, and what would serve them.
- **The pressed frame on the glass** — its real latency from touch to the first visible change on both boards, and after a standby; whether a pressed
  row, tile and button ghost over a day's use, and after a cancel's unpress, on a dither (a tonal tile to black and back). Whether a 3 px edge on a dither
  (P-edge on a toggle icon button, a segment item, a radio row) reads as pressed at arm's length and with the finger over it. Whether people tap again
  for the 0.3 to 0.4 s the result is later.
- **A press answered without sound** — how a muted device, or a person who cannot hear the tick, knows a press landed
  before the next frame does; and the news sound with nobody pressing, which has no mute.
- **Where the device's own state is said** — the status bar now says the time, battery, Wi-Fi and charging; storage, the recording
  state in words and the low battery said before sleep (Accessibility → Sleep never loses work) still have no home on the glass.
- **A status line left up** — it stays until the next change of screen or its caller retracts it, so on a device that sits on
  one screen for days it can read as current when it is not; whether that is acceptable, or a caller's `Clear` is enough.
- **The glass's real contrast** — its white and black measured against the nominal 21 : 1.
- **Whether a 2 px hairline and `caption` at 26 px read from a metre away** — on a V1.0 and a V2.0 board.
- **How many times a full refresh flashes**, against WCAG's three a second.
- **Press-to-start and press-to-stop recording** beside the hold.
- **A larger text setting**, and the glyph ranges every string needs.
- **A wait's sound, and an ignored press's** — whether either gets one of the nine words, or stays the tick alone.
