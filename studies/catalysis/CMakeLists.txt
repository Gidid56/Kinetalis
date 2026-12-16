add_library(kinetalis_catalysis STATIC parameters.cpp schematics/schematics.cpp)
add_library(Kinetalis::catalysis ALIAS kinetalis_catalysis)

target_include_directories(kinetalis_catalysis PUBLIC
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/studies>")
target_link_libraries(kinetalis_catalysis PUBLIC Kinetalis::core)
kinetalis_target_defaults(kinetalis_catalysis)

if(KINETALIS_BUILD_VIEWER)
    add_library(kinetalis_catalysis_viewer INTERFACE)
    add_library(Kinetalis::catalysis_viewer ALIAS kinetalis_catalysis_viewer)
    target_link_libraries(kinetalis_catalysis_viewer INTERFACE Kinetalis::catalysis Kinetalis::viewer)
endif()
