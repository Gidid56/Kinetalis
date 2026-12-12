add_executable(kinetalis_magnetism_viewer main.cpp)
target_link_libraries(kinetalis_magnetism_viewer PRIVATE Kinetalis::magnetism_viewer)
kinetalis_target_defaults(kinetalis_magnetism_viewer)

set_target_properties(kinetalis_magnetism_viewer PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:kinetalis_magnetism_viewer>")

add_custom_command(TARGET kinetalis_magnetism_viewer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:kinetalis_magnetism_viewer>/resources/fonts"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/resources/fonts/Inter Regular.ttf"
        "$<TARGET_FILE_DIR:kinetalis_magnetism_viewer>/resources/fonts/"
    VERBATIM)
