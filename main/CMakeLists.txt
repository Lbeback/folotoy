idf_component_register(
    SRCS "main.c"
         "pb_physics.c"
         "pb_game.c"
         "pb_store.c"
         "pb_audio.c"
         "pb_ui.c"
         "pb_app.c"
    INCLUDE_DIRS "."
    REQUIRES bsp nvs_flash esp_timer
)

target_sources(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../assets/fonts/pb_font_16.c"
)
