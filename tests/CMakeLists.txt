# Compile each module once, and link its objects into both the module test
# executable and the combined test_all executable.
function(kinetalis_add_test_suite suite library)
    set(objects kinetalis_test_${suite}_objects)
    set(executable kinetalis_test_${suite})

    add_library(${objects} OBJECT ${ARGN})
    target_link_libraries(${objects} PUBLIC ${library})
    kinetalis_target_defaults(${objects})
    if(MSVC)
        # Template-heavy test suites can exceed the standard COFF section limit.
        target_compile_options(${objects} PRIVATE /bigobj)
    endif()

    add_executable(${executable} "${PROJECT_SOURCE_DIR}/tests/main.cpp")
    target_link_libraries(${executable} PRIVATE ${objects})
    kinetalis_target_defaults(${executable})

    add_test(NAME ${suite} COMMAND ${executable})
    set_tests_properties(${suite} PROPERTIES TIMEOUT 180)
    set_property(GLOBAL APPEND PROPERTY KINETALIS_TEST_OBJECTS ${objects})
    set_property(GLOBAL APPEND PROPERTY KINETALIS_TEST_EXECUTABLES ${executable})
endfunction()

kinetalis_add_test_suite(kmc Kinetalis::core
    kmc/rate_tree.cpp
    kmc/kinetics.cpp
    kmc/simulation.cpp
    kmc/process_slots.cpp
    kmc/observer.cpp
    kmc/analysis_plan.cpp
    kmc/measurements.cpp
    kmc/composition_profile.cpp
)
kinetalis_add_test_suite(metropolis Kinetalis::core
    metropolis/simulation.cpp
)
kinetalis_add_test_suite(catalysis Kinetalis::catalysis
    catalysis/model.cpp
)
kinetalis_add_test_suite(magnetism Kinetalis::magnetism
    magnetism/model.cpp
    magnetism/magnetization.cpp
)
kinetalis_add_test_suite(lattice Kinetalis::core
    lattice/unit_cell.cpp
    lattice/geometry.cpp
    lattice/specification.cpp
    lattice/ordering.cpp
)
kinetalis_add_test_suite(microstate Kinetalis::core
    microstate/elements.cpp
    microstate/molecules.cpp
    microstate/spins.cpp
)
kinetalis_add_test_suite(viewer_trajectory Kinetalis::core
    viewer/trajectory.cpp
    viewer/session.cpp
    viewer/spins.cpp
    viewer/molecules.cpp
)
kinetalis_add_test_suite(utility Kinetalis::core
    utility/file.cpp
    utility/enums.cpp
    utility/sequence.cpp
    utility/compact_indices.cpp
    utility/process.cpp
)
kinetalis_add_test_suite(campaigns Kinetalis::campaigns
    campaigns/catalogue.cpp
    campaigns/construction.cpp
    campaigns/browser.cpp
    campaigns/cli.cpp
)
kinetalis_add_test_suite(batch Kinetalis::batch
    batch/aggregation.cpp
    batch/runner.cpp
)

add_subdirectory(chemistry)
add_subdirectory(dealloying)
add_subdirectory(simulation)
add_subdirectory(math)
add_subdirectory(physics)

# A real executable, visible as a startup target in Visual Studio.
# It contains exactly the same suites as the individual CTest executables.
get_property(test_objects GLOBAL PROPERTY KINETALIS_TEST_OBJECTS)
add_executable(test_all "${PROJECT_SOURCE_DIR}/tests/main.cpp")
target_link_libraries(test_all PRIVATE ${test_objects})
kinetalis_target_defaults(test_all)

# Build everything; executing tests remains an explicit user action.
get_property(test_executables GLOBAL PROPERTY KINETALIS_TEST_EXECUTABLES)
add_custom_target(kinetalis_tests DEPENDS test_all ${test_executables})

# Public headers must not depend on a PCH or a preceding include.
# Generate one independent translation unit per header, excluding fragments
# intended to be included only within another header.
file(GLOB_RECURSE public_headers CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/source/*.h"
    "${PROJECT_SOURCE_DIR}/studies/*.h"
)
list(FILTER public_headers EXCLUDE REGEX "/(pch|literals\\.generated)\\.h$")
if(NOT KINETALIS_BUILD_VIEWER)
    list(FILTER public_headers EXCLUDE REGEX "/source/viewer/|/studies/[^/]+/viewer\\.h$")
elseif(NOT WIN32)
    list(FILTER public_headers EXCLUDE REGEX "/source/viewer/dialog/windows\\.h$")
endif()
list(APPEND public_headers "${PROJECT_SOURCE_DIR}/apps/options.h" "${PROJECT_SOURCE_DIR}/apps/launch.h")
set(header_check_sources)
foreach(header IN LISTS public_headers)
    file(RELATIVE_PATH relative_header "${PROJECT_SOURCE_DIR}" "${header}")
    string(REPLACE "/" "_" check_name "${relative_header}")
    set(check_source "${CMAKE_CURRENT_BINARY_DIR}/header_checks/${check_name}.cpp")
    file(GENERATE OUTPUT "${check_source}" CONTENT "#include \"${relative_header}\"\n")
    list(APPEND header_check_sources "${check_source}")
endforeach()
add_library(kinetalis_header_checks OBJECT EXCLUDE_FROM_ALL
    ${header_check_sources}
    namespace_hygiene.cpp
)
target_include_directories(kinetalis_header_checks PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(kinetalis_header_checks PRIVATE Kinetalis::core Kinetalis::batch Kinetalis::dealloying Kinetalis::magnetism Kinetalis::catalysis)
if(KINETALIS_BUILD_VIEWER)
    target_link_libraries(kinetalis_header_checks PRIVATE Kinetalis::viewer)
endif()
kinetalis_target_defaults(kinetalis_header_checks)
set_target_properties(kinetalis_header_checks PROPERTIES
    DISABLE_PRECOMPILE_HEADERS ON
    UNITY_BUILD OFF
)
