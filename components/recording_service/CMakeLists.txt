# recording_service is the earlier firmware's recording service, ported in slices (FOLLOUP_UI_PORT §19): the clip type now, the
# microphone's capture in slice 3. A shared component the folloup feature requires; it names no feature.
idf_component_register(SRCS "recording_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES heap)
