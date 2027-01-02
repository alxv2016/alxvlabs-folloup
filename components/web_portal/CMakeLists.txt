# web_portal is the setup page's server (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server), ported
# from Byte 90's components/web_portal and trimmed to Wi-Fi, the Gemini key, the time and the language: while the
# access point is up, an HTTP server on port 80 bound to its interface that serves the page embedded in www/ and the
# JSON API of web/portal/contract.json, and a captive DNS on its address. A shared component that names no feature: the
# folloup feature calls Start and Stop as the access point comes up and goes down, and sets the handler each write but a
# scan tells (include/web_portal.h).
#
# portal_logic.h is the decisions — the errors' statuses, which Host may reach the API, a write's refusals, a query's
# escapes, a moment's form, the signal's bars, the Wi-Fi routes' refusals and a join's step, the key's refusal, the
# time's decision, the DNS's answer, the probes, Start's halves and its retry — pure, host-tested; portal_wipe.h
# wipes a write's parsed body before it is freed; portal_state.cpp builds the state from the services' reads,
# host-tested against the contract. portal_dns.cpp is the DNS task, portal_server.cpp the server and its answers,
# portal_api.cpp the routes, portal_flash.cpp the internal-stack task a route's save runs on, web_portal.cpp the
# start, the stop and the retry. www/ is written by web/portal/scripts/embed.py from the page's build, never by hand.
# Kconfig holds WEB_PORTAL_BENCH_WRITE, with no prompt: a feature's bench switch selects it to compile BenchTimeWrite,
# the time's write past the HTTP hop, so this component names no feature; a shipped image compiles none of it.
#
# What it calls, each by its public functions: wifi_service (the state's Wi-Fi), gemini_service (whether a key is
# saved, and the page's key stored and erased, never read back), timezone_service (the clock and the zones, read,
# and set by the page's time write), language (the language the Sticky speaks, read for the state and kept by the
# page's language write).
# esp_netif for the access point's address and interface, lwip for the DNS socket, esp_timer for the retry of a half
# that failed, esp_http_server and espressif__cjson for the rest.
include("${CMAKE_CURRENT_LIST_DIR}/www/www_files.cmake")  # WWW_GZ: the page's files, written by embed.py
idf_component_register(SRCS "web_portal.cpp" "portal_server.cpp" "portal_api.cpp" "portal_flash.cpp"
                            "portal_state.cpp" "portal_dns.cpp" "www/www_table.cpp"
                       INCLUDE_DIRS "include"
                       EMBED_FILES ${WWW_GZ}
                       PRIV_REQUIRES wifi_service gemini_service timezone_service language esp_http_server
                                     espressif__cjson esp_netif esp_timer lwip freertos heap log)
