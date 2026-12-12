add_library(kinetalis_magnetism INTERFACE)
add_library(Kinetalis::magnetism ALIAS kinetalis_magnetism)

target_include_directories(kinetalis_magnetism INTERFACE
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/studies>")
target_link_libraries(kinetalis_magnetism INTERFACE Kinetalis::core)
