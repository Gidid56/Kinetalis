add_library(kinetalis_catalysis INTERFACE)
add_library(Kinetalis::catalysis ALIAS kinetalis_catalysis)

target_include_directories(kinetalis_catalysis INTERFACE
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/studies>")
target_link_libraries(kinetalis_catalysis INTERFACE Kinetalis::core)

if(KINETALIS_BUILD_VIEWER)
    add_library(kinetalis_catalysis_viewer INTERFACE)
    add_library(Kinetalis::catalysis_viewer ALIAS kinetalis_catalysis_viewer)
    target_link_libraries(kinetalis_catalysis_viewer INTERFACE Kinetalis::catalysis Kinetalis::viewer)
endif()
