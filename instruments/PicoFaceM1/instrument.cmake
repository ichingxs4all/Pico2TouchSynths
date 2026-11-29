# PicoFaceM1 - Korg M1 (the plain M1, no Plus+1 expansion), native engine over
# the original PCM data.
#
# Builds from the repository alone and carries no ROM data: the PCM and every
# table read from the M1's ROMs come from the ROM region, a separate .uf2 the
# owner builds with tools/rom_region/make_rom_uf2.py and flashes once. Without
# it the instrument says so on the display.

# The PCM is 4 MB. A 16 MB board reads it as it is; for a 4 MB Pico 2 the image
# builder packs it losslessly (m1_engine/m1_pcm_pack.h) and the engine decodes
# it as it plays. The variant number keeps the two images apart.

set(_m1_dir ${PICOFACE_CURRENT_INSTRUMENT_DIR})

picoface_add_instrument(
    NAME PicoFaceM1
    PROGRAM_NAME "PicoFaceM1"
    USB_PID 0x105A
    DIR ${_m1_dir}

    SOURCES
        src/M1_Instrument.cpp
        src/M1_Bridge.cpp
        src/M1_Controller.cpp
        src/M1_Midi.cpp
        src/M1_SysEx.cpp
        src/m1_memory.cpp
        src/m1_params.cpp
        src/m1_engine/m1_engine.cpp
        src/m1_engine/m1_fx.cpp

    INCLUDE_DIRS
        include
        rom_region          # m1_rom_tables.h, the names over the ROM region

    # ---- Optional core modules -------------------------------------------
    CORE_MODULES
        ui_kit     # shared panel look: header, knobs, two-value body, lists
        ui_menu    # ListView for the menu and the edit-page list

)

picoface_flash_map(_m1_map)
if(_m1_map EQUAL 4)
    target_compile_definitions(PicoFaceM1 PRIVATE M1_PCM_PACKED=1)
    picoface_use_rom_region(TARGET PicoFaceM1 ID M1
        VARIANT 1 FILE PicoFaceM1_4MB_ROM.uf2
        SYMBOLS m1_tables=0x1000)
else()
    picoface_use_rom_region(TARGET PicoFaceM1 ID M1
        SYMBOLS m1_pcm_blob=0x1000 m1_pcm_blob_end=0x401000 m1_tables=0x401000)
endif()
