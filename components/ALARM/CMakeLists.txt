idf_component_register(
    SRCS "ALARM.c"
    INCLUDE_DIRS "include"
    EMBED_TXTFILES "melodies_def.json"
    REQUIRES json spiffs COMMAND CONFIG
)

