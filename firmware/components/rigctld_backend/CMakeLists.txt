idf_component_register(
    SRCS "qmx_rigctld.c" "qmx_router_transaction.c" "icom_civ_rigctld.c" "icom_civ_router_transaction.c"
    INCLUDE_DIRS "include"
    REQUIRES cat_router
)
