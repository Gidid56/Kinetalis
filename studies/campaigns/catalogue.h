#pragma once
#include "examples.h"
#include "dealloying/projects/film_detachment/campaigns.h"
#include "dealloying/projects/mechanism/campaigns.h"
#include "dealloying/projects/monolayer/campaigns.h"
#include "dealloying/projects/nanoparticle/campaigns.h"
#include "dealloying/projects/nanorod/campaigns.h"
#include <string_view>

namespace study::catalogue
{
    enum class Kind { example, research };

    struct Entry
    {
        std::string_view id;
        std::string_view description;
        Kind kind;
    };

    // Keep the factory typed until the application chooses how to launch it.
    // Enumeration passes function pointers only and never builds a setup.
    constexpr void for_each(auto&& visitor)
    {
        namespace project = dealloying::project;
        namespace mechanism = project::mechanism;
        auto add = [&](Kind kind, std::string_view id, std::string_view description, auto factory) {
            visitor(Entry{id, description, kind}, factory);
        };

        using enum Kind;
        add(example, "dealloying.cavity", "Internal pore growth at two potentials", examples::cavity);
        add(example, "dealloying.nanoparticle", "Dealloying at two particle radii", examples::nanoparticle);
        add(example, "catalysis.adsorption", "Reversible CO adsorption on Pd(100)", examples::adsorption);
        add(example, "catalysis.zgb", "CO oxidation at two impingement fractions", examples::zgb);
        add(example, "magnetism.ising", "Ferromagnetic Ising spins at two temperatures", examples::ising);
        add(example, "magnetism.chiral", "Heisenberg spins with chiral interactions", examples::chiral);

        add(research, "dealloying.validation", "Critical potential scan at 2 at.% Au (large box)", mechanism::critical_potential_validation);
        add(research, "dealloying.critical-potential", "Critical potential versus composition", mechanism::critical_potential_vs_composition);
        add(research, "dealloying.critical-temperature", "Critical potential versus temperature", mechanism::critical_potential_vs_temperature);
        add(research, "dealloying.pore-growth", "Directional pore growth and event statistics", mechanism::pore_growth);
        add(research, "dealloying.amplitude", "Subcritical amplitude profiles", mechanism::subcritical_amplitude_profiles);
        add(research, "dealloying.passivation", "Subcritical passivation", mechanism::subcritical_passivation);
        add(research, "dealloying.surface-excess", "Maximum surface excess", mechanism::surface_excess_scan);
        add(research, "dealloying.rate-sensitivity", "Sensitivity to elementary rates", mechanism::rate_sensitivity);
        add(research, "dealloying.bifurcation-radius", "Bifurcation radius versus composition", mechanism::bifurcation_radius);

        add(research, "dealloying.particle-scan", "Particle size and composition scan", project::nanoparticle::size_scan);
        add(research, "dealloying.nanorod", "Nanorod size scan", project::nanorod::size_scan);
        add(research, "dealloying.junction", "Nanorod junction size scan", project::nanorod::junction_scan);
        add(research, "dealloying.monolayer", "Monolayer dealloying", project::monolayer::dealloying);
        add(research, "dealloying.coarsening", "Monolayer lattice-gas coarsening", project::monolayer::coarsening);
        add(research, "dealloying.film", "Uniform film detachment", project::film_detachment::uniform_film);
        add(research, "dealloying.pillar", "Supported pillar", project::film_detachment::pillar);
        add(research, "dealloying.profiles", "Film composition profiles", project::film_detachment::composition_profiles);
        add(research, "dealloying.decay-length", "Film composition decay lengths", project::film_detachment::decay_length_scan);
    }

    // Exact matching only. Unknown IDs never fall back to a production run.
    bool visit(std::string_view id, auto&& visitor)
    {
        bool found{};
        for_each([&](Entry entry, auto factory) {
            if (!found && entry.id == id)
            {
                found = true;
                visitor(entry, factory());
            }
        });
        return found;
    }
}
