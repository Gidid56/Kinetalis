include_guard(GLOBAL)

function(kinetalis_embed_build_info target)
    set(generated_dir "${CMAKE_CURRENT_BINARY_DIR}/build_info/$<CONFIG>")
    set(config_flags "")
    if(CMAKE_CONFIGURATION_TYPES)
        set(configurations ${CMAKE_CONFIGURATION_TYPES})
    elseif(CMAKE_BUILD_TYPE)
        set(configurations ${CMAKE_BUILD_TYPE})
    endif()
    foreach(configuration IN LISTS configurations)
        string(TOUPPER "${configuration}" upper)
        string(APPEND config_flags "$<$<CONFIG:${configuration}>:${CMAKE_CXX_FLAGS_${upper}}>")
    endforeach()

    # Configuration-dependent information is resolved by CMake, not at run time.
    file(GENERATE OUTPUT "${generated_dir}/settings.txt" CONTENT
        "[Software]\nname = Kinetalis\nversion = ${PROJECT_VERSION}\n\n[Build]\ncompiler = ${CMAKE_CXX_COMPILER_ID}\ncompiler_version = ${CMAKE_CXX_COMPILER_VERSION}\nconfiguration = $<CONFIG>\nsystem = ${CMAKE_SYSTEM_NAME}\narchitecture = ${CMAKE_SYSTEM_PROCESSOR}\npointer_bytes = ${CMAKE_SIZEOF_VOID_P}\ncxx_standard = ${KINETALIS_CXX_STANDARD}\ncxx_flags = ${CMAKE_CXX_FLAGS} ${config_flags}\ncore_compile_options = $<JOIN:$<TARGET_PROPERTY:${target},COMPILE_OPTIONS>, >\nlto = $<IF:$<BOOL:$<TARGET_PROPERTY:${target},INTERPROCEDURAL_OPTIMIZATION>>,on,off>\n")

    set(settings_file "${generated_dir}/settings.txt")
    set(output_file "${generated_dir}/build_info.cpp")
    set(writer "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/WriteBuildInfo.cmake")

    if(KINETALIS_BUILD_BATCH OR KINETALIS_BUILD_BENCHMARK)
        find_package(Git QUIET)

        # Publication and benchmark runs need the current revision and dirty status, even
        # when the rest of the build is up to date.
        add_custom_target(kinetalis_build_info_refresh
            COMMAND "${CMAKE_COMMAND}"
                "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
                "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
                "-DSETTINGS_FILE=${settings_file}"
                "-DOUTPUT_FILE=${output_file}"
                -P "${writer}"
            BYPRODUCTS "${output_file}"
            COMMENT "Refreshing Kinetalis build provenance"
            VERBATIM
        )
        add_dependencies(${target} kinetalis_build_info_refresh)
    else()
        # Other configurations need only stable compiler/version metadata.
        # Regenerate when settings or the writer change; never invoke Git.
        add_custom_command(
            OUTPUT "${output_file}"
            COMMAND "${CMAKE_COMMAND}"
                "-DSETTINGS_FILE=${settings_file}"
                "-DOUTPUT_FILE=${output_file}"
                -P "${writer}"
            DEPENDS "${settings_file}" "${writer}"
            COMMENT "Generating Kinetalis build information"
            VERBATIM
        )
    endif()

    target_sources(${target} PRIVATE "${output_file}")
    set_source_files_properties("${output_file}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endfunction()
