# recording_service is the earlier firmware's recording service, ported (FOLLOUP_APP §19, The recording): the clip type
# and the microphone's capture (capture.cpp). A shared component the folloup feature requires; it
# names no feature.
idf_component_register(SRCS "recording_service.cpp" "capture.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES heap
                       PRIV_REQUIRES microphone_service board_config log freertos)
