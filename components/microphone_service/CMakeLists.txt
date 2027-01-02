# microphone_service is the earlier firmware's microphone service, ported with its names kept (FOLLOUP_APP §19, The
# microphone): pdm_mic's channel behind Init, Enable, Disable and ReadSamples, and the level a read leaves. It is the one owner of
# the microphone: the bench console's listener in `devices` reaches the channel and PDM_EN through it (STICKY_HARDWARE_SPECS
# §4.2). Pins come from board_config.h, where the old took them from its own header. A shared component that names no
# feature.
idf_component_register(SRCS "microphone_service.cpp"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES pdm_mic board_config log)
