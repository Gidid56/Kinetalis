add_executable(kinetalis_benchmark main.cpp)
target_link_libraries(kinetalis_benchmark PRIVATE Kinetalis::dealloying Kinetalis::magnetism Kinetalis::catalysis)
kinetalis_target_defaults(kinetalis_benchmark)
