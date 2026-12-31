idf_component_register(
    SRCS "cat_tcp_service.c"
    INCLUDE_DIRS "include"
    REQUIRES cat_router config_server lwip
)
