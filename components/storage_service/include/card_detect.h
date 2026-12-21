// What the card-detect poll does with each reading: mount, drop or nothing. Pure, so tests/host checks it on the
// computer (FOLLOUP_UI_PORT §19); storage_service::ReconcileCard acts on it. New to the port: the old noticed a card
// only at boot (the person's yes of 2026-12-21).

#pragma once

#include <cstdint>

namespace storage_service {

enum class CardAction : uint8_t { kNone, kMount, kDrop };

// inserted: card detect now. was_inserted: card detect at the last poll, or at boot. mounted: /sdcard is mounted.
// A card that went is always dropped. One that is in is mounted only on its arrival — the change from out to in —
// so a card whose mount failed is tried again only once it is taken out and put back, never on every poll.
constexpr CardAction DecideCard(bool inserted, bool was_inserted, bool mounted)
{
    if (!inserted) {
        return mounted ? CardAction::kDrop : CardAction::kNone;
    }
    return !was_inserted && !mounted ? CardAction::kMount : CardAction::kNone;
}

// The poll's memory of card detect. Every reading is stored, whatever the action, so a card's leaving is seen and its
// return is an arrival.
class CardDetect {
public:
    constexpr explicit CardDetect(bool inserted_at_boot = false) : was_inserted_(inserted_at_boot) {}

    constexpr CardAction Read(bool inserted, bool mounted)
    {
        const bool was_inserted = was_inserted_;
        was_inserted_ = inserted;
        return DecideCard(inserted, was_inserted, mounted);
    }

    // A reading taken while nothing may act on it — a format holds the card — is stored all the same, so a card taken
    // out during it and put back after is an arrival.
    constexpr void Note(bool inserted) { was_inserted_ = inserted; }

private:
    bool was_inserted_;
};

}  // namespace storage_service
