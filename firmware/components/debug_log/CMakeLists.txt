idf_component_register(
    SRCS "debug_log.c" "debug_log_buffer.c"
    INCLUDE_DIRS "include"
    REQUIRES log freertos
)
