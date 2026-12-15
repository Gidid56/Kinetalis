#include "microstate/molecule/molecules.h"
#include "microstate/recorder.h"
#include "simulation/setup.h"

#include <boost/ut.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <sstream>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace microstate;
    using namespace lattice;
    using molecule::SpeciesId;
    constexpr SpeciesId co{1}, oxygen{2};
    constexpr auto vacant{molecule::vacant};

    static_assert(sizeof(SpeciesId) == 2);
    static_assert(IsMoleculeMicrostate<Molecules>);
    static_assert(not IsElementMicrostate<Molecules> and not IsSpinMicrostate<Molecules>);
    static_assert(IsFormatFor<format::XYZ, Molecules>);

    Specification specification()
    {
        using enum math::Axis;
        return {
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = Parameters::all(1600_pm),
            .periodic_boundaries = x | y | z
        };
    }

    molecule::SharedSpecies definitions()
    {
        return std::make_shared<molecule::SpeciesTable const>(
            std::vector{chemistry::species::CO(), chemistry::species::O()});
    }

    struct Model { using Microstate = Molecules; };

    ut::suite<"microstate.molecules"> tests = [] {
        "shared immutable definitions and independently mutable occupations"_test = [] {
            Molecules first{specification(), definitions()};
            Molecules second{first.shared_geometry(), first.shared_species()};
            ut::expect(&first.geometry() == &second.geometry());
            ut::expect(&first.species_table() == &second.species_table());
            ut::expect(first.size() == first.geometry().size());
            ut::expect(first.species_table().size() == std::size_t{2});
            ut::expect(first.species_table().definition(co).formula() == "CO");
            ut::expect(first.species_table().definition(oxygen).formula() == "O");
            ut::expect(first.count(vacant) == first.size());
            first.set_species(0, co);
            first.set_species(1, oxygen);
            first.exchange(0, 1);
            ut::expect(first.species(0) == oxygen);
            ut::expect(first.species(1) == co);
            ut::expect(second.count(vacant) == second.size());
            ut::expect(first.count(co) == std::size_t{1});
            ut::expect(first.count(oxygen) == std::size_t{1});
            ut::expect(std::abs(first.fraction(co).value() - 1. / first.size()) < 1e-12);
            ut::expect(std::abs(first.occupied_fraction().value() - 2. / first.size()) < 1e-12);
            first.fill(oxygen);
            ut::expect(first.count(oxygen) == first.size());
            ut::expect(first.occupied_fraction() == 1.0);
            first.fill(vacant);
            ut::expect(first.occupied_fraction() == 0.0);
        };

        "resolved neighborhoods support occupation mutation"_test = [] {
            Molecules state{specification(), definitions()};
            const auto source{state.site(0).neighbors()};
            const auto target{state.site(source[0]).neighbors()};
            ut::expect(source.source() == Index{0});
            ut::expect(target.source() == source[0]);
            state.set_occupation(source.source(), co);
            state.set_occupation(target, oxygen);
            state.exchange(source, target);
            ut::expect(state.species(source.source()) == oxygen);
            ut::expect(state.species(target.source()) == co);
            state.set_species(target, vacant);
            ut::expect(state.site(target.source()).is_vacant());
            ut::expect(ut::throws<std::out_of_range>([&] { state.set_occupation(source, SpeciesId{3}); }));
            ut::expect(state.species(source.source()) == oxygen);
        };

        "site and neighbor views follow occupations"_test = [] {
            Molecules state{specification(), definitions()};
            const auto center{state.center_site()};
            ut::expect(center.is_vacant());
            state.set_species(center.index(), co);
            ut::expect(center.is_occupied());
            ut::expect(center.species() == co);
            ut::expect(center.position() == state.geometry().position(center.index()));
            std::size_t count{};
            for (auto neighbor : state.neighbors(center))
            {
                ut::expect(neighbor.is_vacant());
                ut::expect(neighbor.species() == state.species(neighbor.index()));
                ++count;
            }
            ut::expect(count == center.max_neighbors());
            ut::expect(state.sites().size() == state.size());
        };

        "invalid IDs and geometry are rejected without mutation"_test = [] {
            Molecules state{specification(), definitions()};
            state.set_species(0, co);
            const auto invalid{SpeciesId{3}};
            ut::expect(ut::throws<std::out_of_range>([&] { state.set_species(0, invalid); }));
            ut::expect(ut::throws<std::out_of_range>([&] { state.fill(invalid); }));
            ut::expect(ut::throws<std::out_of_range>([&] { state.count(invalid); }));
            ut::expect(ut::throws<std::out_of_range>([&] { state.species_table().definition(vacant); }));
            ut::expect(state.species(0) == co);
            ut::expect(ut::throws<std::invalid_argument>([&] {
                Molecules invalid_state{SharedGeometry{}, definitions()};
            }));
            ut::expect(ut::throws<std::invalid_argument>([&] {
                Molecules invalid_state{state.shared_geometry(), molecule::SharedSpecies{}};
            }));
        };

        "setup initializer shares species and supplied geometry"_test = [] {
            auto table{definitions()};
            simulation::Setup<Model> setup;
            setup.geometry.emplace(specification());
            setup.initialize = [table](SharedGeometry geometry, simulation::RNG&) {
                Molecules state{geometry, table};
                state.set_species(0, co);
                return state;
            };
            simulation::RNG rng;
            auto geometry{setup.create_geometry()};
            auto first{setup.create_microstate(rng, geometry)};
            auto second{setup.create_microstate(rng, geometry)};
            ut::expect(first.shared_species() == table);
            ut::expect(first.shared_geometry() == second.shared_geometry());
            second.set_species(0, oxygen);
            ut::expect(first.species(0) == co);
        };

        "XYZ expands species into constituent atoms at lattice anchors"_test = [] {
            Molecules state{specification(), definitions()};
            state.set_species(0, co);
            state.set_species(1, oxygen);
            std::istringstream input{format::XYZ{.precision = 12}.serialize(state)};
            std::size_t count{};
            input >> count;
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::string header;
            std::getline(input, header);
            ut::expect(count == std::size_t{3});
            ut::expect(header.find("site_id:I:1:species_id:I:1:atom_index:I:1:charge:I:1") != std::string::npos);
            for (std::size_t row{}; row < 3; ++row)
            {
                std::string element;
                math::Vector<3> coordinates;
                std::size_t site_id{}, species_id{}, atom_index{};
                int charge{};
                const bool read{static_cast<bool>(input >> element >> coordinates.x() >> coordinates.y()
                    >> coordinates.z() >> site_id >> species_id >> atom_index >> charge)};
                ut::expect(read);
                if (not read) break;
                const std::size_t expected_site{row == 2 ? 1u : 0u};
                const std::size_t expected_atom{row == 1 ? 1u : 0u};
                const auto expected_species{row == 2 ? oxygen : co};
                auto const& atom{state.species_table().definition(expected_species).sites()[expected_atom]};
                const auto expected{((state.geometry().position(static_cast<Index>(expected_site)) + atom.position) / 0.1_nm).values()};
                ut::expect(site_id == expected_site);
                ut::expect(species_id == expected_species);
                ut::expect(atom_index == expected_atom);
                ut::expect(charge == 0);
                ut::expect(element == (row == 0 ? "C" : "O"));
                for (std::size_t axis{}; axis < 3; ++axis)
                    ut::expect(std::abs(coordinates[axis] - expected[axis]) < 1e-9);
            }
            std::string extra;
            ut::expect(not static_cast<bool>(input >> extra));
        };
    };
}
