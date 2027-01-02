# pdm_mic is the earlier firmware's PDM microphone driver, ported with its names and logic kept (FOLLOUP_APP §19, The
# microphone): the one owner of the I2S PDM RX channel and of PDM_EN's level (STICKY_HARDWARE_SPECS §4.2). Pins come in through its
# Config, from board_config.h, by microphone_service. A shared component that names no feature.
idf_component_register(SRCS "pdm_mic.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_driver_gpio esp_driver_i2s)
