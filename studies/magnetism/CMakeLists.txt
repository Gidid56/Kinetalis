add_library(kinetalis_magnetism INTERFACE)
add_library(Kinetalis::magnetism ALIAS kinetalis_magnetism)

target_include_directories(kinetalis_magnetism INTERFACE
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/studies>")
target_link_libraries(kinetalis_magnetism INTERFACE Kinetalis::core)

if(KINETALIS_BUILD_VIEWER)
    add_library(kinetalis_magnetism_viewer INTERFACE)
    add_library(Kinetalis::magnetism_viewer ALIAS kinetalis_magnetism_viewer)
    target_link_libraries(kinetalis_magnetism_viewer INTERFACE Kinetalis::magnetism Kinetalis::viewer)
endif()
