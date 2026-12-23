// The Gemini service's real header, for the plain host tests that compile the service or the live Gemini: it needs only
// esp_err.h, which the stubs provide. Kept with the other services' headers, which only the tests that compile firmware
// sources see.
#pragma once
#include "../../../../components/gemini_service/include/gemini_service.h"
