#include "microstate/element/elements.h"
#include "microstate/recorder.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <concepts>
#include <format>
#include <string>
#include <sstream>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;
    using microstate::Elements;
    using enum chemistry::Element;

    template <class Environment = microstate::element::Coordination>
    Elements<Environment> make_fcc()
    {
        using enum math::Axis;
        Elements<Environment> crystal{ Specification{
            .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
            .scale = Parameters::all(1600_pm),
            .periodic_boundaries = x | y | z
        } };
        crystal.fill(Au);
        return crystal;
    }

    void expect_coordination_consistent(auto const& crystal)
    {
        constexpr std::array species{ none, Ag, Au, Cu };
        for (auto site : crystal.sites())
        {
            auto const occupied{ std::ranges::count_if(crystal.neighbors(site), [](auto neighbor) {
                return neighbor.is_occupied();
            }) };
            ut::expect(ut::eq(static_cast<std::size_t>(site.coordination()),
                static_cast<std::size_t>(occupied)));
            ut::expect(ut::eq(site.vacant_neighbors(),
                site.max_neighbors() - static_cast<std::size_t>(occupied)));

            for (auto element : species)
            {
                auto const expected{ std::ranges::count_if(crystal.neighbors(site), [element](auto neighbor) {
                    return neighbor.element() == element;
                }) };
                ut::expect(ut::eq(static_cast<std::size_t>(site.coordination(element)),
                    static_cast<std::size_t>(expected)));
            }
        }
        ut::expect(ut::eq(crystal.number_atoms(), static_cast<std::size_t>(
            std::ranges::count_if(crystal.sites(), [](auto site) { return site.is_occupied(); }))));
    }

    static_assert(microstate::IsMicrostate<Elements<>>);
    static_assert(microstate::IsElementMicrostate<Elements<>>);
    static_assert(std::same_as<decltype(std::declval<Elements<> const&>().geometry()), Geometry const&>);

    ut::suite<"microstate.elements"> atomic_tests = [] {
        "resolved neighborhoods preserve coordination during mutation"_test = [] {
            auto compare = []<class Environment>() {
                auto reference{make_fcc<Environment>()};
                auto cached{reference};
                const auto source{Index{0}};
                const auto neighbors{cached.site(source).neighbors()};
                ut::expect(neighbors.source() == source);
                const auto target{neighbors[0]};
                const auto target_neighbors{cached.site(target).neighbors()};
                ut::expect(target_neighbors.source() == target);

                reference.set_element(target, none);
                cached.set_occupation(target_neighbors, none);
                reference.set_element(source, Ag);
                cached.set_element(neighbors, Ag);
                reference.exchange(source, target);
                cached.exchange(neighbors, target_neighbors);

                expect_coordination_consistent(cached);
                for (auto site : reference.sites())
                {
                    ut::expect(cached.element(site.index()) == site.element());
                    ut::expect(cached.coordination(site.index()) == site.coordination());
                    ut::expect(cached.coordination(site.index(), Ag) == site.coordination(Ag));
                    ut::expect(cached.coordination(site.index(), Au) == site.coordination(Au));
                }
            };
            compare.template operator()<microstate::element::Coordination>();
            compare.template operator()<microstate::element::ElementCoordination<Ag, Au>>();
        };

        "extended XYZ retains full-state coordination and lattice site identifiers"_test = [] {
            auto crystal{make_fcc()};
            crystal.set_element(0, none);
            crystal.set_element(1, Ag);
            crystal.set_label("Ag Au test");

            for (bool bulk : {false, true})
            {
                std::istringstream input{crystal.to_xyz_file(bulk)};
                std::size_t count{};
                input >> count;
                input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                std::string header;
                std::getline(input, header);
                ut::expect(header.find("Properties=species:S:1:pos:R:3:id:I:1:n_neighb:I:1") != std::string::npos);
                ut::expect(header.find("Lattice=\"") != std::string::npos);
                ut::expect(header.find("Origin=\"") != std::string::npos);
                ut::expect(header.find("pbc=\"T T T\"") != std::string::npos);
                ut::expect(header.find("Label=\"Ag Au test\"") != std::string::npos);
                ut::expect(count == (bulk ? crystal.number_atoms() : crystal.surface_atoms()));

                std::size_t rows{};
                for (auto site : crystal.sites())
                {
                    if (not site.is_occupied() or (not bulk and not site.is_surface())) continue;

                    std::string element;
                    double x{}, y{}, z{};
                    std::uint64_t id{};
                    unsigned coordination{};
                    const bool read{static_cast<bool>(input >> element >> x >> y >> z >> id >> coordination)};
                    ut::expect(read);
                    if (not read) break;
                    ut::expect(element == std::string{symbol(site.element())});
                    ut::expect(id == static_cast<std::uint64_t>(site.index()));
                    ut::expect(coordination == static_cast<unsigned>(site.coordination()));
                    ++rows;
                }
                ut::expect(rows == count);
                std::string extra;
                ut::expect(not static_cast<bool>(input >> extra));
            }
        };

        "XYZ format preserves bulk and terminal snapshot options"_test = [] {
            auto crystal{make_fcc()};
            microstate::format::XYZ surface{ .precision = 8 };
            microstate::format::XYZ full{ .save_bulk = true, .precision = 8 };
            ut::expect(surface.serialize(crystal) == crystal.to_xyz_file(false, 8));
            auto const terminal{surface.serialize_final(crystal)};
            ut::expect(terminal.has_value());
            if (terminal) ut::expect(*terminal == crystal.to_xyz_file(true, 8));
            ut::expect(full.serialize(crystal) == crystal.to_xyz_file(true, 8));
            ut::expect(not full.serialize_final(crystal).has_value());
        };

        "atomic fractions retain occupancy semantics"_test = [] {
            auto crystal{ make_fcc() };
            static_assert(std::same_as<decltype(crystal.solid_fraction()), physics::Fraction>);
            static_assert(std::same_as<decltype(crystal.fraction(Au)), physics::Fraction>);

            ut::expect(crystal.solid_fraction() == 1.0);
            ut::expect(crystal.fraction(Au) == 1.0);
            ut::expect(crystal.fraction(Ag) == 0.0);

            crystal.set_element(0, none);
            const auto vacancy_fraction{ 1.0 / static_cast<double>(crystal.size()) };
            ut::expect(crystal.fraction(none) == vacancy_fraction);
            ut::expect(physics::is_close(crystal.solid_fraction(),
                physics::Fraction{ 1.0 - vacancy_fraction }));
        };

        "geometry and occupation settings are independent"_test = [] {
            auto crystal{ make_fcc() };
            const auto geometry_text{ std::format("{}", crystal.geometry()) };
            const auto before{ std::format("{}", crystal) };
            ut::expect(geometry_text.find("Bravais lattice = cF") != std::string::npos);
            ut::expect(geometry_text.find("Neighbor cutoff = ") != std::string::npos);
            ut::expect(geometry_text.find(std::format("Site count = {}", crystal.size())) != std::string::npos);
            ut::expect(geometry_text.find("[Site composition]") == std::string::npos);
            ut::expect(before.find("Vacancy count = 0") != std::string::npos);
            crystal.set_element(0, none);
            const auto after{ std::format("{}", crystal) };
            ut::expect(after.find("Vacancy count = 1") != std::string::npos);
            ut::expect(after.find(std::format("Atom count = {}", crystal.size() - 1)) != std::string::npos);
            ut::expect(after.find("[Site composition]") != std::string::npos);
            ut::expect(after.find("Neighbor cutoff") == std::string::npos);
            ut::expect(std::format("{}", crystal.geometry()) == geometry_text);
        };

        "arbitrary cached species are supported by the core library"_test = [] {
            using State = microstate::Elements<microstate::element::ElementCoordination<chemistry::Element::Cu>>;
            const lattice::Specification specification{
                .unit_cell = lattice::UnitCell::conventional<lattice::Bravais::cP>(400_pm),
                .scale = lattice::Coordinate{3., 3., 3.}
            };
            State state{specification};
            state.fill(chemistry::Element::Cu);
            ut::expect(state.number_atoms() == state.size());
            ut::expect(state.coordination(0, chemistry::Element::Cu) == state.coordination(0));
            ut::expect(not state.to_xyz_file(true).empty());
        };

        "compiled atomic operations agree across environment types"_test = [] {
            using Environment = microstate::element::ElementCoordination<Ag, Au>;
            auto plain{ make_fcc() };
            Elements<Environment> cached{ plain.shared_geometry() };
            constexpr std::array basis{ Ag, Au, Au, Cu };
            plain.fill_basis(basis);
            cached.fill_basis(basis);
            plain.set_element(0, none);
            cached.set_element(0, none);

            ut::expect(plain.number_atoms() == cached.number_atoms());
            ut::expect(plain.solid_fraction() == cached.solid_fraction());
            ut::expect(plain.fraction(Ag) == cached.fraction(Ag));
            ut::expect(plain.broken_bonds() == cached.broken_bonds());
            ut::expect(plain.surface_atoms() == cached.surface_atoms());
            ut::expect(std::format("{}", plain) == std::format("{}", cached));
            ut::expect(plain.to_xyz_file(true) == cached.to_xyz_file(true));
        };

        "atomic state requires a non-null geometry"_test = [] {
            ut::expect(ut::throws<std::invalid_argument>([] {
                Elements<> crystal{ SharedGeometry{} };
            }));
        };

        "occupation updates coordination"_test = [] {
            auto crystal{ make_fcc() };
            auto site{ crystal.site(static_cast<Index>(crystal.size() / 2)) };
            auto adjacent{ *crystal.neighbors(site).begin() };
            auto const initial_atoms{ crystal.number_atoms() };

            expect_coordination_consistent(crystal);

            crystal.set_element(site.index(), none);
            ut::expect(site.is_vacant());
            ut::expect(ut::eq(crystal.number_atoms(), initial_atoms - 1));
            expect_coordination_consistent(crystal);

            crystal.set_element(adjacent.index(), none);
            ut::expect(ut::eq(crystal.number_atoms(), initial_atoms - 2));
            expect_coordination_consistent(crystal);

            crystal.set_element(site.index(), Ag);
            ut::expect(site.is_occupied());
            ut::expect(ut::eq(crystal.number_atoms(), initial_atoms - 1));
            expect_coordination_consistent(crystal);

            crystal.set_element(adjacent.index(), Au);
            ut::expect(ut::eq(crystal.number_atoms(), initial_atoms));
            expect_coordination_consistent(crystal);

            crystal.set_element(site.index(), Au);
            expect_coordination_consistent(crystal);
            crystal.set_element(site.index(), Au);
        };

        "selected element caches handle uncached species and exchanges"_test = [] {
            using Environment = microstate::element::ElementCoordination<Ag, Au>;
            auto crystal{ make_fcc<Environment>() };
            crystal.set_element(0, Cu);
            crystal.set_element(1, Ag);
            crystal.set_element(2, none);
            expect_coordination_consistent(crystal);

            crystal.exchange(0, 2);
            ut::expect(crystal.element(0) == none);
            ut::expect(crystal.element(2) == Cu);
            expect_coordination_consistent(crystal);

            crystal.exchange(1, 2);
            crystal.set_element(2, Au);
            expect_coordination_consistent(crystal);
        };

        "microstates share geometry but not physical state"_test = [] {
            auto first{ make_fcc() };
            Elements<> second{ first.shared_geometry() };
            ut::expect(&first.geometry() == &second.geometry());
            ut::expect(second.number_atoms() == 0u);

            second.fill(Cu);
            second.set_element(0, none);

            ut::expect(first.site(0).element() == Au);
            ut::expect(second.site(0).is_vacant());
            expect_coordination_consistent(first);
            expect_coordination_consistent(second);
        };

        "populated unit cell initializes basis occupations"_test = [] {
            constexpr std::array basis{ Ag, Au, Au, Au };
            Elements<> crystal{ Specification{
                .unit_cell = UnitCell::conventional<Bravais::cF>(400_pm),
                .scale = Parameters::all(1600_pm)
            } };
            crystal.fill_basis(basis);

            ut::expect(crystal.fraction(Ag) == 0.25);
            ut::expect(crystal.fraction(Au) == 0.75);
            for (auto site : crystal.sites())
                ut::expect(site.element() == basis[site.basis_index()]);
            expect_coordination_consistent(crystal);

            Elements<> other{ crystal.shared_geometry() };
            constexpr std::array other_basis{ Au, Ag, Ag, Au };
            other.fill_basis(other_basis);
            for (auto site : other.sites())
                ut::expect(site.element() == other_basis[site.basis_index()]);
            ut::expect(&other.geometry() == &crystal.geometry());
            ut::expect(crystal.fraction(Ag) == 0.25);
            ut::expect(other.fraction(Ag) == 0.5);
            constexpr std::array wrong_basis{ Ag, Au };
            ut::expect(ut::throws<std::invalid_argument>([&] { other.fill_basis(wrong_basis); }));
            ut::expect(other.fraction(Ag) == 0.5);
            expect_coordination_consistent(other);
        };

        "exact filling preserves inventories and rejects excess counts"_test = [] {
            auto crystal{ make_fcc() };
            auto const& shape{ crystal.geometry().shape() };
            simulation::RNG rng{ simulation::Seed{1,2,3,4,5,6,7,8} };

            ut::expect(ut::throws<std::invalid_argument>([&] {
                crystal.fill_exact(rng, {{Au,crystal.size()},{Ag,1}}, shape);
            }));
            crystal.fill_exact(rng, {{Au,64},{Ag,96}}, shape);

            const auto count = [&](auto element) {
                return static_cast<std::size_t>(std::ranges::count_if(crystal.sites(),
                    [element](auto site) { return site.element() == element; }));
            };
            ut::expect(ut::eq(count(Au), std::size_t{ 64 }));
            ut::expect(ut::eq(count(Ag), std::size_t{ 96 }));
            ut::expect(ut::eq(count(none), crystal.size() - 160));
            expect_coordination_consistent(crystal);
        };
    };
}
