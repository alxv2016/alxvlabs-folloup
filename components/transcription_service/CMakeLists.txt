# transcription_service is the earlier firmware's transcription service, ported with its names kept
# (FOLLOUP_APP §19, Transcribe): one clip's transcription at a time, on a task of its own, through
# gemini_service. A shared component the folloup feature requires; it names no feature.
idf_component_register(SRCS "transcription_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_service
                       PRIV_REQUIRES gemini_service log freertos)
