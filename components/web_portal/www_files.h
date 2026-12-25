// The built page as the firmware holds it (APP_ARCHITECTURE §10): one entry per file of web/portal/dist, gzipped and
// embedded by this component's EMBED_FILES. The table itself, www/www_table.cpp, is written by
// web/portal/scripts/embed.py.

#pragma once

#include <cstddef>
#include <cstdint>

namespace web_portal {

struct WwwFile {
    const char *path;       // on the device: "/index.html", "/assets/index-DbnRcVjl.js"
    const char *type;       // Content-Type
    const uint8_t *start;   // the gzipped bytes
    const uint8_t *end;
    bool immutable;         // its name carries a content hash: cached for a year
};

extern const WwwFile kWww[];
extern const size_t kWwwCount;

}  // namespace web_portal
