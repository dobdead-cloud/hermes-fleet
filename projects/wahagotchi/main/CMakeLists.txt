# main/ — BSP платы + общий код этапа 3 (ядро core/ и эмулятор tools/emu).
set(WAH_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

idf_component_register(
    SRCS "main.c"
         "bsp_display.c"
         "bsp_buttons.c"
         "bsp_sound.c"
         "bsp_power.c"
         "bsp_nvs.c"
         "${WAH_ROOT}/tools/emu/emu_core.c"
         "${WAH_ROOT}/tools/emu/emu_render.c"
         "${WAH_ROOT}/tools/emu/font6x8.c"
         "${WAH_ROOT}/tools/emu/sound.c"
         "${WAH_ROOT}/core/combat.c"
         "${WAH_ROOT}/core/content_data.c"
         "${WAH_ROOT}/core/core.c"
         "${WAH_ROOT}/core/curse.c"
         "${WAH_ROOT}/core/events.c"
         "${WAH_ROOT}/core/fsm.c"
         "${WAH_ROOT}/core/game.c"
         "${WAH_ROOT}/core/model.c"
         "${WAH_ROOT}/core/progression.c"
         "${WAH_ROOT}/core/radar.c"
         "${WAH_ROOT}/core/rng.c"
         "${WAH_ROOT}/core/save.c"
         "${WAH_ROOT}/core/tick.c"
    INCLUDE_DIRS "." "${WAH_ROOT}/core" "${WAH_ROOT}/tools/emu"
)
