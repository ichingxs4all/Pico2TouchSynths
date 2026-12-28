# PicoFaceD5 - Roland D-50, native LA engine over the original PCM data.
#
# Builds from the repository alone and carries no ROM data: the decoded PCM, the
# parameter tables and the patch banks come from the ROM region, a separate .uf2 the owner builds
# from their own D-50 ROMs with tools/rom_region/make_rom_uf2.py and flashes
# once. Without it the instrument says so on the display.

set(_d5_dir ${PICOFACE_CURRENT_INSTRUMENT_DIR})
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# The sample table is in the repository; only its C++ form is generated, at
# configure time because the header has to exist before the target is declared.
# The same goes for the parameter tables' computed part.
set(_d5_gen ${CMAKE_CURRENT_BINARY_DIR}/PicoFaceD5_gen)
set(_d5_tbl ${CMAKE_SOURCE_DIR}/tools/d5_extract/d5_sample_table.json)
set(_d5_gen_script ${CMAKE_SOURCE_DIR}/tools/d5_extract/d5_make_blob.py)
set(_d5_tables_script ${CMAKE_SOURCE_DIR}/tools/d5_extract/d5_make_tables.py)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${_d5_tbl} ${_d5_gen_script} ${_d5_tables_script})
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${_d5_gen_script} --table-only ${_d5_gen}
    RESULT_VARIABLE _d5_rc
    OUTPUT_VARIABLE _d5_out
    ERROR_VARIABLE  _d5_err)
if(NOT _d5_rc EQUAL 0)
    message(FATAL_ERROR "PicoFaceD5: sample table generation failed\n${_d5_out}${_d5_err}")
endif()
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${_d5_tables_script} --region ${_d5_gen}
    RESULT_VARIABLE _d5_rc
    OUTPUT_VARIABLE _d5_out
    ERROR_VARIABLE  _d5_err)
if(NOT _d5_rc EQUAL 0)
    message(FATAL_ERROR "PicoFaceD5: parameter table generation failed\n${_d5_out}${_d5_err}")
endif()

picoface_add_instrument(
    NAME PicoFaceD5
    PROGRAM_NAME "PicoFaceD5"
    USB_PID 0x1059
    DIR ${_d5_dir}

    SOURCES
        src/D5_Instrument.cpp
        src/D5_Bridge.cpp
        src/D5_Controller.cpp
        src/D5_Midi.cpp
        src/D5_PatchStore.cpp

    INCLUDE_DIRS
        include
        ${_d5_gen}          # d5_pcm_table.h and d5_rom_tables.h, generated

    # ---- Optional core modules -------------------------------------------
    CORE_MODULES
        ui_kit     # shared panel look: header, knobs, two-value body, lists

)

picoface_use_rom_region(TARGET PicoFaceD5 ID D5
    SYMBOLS d5_pcm_blob=0x1000)
