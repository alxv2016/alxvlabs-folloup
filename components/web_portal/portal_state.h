// The state the setup page shows (web/portal/contract.json's "state" shape), built from the shared services' own reads.
// With only cJSON and the services' headers, so the host builds it against stand-ins (tests/host/portal_state_test).

#pragma once

#include <cstddef>

#include "cJSON.h"

namespace web_portal {

inline constexpr int kApiVersion = 1;  // contract.json's "version", in the state as "api"
// The years a moment may name: the glass's Year roller's (time_rules.h, kFirstYear and kLastYear, a feature's, which
// this restates; the host test holds the two together).
inline constexpr int kEarliestYear = 2020;
inline constexpr int kLatestYear = 2079;
// The most networks the state's nearby list holds, the network joined among them: a bound on the answer's size.
inline constexpr size_t kMaxNearby = 20;

// Every key the contract's state names, no other, and no secret: the Gemini key is whether one is saved, and no
// password is read here. The caller frees it with cJSON_Delete; null when memory ran out.
cJSON *BuildState();

}  // namespace web_portal
