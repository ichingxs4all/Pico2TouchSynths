# PicoFaceRD - Roland RD / MKS-20 sample-based piano emulation.
#
# Builds from the repository alone and carries no ROM data: the sample banks,
# the chip tables and the descriptor packs come from the ROM region, a separate
# .uf2 the owner builds with tools/rom_region/make_rom_uf2.py from their own
# MKS-20 / MK-80 ROMs and the packs captured from them, and flashes once.
# Without it the instrument says so on the display.
#
# pico_hw.cpp and veeprom.cpp diverged from the shared core versions in the
# original repository and are therefore replaced locally here; the
# consolidation is noted in docs/ARCHITECTURE.md.

set(_rd_dir ${PICOFACE_CURRENT_INSTRUMENT_DIR})

# Which machine. The full instrument carries both: sixteen patches, 5 MB of
# data, and therefore a 16 MB board. Each machine on its own fits a 4 MB Pico 2,
# because the two halves barely share anything: the MK-80's eight patches read
# one sample bank, the MKS-20's eight read the other two.
#
#   16 MB board   PicoFaceRD         16 patches   PicoFaceRD_ROM.uf2
#   4 MB board    PicoFaceRD_MKS20    8 patches   PicoFaceRD_MKS20_ROM.uf2
#                 PicoFaceRD_MK80     8 patches   PicoFaceRD_MK80_ROM.uf2
#
# The variant number in the image keeps them apart. The offsets are
# make_rom_uf2.py's: header, banks of 512 KB, phase table, sample table. A
# single-machine build aliases the banks it does not have onto one it does: the
# engine names all three whatever the build ships, and no shipped patch carries
# the number of a bank that is gone.

# RD's flash rung follows the board variant: its 120 MHz rung is unproven on
# the rp2350b_plus_w reference flash (111 MHz verified, 148 fatal), so that
# variant gets the 96 MHz cap instead. See core/include/project_config.h.
if(PICOFACE_BOARD STREQUAL "rp2350b_plus_w")
    set(_rd_qmi_target PICOFACE_QMI_M0_TIMING_RD_CAP)
else()
    set(_rd_qmi_target PICOFACE_QMI_M0_TIMING_RD)
endif()


picoface_flash_map(_rd_map)
if(_rd_map EQUAL 4)
    set(_rd_models MKS20 MK80)
else()
    set(_rd_models BOTH)
endif()

foreach(_rd_model IN LISTS _rd_models)
if(_rd_model STREQUAL "MK80")
    set(_rd_target PicoFaceRD_MK80)
    set(_rd_variant 2)
    set(_rd_patch_base 8)
    set(_rd_patch_count 8)
    set(_rd_syms rd_samples_pk4_a=0x1000 rd_samples_pk4_b=0x1000 rd_samples_pk4_m=0x1000
                 rd_phase_exp_table=0x81000 rd_samples_exp_table=0xC1000)
elseif(_rd_model STREQUAL "MKS20")
    set(_rd_target PicoFaceRD_MKS20)
    set(_rd_variant 1)
    set(_rd_patch_base 0)
    set(_rd_patch_count 8)
    set(_rd_syms rd_samples_pk4_a=0x1000 rd_samples_pk4_b=0x81000 rd_samples_pk4_m=0x1000
                 rd_phase_exp_table=0x101000 rd_samples_exp_table=0x141000)
else()
    set(_rd_target PicoFaceRD)
    set(_rd_variant 0)
    set(_rd_patch_base 0)
    set(_rd_patch_count 16)
    set(_rd_syms rd_samples_pk4_a=0x1000 rd_samples_pk4_b=0x81000 rd_samples_pk4_m=0x101000
                 rd_phase_exp_table=0x181000 rd_samples_exp_table=0x1C1000)
endif()

picoface_add_instrument(
    NAME ${_rd_target}
    PROGRAM_NAME "PicoFaceRD"
    USB_PID 0x1052
    DIR ${_rd_dir}

    SOURCES
        # adapter
        src/RD_Instrument.cpp

        # instrument logic
        src/RD_Controller.cpp
        src/RD_Midi.cpp
        src/RD_Synth_Bridge_v2.cpp
        src/rd_effects.cpp

        # replaced core sources
        src/veeprom.cpp

        # libstdc++ exception stubs; only RD pulls in std::vector
        src/rd_cxx_stubs.cpp

        # engine
        src/rd_engine/rd_new_engine.cpp

    INCLUDE_DIRS
        include
        effects
        # The engine sources include their own headers flat ("rom_tables.h",
        # not "rd_engine/rom_tables.h"), so this directory has to be on the
        # search path as well.
        include/rd_engine

    # ---- Optional core modules -------------------------------------------
    CORE_MODULES
        ui_kit     # shared panel look: header, knobs, two-value body, lists

    CORE_EXCLUDE
        veeprom.cpp

    DEFINES
    # RD is the only instrument that does not run at 444 MHz. Both values
    # below must move together; see core/src/pico_hw.cpp.
        PICO_STACK_SIZE=0x1000
        PICO_CORE1_STACK_SIZE=0x1000
        TARGET_RP2350=1
        RD_CLOCK_504=1
        PICOFACE_SYS_CLOCK_HZ=480000000
        PICOFACE_QMI_M0_TIMING_TARGET=${_rd_qmi_target}
    # Which slice of the sixteen patches this build carries.
        RD_PATCH_BASE=${_rd_patch_base}
        RD_PATCH_COUNT=${_rd_patch_count}
)

picoface_use_rom_region(TARGET ${_rd_target} ID RD VARIANT ${_rd_variant}
    SYMBOLS ${_rd_syms})
endforeach()
