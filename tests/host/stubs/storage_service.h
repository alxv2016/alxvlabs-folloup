// The storage service's real header, for the host tests that compile the hardware test: it needs only esp_err.h, which
// the stubs stand in for. A test that includes hw_test.cpp defines the calls it makes.
#pragma once
#include "../../../components/storage_service/include/storage_service.h"
