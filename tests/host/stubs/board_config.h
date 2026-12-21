// The board's real pin table, for the host tests that compile the storage service: it needs only driver/gpio.h, which
// the stubs stand in for, so a test reads card detect on the same pin the firmware does.
#pragma once
#include "../../../components/board_config/include/board_config.h"
