#pragma once
#include "examples.h"
#include "custom.h"
#include "dealloying/projects/film_detachment/campaigns.h"
#include "dealloying/projects/mechanism/campaigns.h"
#include "dealloying/projects/monolayer/campaigns.h"
#include "dealloying/projects/nanoparticle/campaigns.h"
#include "dealloying/projects/nanorod/campaigns.h"
#include <string_view>
#include <vector>

namespace study::catalogue
{
    enum class Kind { example, research, custom };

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
        add(example, "catalysis.adsorption", "Reversible CO adsorption at three free energies", examples::adsorption);
        add(example, "catalysis.zgb", "CO oxidation at three impingement fractions", examples::zgb);
        add(example, "magnetism.ising", "Ferromagnetic Ising spins at two temperatures", examples::ising);
        add(example, "magnetism.chiral", "Chiral Heisenberg spins at three magnetic fields", examples::chiral);

        custom_campaigns([&](char const* id, char const* description, auto factory) {
            add(custom, id, description, +factory);
        });

        add(research, "dealloying.validation", "Critical potential scan at 2 at.% Au (large box)", mechanism::critical_potential_validation);
        add(research, "dealloying.critical-potential", "Critical potential versus composition (TST)", mechanism::critical_potential_vs_composition);
        add(research, "dealloying.critical-temperature", "Critical potential versus temperature (TST)", mechanism::critical_potential_vs_temperature);
        add(research, "dealloying.pore-growth", "Directional pore growth and event statistics", mechanism::pore_growth);
        add(research, "dealloying.pore-growth-pilot", "Pore growth pilot (3 replicates, 30 min per sample)", mechanism::pore_growth_pilot);
        add(research, "dealloying.amplitude", "Subcritical amplitude profiles", mechanism::subcritical_amplitude_profiles);
        add(research, "dealloying.passivation", "Subcritical passivation", mechanism::subcritical_passivation);
        add(research, "dealloying.surface-excess", "Maximum surface excess", mechanism::surface_excess_scan);
        add(research, "dealloying.rate-sensitivity", "Sensitivity to elementary rates (TST)", mechanism::rate_sensitivity);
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

    // IDs are also command-line arguments in the viewer's copied command.
    constexpr bool valid_id(std::string_view id)
    {
        return !id.empty() && id.front() != '-' &&
            id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")
                == std::string_view::npos;
    }

    static_assert([] {
        std::vector<std::string_view> ids;
        bool valid = true;
        for_each([&](Entry entry, auto) {
            if (!valid_id(entry.id) || entry.description.empty()) valid = false;
            for (auto id : ids)
                if (id == entry.id) valid = false;
            ids.push_back(entry.id);
        });
        return valid;
    }(), "Campaigns need a description and a unique ID using letters, digits, dots, underscores or hyphens (no leading hyphen).");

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
