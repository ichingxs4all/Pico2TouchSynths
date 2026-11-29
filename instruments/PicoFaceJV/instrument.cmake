# PicoFaceJV - Roland JV-880, native engine over the original PCM data.
#
# Builds from the repository alone and carries no ROM data: the wave data and
# the tables come from the ROM region, a separate .uf2 the owner builds from
# their own JV-880 ROMs with tools/rom_region/make_rom_uf2.py and flashes once.
# Without it the instrument says so on the display.

set(_jv_dir ${PICOFACE_CURRENT_INSTRUMENT_DIR})

# A 4 MB Pico 2 has no room for the full wave data. Its ROM image drops the user
# bank and carries just the samples banks A and B reach. Those two are
# bit-identical to the full image -- nothing is resampled or requantised, only
# relocated. What is lost is the 64 user patches, and with them 22 samples that
# nothing else uses. The two kinds of image are not interchangeable; the variant
# number keeps them apart.
picoface_flash_map(_jv_map)

picoface_add_instrument(
    NAME PicoFaceJV
    PROGRAM_NAME "PicoFaceJV"
    USB_PID 0x1058
    DIR ${_jv_dir}

    SOURCES
        src/JV_Instrument.cpp
        src/JV_Bridge.cpp
        src/JV_Controller.cpp
        src/JV_Midi.cpp
        src/jv_engine/jv_engine.cpp

    INCLUDE_DIRS
        include
        # jv_calibration.h and jv_tone_map.h are shared with the host toolchain
        # and live there, so that measurement and firmware cannot drift apart.
        ${CMAKE_SOURCE_DIR}/tools/jv_extract

    # ---- Optional core modules -------------------------------------------
    CORE_MODULES
        ui_kit     # shared panel look: header, knobs, two-value body, lists

)

if(_jv_map EQUAL 4)
    # The panel and the MIDI bank select both have to stop offering the user
    # bank: its samples are not in the image, so its patches would be silent.
    target_compile_definitions(PicoFaceJV PRIVATE JV_BANKS_AB_ONLY=1)
    set(_jv_variant 1)
    set(_jv_file PicoFaceJV_4MB_ROM.uf2)
else()
    set(_jv_variant 0)
    set(_jv_file PicoFaceJV_ROM.uf2)
endif()

picoface_use_rom_region(TARGET PicoFaceJV ID JV
    VARIANT ${_jv_variant} FILE ${_jv_file}
    SYMBOLS jv_rom2_blob=0x1000 jv_wave_blob=0x41000)
