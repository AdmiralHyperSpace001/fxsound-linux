cmake_minimum_required(VERSION 3.22)
project(FxSoundLinuxKernels LANGUAGES C)

include(CTest)
find_package(Git REQUIRED)

set(FXSOUND_SOURCE "" CACHE PATH "Path to the original FxSound app Git checkout")
if(NOT FXSOUND_SOURCE)
    message(FATAL_ERROR "Set FXSOUND_SOURCE to the original FxSound app Git checkout.")
endif()

set(revision_file "${CMAKE_CURRENT_SOURCE_DIR}/upstream-revision.txt")
set(abi_patch "${CMAKE_CURRENT_SOURCE_DIR}/linux-kernel-abi.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${revision_file}" "${abi_patch}")
file(STRINGS "${revision_file}" revision LIMIT_COUNT 1)

set(staging "${CMAKE_CURRENT_BINARY_DIR}/upstream")
set(archive "${CMAKE_CURRENT_BINARY_DIR}/upstream-dsp.tar")
file(MAKE_DIRECTORY "${staging}")
execute_process(
    COMMAND "${GIT_EXECUTABLE}" -C "${FXSOUND_SOURCE}" archive
            "--output=${archive}" "${revision}"
            dsp/ptutil/include dsp/ptechDsp/Aural/Aural032 dsp/ptechDsp/wide/Wide32
    COMMAND_ERROR_IS_FATAL ANY
)
file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${staging}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}"
            "${GIT_EXECUTABLE}" apply --unidiff-zero "${abi_patch}"
    WORKING_DIRECTORY "${staging}"
    COMMAND_ERROR_IS_FATAL ANY
)

add_library(fxsound_dsp_kernels STATIC
    "${staging}/dsp/ptechDsp/Aural/Aural032/Auralp32.c"
    "${staging}/dsp/ptechDsp/wide/Wide32/Wide32.c"
)
target_include_directories(fxsound_dsp_kernels PUBLIC "${staging}/dsp/ptutil/include")
target_compile_features(fxsound_dsp_kernels PRIVATE c_std_11)
target_compile_definitions(fxsound_dsp_kernels PRIVATE
    PT_NON_MFC DSPSOFT_TARGET PT_DSP_BUILD=PT_DSP_DFX
)
target_compile_options(fxsound_dsp_kernels PRIVATE -fno-strict-aliasing -ffp-contract=off)
target_link_libraries(fxsound_dsp_kernels PUBLIC m)

if(BUILD_TESTING)
    add_executable(fxsound_dsp_kernel_test kernel_test.c)
    target_compile_features(fxsound_dsp_kernel_test PRIVATE c_std_11)
    target_compile_definitions(fxsound_dsp_kernel_test PRIVATE DSPSOFT_TARGET)
    target_link_libraries(fxsound_dsp_kernel_test PRIVATE fxsound_dsp_kernels)
    add_test(NAME original_dsp_kernels COMMAND fxsound_dsp_kernel_test)
endif()
