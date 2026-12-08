include_guard(GLOBAL)

function(kinetalis_target_defaults target)
    # Keep CMake 3.25 compatibility: older CMake versions do not map cxx_std_26
    # to the available compiler switches. The explicit C++26 mode takes precedence
    # over the CMake-managed minimum and propagates to consumers of our headers.
    # Kinetalis targets are C++ only; keep the flags language-independent so
    # file(GENERATE) can record them in a single build-provenance file.
    target_compile_features(${target} PUBLIC cxx_std_23)

    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        if(MSVC_VERSION LESS 1952)
            message(FATAL_ERROR "Kinetalis requires MSVC Build Tools 14.52 or newer for /Zc:cmath.")
        endif()
        target_compile_options(${target} PUBLIC
            /std:c++latest
            /Zc:cmath
        )
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
            message(FATAL_ERROR "Kinetalis requires GCC 14 or newer for C++26 mode.")
        endif()
        target_compile_options(${target} PUBLIC -std=c++26)
    else()
        target_compile_features(${target} PUBLIC cxx_std_26)
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)

        if(KINETALIS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)

        if(KINETALIS_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()

    if(KINETALIS_ENABLE_PCH)
        target_precompile_headers(
            ${target}
            PRIVATE
                "${PROJECT_SOURCE_DIR}/source/pch.h"
        )
    endif()

    if(KINETALIS_ENABLE_CLANG_TIDY)
        set(clang_tidy_command "${KINETALIS_CLANG_TIDY}")
        if(MSVC)
            list(APPEND clang_tidy_command "--extra-arg=/EHsc")
        endif()
        set_property(TARGET ${target} PROPERTY CXX_CLANG_TIDY ${clang_tidy_command})
    endif()
endfunction()
