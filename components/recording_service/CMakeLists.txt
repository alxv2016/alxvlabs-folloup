# recording_service is the earlier firmware's recording service, ported in slices (FOLLOUP_UI_PORT §19): the clip type
# (slice 1) and the microphone's capture (slice 3, capture.cpp). A shared component the folloup feature requires; it
# names no feature.
idf_component_register(SRCS "recording_service.cpp" "capture.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES heap
                       PRIV_REQUIRES microphone_service board_config log freertos)
