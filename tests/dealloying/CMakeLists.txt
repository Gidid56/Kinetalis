kinetalis_add_test_suite(dealloying Kinetalis::dealloying
    configurations/internal_cavity.cpp
    configurations/thin_film.cpp
    configurations/nanoparticle.cpp
    configurations/nanorod.cpp
    configurations/monolayer.cpp
    projects/composition_gradient/profiles.cpp
    schematics/passivation.cpp
    kinetics/composition_dependent.cpp
    kinetics/linear_bond_breaking.cpp
    kinetics/power_law_bond_energy.cpp
    kinetics/gtc.cpp
    analysis/pore_extent.cpp
    analysis/regime.cpp
    analysis/site_population.cpp
    projects/mechanism/pore_growth.cpp
    projects/mechanism/calibration.cpp
)
