# summary_service is the earlier firmware's summary service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5
# part 3): the notes' and the to-dos' summaries of the last three days' transcripts, one request at a time on a task of
# its own through gemini_service, each kept on the card in `summaries/`. A shared component a feature
# requires; it names none.
idf_component_register(SRCS "summary_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_archive_service
                       PRIV_REQUIRES gemini_service language storage_service log freertos)
