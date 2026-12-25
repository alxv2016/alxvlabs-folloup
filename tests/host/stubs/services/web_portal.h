// The setup page server's real header, for the host tests that compile the live Wi-Fi: it needs only esp_err.h, which
// the stubs provide. A test that links live_wifi.cpp defines Start, Stop and Running; world.cpp does for the screen
// tests. Kept with the other services' headers, which only the tests that compile firmware sources see.
#pragma once
#include "../../../../components/web_portal/include/web_portal.h"
