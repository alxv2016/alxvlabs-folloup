# folloup is FolloUp's own screens: Home, Follow-ups and the Sticky overlay and, as each is ported, the screens a row or the footer opens, built from the kit's
# widgets and DESIGN.md's tokens, over the model (model.cpp) the original firmware's ported logic feeds (FOLLOUP_UI_PORT §3). It is a
# feature: it meets the shell only through app_hooks (APP_ARCHITECTURE §2), and its screens share the footer's table and the model inside
# this one component, never across features. The live model (live_model.cpp) puts the ported logic's data behind the model's accessors
# through its `SetLive...` tables, from the shared services it requires (FOLLOUP_UI_PORT §19).
idf_component_register(SRCS "folloup.cpp"
                            "live_model.cpp"
                            "live_lists.cpp"
                            "live_wifi.cpp"
                            "live_gemini.cpp"
                            "live_summary.cpp"
                            "live_sleep.cpp"
                            "mic_bench.cpp"
                            "wake_bench.cpp"
                            "page_bench.cpp"
                            "index_bench.cpp"
                            "live_voice.cpp"
                            "hands_free.cpp"
                            "archive_news.cpp"
                            "unseen_card.cpp"
                            "home.cpp"
                            "footer.cpp"
                            "followups.cpp"
                            "notes.cpp"
                            "todos.cpp"
                            "details.cpp"
                            "timeline_page.cpp"
                            "news.cpp"
                            "card.cpp"
                            "sticky.cpp"
                            "summary.cpp"
                            "vibe.cpp"
                            "request_button.cpp"
                            "record.cpp"
                            "power_off.cpp"
                            "auto_sleep.cpp"
                            "lock_screen.cpp"
                            "settings.cpp"
                            "scan_files.cpp"
                            "wifi.cpp"
                            "network_details.cpp"
                            "time_page.cpp"
                            "welcome.cpp"
                            "language_change.cpp"
                            "model.cpp"
                       PRIV_REQUIRES app_hooks router widgets ui design_tokens language lvgl_display esp_hw_support lvgl__lvgl log
                                     devices storage_service recording_archive_service recording_service
                                     recording_session_service microphone_service timezone_service board board_config
                                     esp_timer wifi_service gemini_service transcription_service summary_service mbedtls
                                     nvs_flash web_portal wake_word)
