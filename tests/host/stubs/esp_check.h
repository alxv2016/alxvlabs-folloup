// A stand-in for ESP-IDF's esp_check.h, for the host tests.
#pragma once
#include "esp_err.h"
#define ESP_RETURN_ON_FALSE(a, err, tag, fmt, ...) do { (void)(tag); if (!(a)) { return (err); } } while (0)
#define ESP_RETURN_ON_ERROR(x, tag, fmt, ...)                                                                          \
    do {                                                                                                               \
        (void)(tag);                                                                                                   \
        const esp_err_t host_stub_err = (x);                                                                           \
        if (host_stub_err != ESP_OK) {                                                                                 \
            return host_stub_err;                                                                                      \
        }                                                                                                              \
    } while (0)
