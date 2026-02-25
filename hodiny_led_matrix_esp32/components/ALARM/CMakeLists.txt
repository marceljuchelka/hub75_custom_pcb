idf_component_register(
    SRCS "ALARM.c"
    INCLUDE_DIRS "include"
    REQUIRES json spiffs COMMAND CONFIG
)

