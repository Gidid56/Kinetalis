add_library(kinetalis_dealloying STATIC)
add_library(Kinetalis::dealloying ALIAS kinetalis_dealloying)

target_sources(
    kinetalis_dealloying
    PRIVATE        
        kinetics/electrochemical_interface.cpp
        kinetics/linear_bond_breaking.cpp
        kinetics/composition_dependent.cpp
        kinetics/power_law_bond_energy.cpp
        analysis/electrochemistry.cpp
        kinetics/gtc/gtc.cpp
        kinetics/gtc/geometry.cpp
        kinetics/gtc/environment.cpp
        kinetics/gtc/path_cache.cpp
        analysis/phases.cpp
        analysis/event_flux.cpp
        analysis/regime.cpp
        analysis/pore_extent.cpp
        analysis/plans.cpp
        postprocess/outcomes.cpp
        setups/setups.cpp
        schematics/schematics.cpp
        projects/mechanism/setups.cpp
        projects/mechanism/plans.cpp
        projects/mechanism/postprocess/amplitude_profiles.cpp
        projects/mechanism/postprocess/pore_growth.cpp
        projects/mechanism/campaigns.cpp
        projects/nanoparticle/campaigns.cpp
        projects/film_detachment/profiles.cpp
        projects/film_detachment/setups.cpp
        projects/film_detachment/campaigns.cpp
        projects/nanorod/campaigns.cpp
        projects/monolayer/campaigns.cpp
)

target_include_directories(
    kinetalis_dealloying
    PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/studies>"
)

target_link_libraries(
    kinetalis_dealloying
    PUBLIC
        Kinetalis::core
    PRIVATE
        Kinetalis::batch
)

kinetalis_target_defaults(kinetalis_dealloying)

if(KINETALIS_BUILD_VIEWER)
    add_library(kinetalis_dealloying_viewer STATIC
        visualization/transition_paths.cpp
        visualization/viewer.cpp
    )
    add_library(Kinetalis::dealloying_viewer ALIAS kinetalis_dealloying_viewer)

    target_link_libraries(
        kinetalis_dealloying_viewer
        PUBLIC
            Kinetalis::dealloying
            Kinetalis::viewer
    )

    kinetalis_target_defaults(kinetalis_dealloying_viewer)
endif()
