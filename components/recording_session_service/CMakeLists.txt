# recording_session_service is the earlier firmware's recording session, ported with its names and logic kept
# (FOLLOUP_UI_PORT §19, slice 3): the press, the long press and the release over recording_service's capture, the
# clip's check, and the tag that saves it to the archive. A shared component the folloup feature requires; it names
# no feature.
idf_component_register(SRCS "recording_session_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_service recording_archive_service
                       PRIV_REQUIRES storage_service log)
