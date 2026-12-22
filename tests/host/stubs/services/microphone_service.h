// The microphone service's real header, for the plain host tests that compile the service: it needs only esp_err.h,
// which the stubs provide. Kept out of tests/host/stubs with the other services' headers, which only the tests that
// build a service or the live model see.
#pragma once
#include "../../../../components/microphone_service/include/microphone_service.h"
