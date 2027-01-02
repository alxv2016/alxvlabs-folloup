# recording_session_service is the earlier firmware's recording session, ported with its names and logic kept
# (FOLLOUP_APP §19, The recording and Transcribe): the press, the long press and the release over recording_service's capture, the
# clip's check, the tag that saves it to the archive, and the transcription that follows when Gemini is ready. A shared
# component the folloup feature requires; it names no feature.
idf_component_register(SRCS "recording_session_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_service recording_archive_service transcription_service
                       PRIV_REQUIRES storage_service gemini_service log)
