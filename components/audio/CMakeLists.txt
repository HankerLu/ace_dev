set(src_dirs
        "."
        "source"
            )

set(include_dirs
        "include"
            )


set(requires
            driver
            fatfs
            esp_adc
            newlib
            esp_timer
            espressif__esp_codec_dev
            chmorgan__esp-audio-player
            chmorgan__esp-libhelix-mp3
            )

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})