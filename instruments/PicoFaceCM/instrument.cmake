# PicoFaceCM - Roland CM-32L: mt32emu's synthesis core over the original ROMs,
# rendering on both cores.
#
# Builds from the repository alone and carries no ROM data: the CM-32L's control
# ROM (v1.02) and PCM ROM come from the ROM region, a separate .uf2 the owner
# builds from their own files with tools/rom_region/make_rom_uf2.py and flashes
# once. Without it the instrument says so on the display.

set(_cm_dir ${PICOFACE_CURRENT_INSTRUMENT_DIR})

find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(_cm_gen ${CMAKE_CURRENT_BINARY_DIR}/PicoFaceCM_gen)
file(MAKE_DIRECTORY ${_cm_gen})

# The engine's lookup tables are computed, not committed: three of the six
# coincide with tables in the control ROM, and only generating rules belong in
# the repository. The script stops if its result is not upstream mt32emu's.
set(_cm_tables_script ${CMAKE_SOURCE_DIR}/tools/cm_extract/cm_make_tables.py)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_cm_tables_script})
if(NOT EXISTS ${_cm_gen}/TablesData.inc OR
   ${_cm_tables_script} IS_NEWER_THAN ${_cm_gen}/TablesData.inc)
    execute_process(
        COMMAND ${Python3_EXECUTABLE} ${_cm_tables_script} ${_cm_gen}/TablesData.inc
        RESULT_VARIABLE _cm_rc
        ERROR_VARIABLE  _cm_err
        ERROR_STRIP_TRAILING_WHITESPACE)
    if(NOT _cm_rc EQUAL 0)
        message(STATUS "PicoFaceCM: skipped - ${_cm_err}")
        return()
    endif()
endif()

# The engine: mt32emu's synthesis core, see mt32emu/README.md for what was
# left out and what was changed. MidiStreamParser is not among the sources -
# the core parses MIDI.
# HotPath.cpp is the per-sample path as one translation unit: it includes
# LA32Ramp, LA32WaveGenerator, TVA, TVF, TVP and Partial, which are therefore
# not listed here.
set(_cm_engine
    Analog.cpp BReverbModel.cpp Display.cpp File.cpp HotPath.cpp
    LA32FloatWaveGenerator.cpp
    Part.cpp PartialManager.cpp Poly.cpp ROMInfo.cpp
    Synth.cpp Tables.cpp sha1/sha1.cpp)
list(TRANSFORM _cm_engine PREPEND mt32emu/)

picoface_add_instrument(
    NAME PicoFaceCM
    PROGRAM_NAME "PicoFaceCM"
    USB_PID 0x105C
    DIR ${_cm_dir}

    SOURCES
        src/CM_Instrument.cpp
        src/CM_Controller.cpp
        ${_cm_engine}

    INCLUDE_DIRS
        include
        mt32emu
        ${_cm_gen}          # TablesData.inc, generated

    DEFINES
        # The renderer keeps six buffers of this length; the core asks for
        # far shorter blocks than upstream's 4096.
        MT32EMU_MAX_SAMPLES_PER_RUN=256
        # core1 runs half of the engine; give both cores a whole scratch bank.
        PICO_STACK_SIZE=0x1000
        PICO_CORE1_STACK_SIZE=0x1000

    CORE_MODULES
        ui_kit     # shared panel look: header, two-value body, name page, diagnostics
)

picoface_use_rom_region(TARGET PicoFaceCM ID CM
    SYMBOLS cm_control_rom=0x1000 cm_control_rom_end=0x11000
            cm_pcm_words=0x11000  cm_pcm_words_end=0x111000)
