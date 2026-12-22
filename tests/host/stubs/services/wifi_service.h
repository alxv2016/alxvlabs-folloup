// The Wi-Fi service's real header, for the plain host tests that compile the service or the live Wi-Fi: it needs only
// esp_err.h and esp_wifi_types.h, which the stubs stand in for. Kept with the other services' headers, which only the
// tests that compile firmware sources see.
#pragma once
#include "../../../../components/wifi_service/include/wifi_service.h"
