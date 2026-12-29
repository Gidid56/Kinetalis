add_subdirectory(dealloying)
add_subdirectory(magnetism)
add_subdirectory(catalysis)

add_library(kinetalis_campaigns STATIC campaigns/examples.cpp)
add_library(Kinetalis::campaigns ALIAS kinetalis_campaigns)
target_link_libraries(kinetalis_campaigns PUBLIC
    Kinetalis::dealloying Kinetalis::catalysis Kinetalis::magnetism Kinetalis::batch)
kinetalis_target_defaults(kinetalis_campaigns)
