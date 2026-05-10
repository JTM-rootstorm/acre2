cmake_minimum_required (VERSION 3.10)

set(ACRE_NAME "ACRE2Mumble")

acre_set_build_output()
acre_set_linker_options()

if(WIN32)
    enable_language(ASM_MASM)
    file(GLOB_RECURSE SOURCES *.h *.hpp *.c *.cpp *.asm mumble_includes/*)
else()
    file(GLOB_RECURSE SOURCES *.h *.hpp *.c *.cpp mumble_includes/*)
endif()

include_directories(mumble_includes)

add_library( ${ACRE_NAME} MODULE ${SOURCES} ${GLOBAL_SOURCES})
target_link_libraries(${ACRE_NAME} ACRE2Core ACRE2Shared)
if(ACRE_ENABLE_DIRECTX)
    target_link_libraries(${ACRE_NAME} x3daudio)
endif()
set_target_properties(${ACRE_NAME} PROPERTIES FOLDER ACRE2)
if(WIN32)
    set_target_properties(${ACRE_NAME} PROPERTIES LINK_FLAGS -SAFESEH:NO)
else()
    set_property(TARGET ${ACRE_NAME} PROPERTY POSITION_INDEPENDENT_CODE ON)
    set_target_properties(${ACRE_NAME} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "acre2_mumble_plugin")
endif()
target_compile_features(${ACRE_NAME} PRIVATE cxx_std_17)


# Copy and rename
if(WIN32)
    if(USE_64BIT_BUILD)
        set(FINAL_DLL_NAME acre2_win64.dll)
    else()
        set(FINAL_DLL_NAME acre2_win32.dll)
    endif()

    add_custom_command(TARGET ${ACRE_NAME} POST_BUILD
        # Copy DLL to plugins
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${ACRE_NAME}> ${PROJECT_SOURCE_DIR}/../plugin/mumble/${FINAL_DLL_NAME}
        # Copy PDB to symbols
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:${ACRE_NAME}>/${ACRE_NAME}.pdb ${PROJECT_SOURCE_DIR}/../symbols/${ACRE_ARCH}/${ACRE_NAME}.pdb
    )
endif()
