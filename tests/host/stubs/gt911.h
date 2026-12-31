// A stand-in for the gt911 component's gt911.h, for the host tests that compile input.cpp: the calls it makes of the
// touch panel, answered with the one finger a test put down.
#pragma once
#include <cstdint>
struct GTPoint {
    uint16_t x;
    uint16_t y;
    uint16_t size;
    uint8_t id;
};
namespace host_stub {
inline bool g_touch_down = false;
inline GTPoint g_touch_point = {};
}  // namespace host_stub
class GT911 {
public:
    static constexpr uint8_t kMaxTouchPoints = 5;
    static constexpr int8_t kNoUpdate = -2;
    bool begin(int, int, uint16_t, uint16_t, void *) { return true; }
    int8_t read_points(GTPoint *points, uint8_t = kMaxTouchPoints)
    {
        if (!host_stub::g_touch_down) {
            return 0;
        }
        points[0] = host_stub::g_touch_point;
        return 1;
    }
    uint8_t address() const { return 0x5D; }
};
