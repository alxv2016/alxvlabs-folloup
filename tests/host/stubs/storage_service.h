// The storage service's real header, for the host tests whose sources include it: it needs only esp_err.h, which the
// stubs stand in for. A test that links no storage service defines the calls its sources make.
#pragma once
#include "../../../components/storage_service/include/storage_service.h"
