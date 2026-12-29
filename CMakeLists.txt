cmake_minimum_required(VERSION 3.25)

project(
    Kinetalis
    VERSION 0.8.0
    DESCRIPTION "Lattice-based Monte Carlo simulation framework"
    LANGUAGES C CXX
)

option(KINETALIS_BUILD_BATCH "Build the batch application" ON)
option(KINETALIS_BUILD_VIEWER "Build the interactive Magnum viewer" OFF)
option(KINETALIS_BUILD_TESTS "Build Kinetalis test executables" ON)
option(KINETALIS_BUILD_BENCHMARK "Build Kinetalis benchmark executable" OFF)
option(KINETALIS_ENABLE_PCH "Use precompiled headers" ON)
option(KINETALIS_ENABLE_CLANG_TIDY "Run clang-tidy on Kinetalis sources" OFF)
option(KINETALIS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

set(KINETALIS_CXX_STANDARD 26)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/$<CONFIG>/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/$<CONFIG>/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/$<CONFIG>/lib")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(KinetalisExternalDependencies)
include(KinetalisTargetDefaults)

if(KINETALIS_ENABLE_CLANG_TIDY)
    find_program(
        KINETALIS_CLANG_TIDY
        NAMES clang-tidy
        REQUIRED
    )

    message(STATUS "Using clang-tidy: ${KINETALIS_CLANG_TIDY}")
endif()

kinetalis_add_external_dependencies()

add_subdirectory(apps)
add_subdirectory(source)
add_subdirectory(studies)
add_subdirectory(tools)

if(TARGET kinetalis_batch)
    find_program(SBATCH_EXECUTABLE sbatch)

    if(SBATCH_EXECUTABLE)
        set(KINETALIS_SLURM_CAMPAIGN "" CACHE STRING "Campaign ID for the Slurm submission targets")
        set(KINETALIS_SLURM_WALLTIME "" CACHE STRING "Optional Slurm job walltime")
        set(KINETALIS_SLURM_POSTPROCESS_DIR "" CACHE STRING "Saved campaign directory (absolute or relative to WORK/kinetalis)")

        set(kinetalis_sbatch_args "--chdir=$ENV{HOME}")
        if(NOT KINETALIS_SLURM_WALLTIME STREQUAL "")
            list(APPEND kinetalis_sbatch_args "--time=${KINETALIS_SLURM_WALLTIME}")
        endif()

        if(KINETALIS_SLURM_CAMPAIGN STREQUAL "")
            add_custom_target(submit_batch
                COMMAND ${CMAKE_COMMAND} -E echo "Set KINETALIS_SLURM_CAMPAIGN to a campaign ID and reconfigure before submitting."
                COMMAND ${CMAKE_COMMAND} -E false
                VERBATIM
            )
        else()
            add_custom_target(submit_batch
                COMMAND
                    ${CMAKE_COMMAND} -E make_directory "$ENV{HOME}/slurm"
                COMMAND
                    "${SBATCH_EXECUTABLE}"
                    ${kinetalis_sbatch_args}
                    "${CMAKE_SOURCE_DIR}/cmake/slurm_batch.sh"
                    "$<TARGET_FILE:kinetalis_batch>"
                    "${KINETALIS_SLURM_CAMPAIGN}"
                DEPENDS kinetalis_batch
                COMMENT "Submitting ${KINETALIS_SLURM_CAMPAIGN} to Slurm"
                VERBATIM
            )
        endif()

        if(KINETALIS_SLURM_CAMPAIGN STREQUAL "" OR KINETALIS_SLURM_POSTPROCESS_DIR STREQUAL "")
            add_custom_target(submit_postprocess
                COMMAND ${CMAKE_COMMAND} -E echo "Set KINETALIS_SLURM_CAMPAIGN and KINETALIS_SLURM_POSTPROCESS_DIR before submitting."
                COMMAND ${CMAKE_COMMAND} -E false
                VERBATIM
            )
        else()
            set(kinetalis_postprocess_args ${kinetalis_sbatch_args}
                "--job-name=kinetalis-postprocess" "--cpus-per-task=1" "--mem=8G")
            if(KINETALIS_SLURM_WALLTIME STREQUAL "")
                list(APPEND kinetalis_postprocess_args "--time=02:30:00")
            endif()

            add_custom_target(submit_postprocess
                COMMAND
                    ${CMAKE_COMMAND} -E make_directory "$ENV{HOME}/slurm"
                COMMAND
                    "${SBATCH_EXECUTABLE}"
                    ${kinetalis_postprocess_args}
                    "${CMAKE_SOURCE_DIR}/cmake/slurm_batch.sh"
                    "$<TARGET_FILE:kinetalis_batch>"
                    "${KINETALIS_SLURM_CAMPAIGN}"
                    "${KINETALIS_SLURM_POSTPROCESS_DIR}"
                DEPENDS kinetalis_batch
                COMMENT "Submitting postprocessing for ${KINETALIS_SLURM_CAMPAIGN} to Slurm"
                VERBATIM
            )
        endif()
    endif()
endif()

if(KINETALIS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
