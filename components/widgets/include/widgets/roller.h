// A roller: one value in a long ordered list or range, shown between its neighbours — three rows of 32, 48 and 32 px (`spacing.xl`,
// `spacing.2xl`, `spacing.xl`), the value in `label` in the middle row and the value above and the value below it in `caption`
// `text-secondary` as still words, never a grey or a fade — with its name in `caption`, centred over it, `spacing.step-gap` above
// it (DESIGN → Components → The kit). Nothing rolls, nothing animates and nothing follows a finger: a step is the next frame, one
// partial refresh of the three rows.
//
// ITS WIDTH is its row's share, as a flex item of `flex-grow` 1: put the rollers of a screen in one flex row, `spacing.sm` apart, and
// they divide it equally. A focused ring (4 px, 4 px out) of one touches the next's, and an open ring (6 px) overlaps it by 2 px —
// both DESIGN exceptions (DESIGN → Exceptions → The rollers side by side).
//
// KEYS. OK opens it for editing — the ring thickens to `spacing.stroke.edit`, the middle row is the chosen inversion — and UP
// and DOWN are then its own: UP steps to the value above (the earlier index), DOWN to the one below, a held key repeating; OK keeps
// the value and closes, and the roller sends LV_EVENT_VALUE_CHANGED once, only when the value is not the one OK opened it on. There
// is no cancel and no hold-to-revert: a value stepped past is stepped back, and the footer never changes while it is open. A roller
// marked circular (hours, minutes, months) wraps at its ends with the key's tick alone; any other stops there, and the step that ran
// into the end sounds `sound.at-end`.
//
// TOUCH. A tap on a closed roller opens it. Open, a tap on the row above or below steps one, a tap on the middle row keeps, and
// one vertical swipe steps one on the lift (the swipe the pages share, widgets/internal/swipe.h): by one value, never by pixel. A tap
// reaches `spacing.xs`, 4 px, beyond the roller's edge, so a neighbour row's 32 px take a tap across 36 (DESIGN → Exceptions → The
// roller's neighbour rows).

#pragma once

#include <cstddef>

#include "lvgl.h"

namespace widgets {

struct Roller {
    lv_obj_t *frame;  // the object the screen places: the name, then the roller; its parents let the focus ring out (`LetRingOut`)
    lv_obj_t *root;   // the roller and the focus stop; sends LV_EVENT_VALUE_CHANGED on keep
};

// A roller of `count` values (at least two) whose text is `label(index, buf, size, user)`: it returns `buf`, or any string that
// outlives the call. A null `label` shows `first + index * step` in at least `digits` figures, zero-filled ("08"). `selected` is
// the index it starts on. `circular` wraps it at its ends.
struct RollerSpec {
    const char *name;
    int count;
    const char *(*label)(int index, char *buf, size_t size, void *user);
    void *user;
    int selected;
    bool circular;
    int first;
    int step;
    int digits;
};

Roller MakeRoller(lv_obj_t *parent, const RollerSpec &spec);
// A roller of numbers: first, first + step, … up to `last`, starting on `value` (the nearest value of the list when it is not
// one), shown in at least `digits` figures.
Roller MakeNumberRoller(lv_obj_t *parent, const char *name, int first, int last, int step, int digits, bool circular, int value);

int RollerSelected(const Roller &roller);     // the kept index; the shown one while it is open
int RollerValue(const Roller &roller);        // a number roller's value, `first + index * step`
void SetRoller(const Roller &roller, int index);       // closed: no event
void SetRollerValue(const Roller &roller, int value);  // a number roller's value, no event
// The number of values the roller holds now, at least two, for a list whose length depends on another (a month's days). The value stays where it is, or on the new last value when
// it stood past it; no event. A screen calls it on a closed roller.
void SetRollerCount(const Roller &roller, int count);
int RollerCount(const Roller &roller);
bool RollerOpen(const Roller &roller);

}  // namespace widgets
