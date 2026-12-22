// The time service's real header, for the plain host tests that compile the live model: it needs only esp_err.h, which
// the stubs provide. A test that stands in for the service defines its calls. Kept out of tests/host/stubs with the
// other services' headers, which only the tests that build the live model see.
#pragma once
#include "../../../../components/timezone_service/include/timezone_service.h"
