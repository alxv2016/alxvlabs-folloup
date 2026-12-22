// The system's own <sys/time.h>, then settimeofday turned into the host test's stand-in, so a test of
// timezone_service.cpp sets no clock of the computer's: the test defines host_settimeofday. Only the plain tests that
// compile the ported services see this folder (tests/host/run.sh, the services set).
#pragma once
#include_next <sys/time.h>

int host_settimeofday(const struct timeval *tv, const void *tz);
#define settimeofday host_settimeofday
