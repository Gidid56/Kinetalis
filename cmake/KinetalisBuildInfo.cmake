include_guard(GLOBAL)

function(kinetalis_embed_build_info target)
    find_package(Git QUIET)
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
        "[Software]\nname = Kinetalis\nversion = ${PROJECT_VERSION}\n\n[Build]\ncompiler = ${CMAKE_CXX_COMPILER_ID}\ncompiler_version = ${CMAKE_CXX_COMPILER_VERSION}\nconfiguration = $<CONFIG>\nsystem = ${CMAKE_SYSTEM_NAME}\narchitecture = ${CMAKE_SYSTEM_PROCESSOR}\npointer_bytes = ${CMAKE_SIZEOF_VOID_P}\ncxx_standard = ${KINETALIS_CXX_STANDARD}\ncxx_flags = ${CMAKE_CXX_FLAGS} ${config_flags}\ncore_compile_options = $<JOIN:$<TARGET_PROPERTY:${target},COMPILE_OPTIONS>, >\n")

    # This target runs for every build. The generated translation unit changes
    # only when provenance changes, including on incremental builds.
    add_custom_target(kinetalis_build_info_refresh
        COMMAND "${CMAKE_COMMAND}"
            "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
            "-DSETTINGS_FILE=${generated_dir}/settings.txt"
            "-DOUTPUT_FILE=${generated_dir}/build_info.cpp"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/WriteBuildInfo.cmake"
        BYPRODUCTS "${generated_dir}/build_info.cpp"
        COMMENT "Refreshing Kinetalis build provenance"
        VERBATIM
    )
    target_sources(${target} PRIVATE "${generated_dir}/build_info.cpp")
    add_dependencies(${target} kinetalis_build_info_refresh)
endfunction()
