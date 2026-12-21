// The recording archive's real header, for the plain host tests that compile the archive or the live model: it needs
// only esp_err.h and recording_service.h, which the stubs provide. A test that stands in for the archive defines its
// calls. Kept out of tests/host/stubs: folloup.cpp registers the live model only where this header is found, and the
// LVGL tests that build folloup.cpp link no live model.
#pragma once
#include "../../../../components/recording_archive_service/include/recording_archive_service.h"
