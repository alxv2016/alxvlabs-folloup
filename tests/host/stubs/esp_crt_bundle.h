// A stand-in for mbedTLS's esp_crt_bundle.h in ESP-IDF, for the host tests: the attach call a client's configuration
// names. A test that compiles a source using it defines it; none is defined here.
#pragma once
#include "esp_err.h"

esp_err_t esp_crt_bundle_attach(void *conf);
