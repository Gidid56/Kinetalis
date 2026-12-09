#include "lattice/unit_cell.h"
#include "configuration/atomic/basis.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <ranges>
#include "physics/physics.h"

using physics::Factor;
using physics::quantity::Volume;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    using namespace lattice;
    using chemistry::Atom;
    using enum chemistry::Element;

    // Evaluate the existing geometry with runtime-independent inputs.
    constexpr auto monoclinic_basis = vectors::conventional::monoclinic(110_deg);
    constexpr auto rhombohedral_basis = vectors::conventional::rhombohedral(60_deg);
    constexpr auto triclinic_basis = vectors::conventional::triclinic(Angles{ 80_deg, 100_deg, 110_deg });
    static_assert(std::abs(monoclinic_basis[0].dot(monoclinic_basis[2]) - cos(110_deg).value()) < 1E-12);
    static_assert(std::abs(rhombohedral_basis[0].dot(rhombohedral_basis[1]) - 0.5) < 1E-12);
    static_assert(std::abs(triclinic_basis[1].dot(triclinic_basis[2]) - cos(80_deg).value()) < 1E-12);
    static_assert(std::abs(triclinic_basis[2].norm() - 1.0) < 1E-12);
    static_assert([] {
        const auto cell = UnitCell::conventional<Bravais::cF>(400_pm);
        return cell.size() == 4 and
            physics::is_close(cell.volume(), Volume{ 64E-30 }) and
            physics::is_close(cell.nearest_neighbor_distance(), 400_pm / std::numbers::sqrt2);
    }());
    static_assert([] {
        const auto cell = UnitCell::conventional<Bravais::cI>(400_pm);
        return physics::is_close(cell.nearest_neighbor_distance(), 200_pm * std::numbers::sqrt3);
    }());
    static_assert([] {
        const auto cell = UnitCell::conventional<Bravais::cF>(
            configuration::atomic::cubic_parameter<Bravais::cF>(Atom{ Au }));
        constexpr std::array atoms{ Atom{ Au }, Atom{ Au }, Atom{ Au }, Atom{ Au } };
        return physics::is_close(configuration::atomic::packing_fraction(cell, atoms),
            Factor{ std::numbers::pi / (3 * std::numbers::sqrt2) });
    }());
    static_assert([] {
        const auto cell = UnitCell::conventional<Bravais::cF>(400_pm);
        const auto oriented = cell.oriented_periodic_supercell(Indices{ 1, 1, 1 });
        return physics::is_close(oriented.volume(), cell.volume() * 6);
    }());

    ut::suite<"lattice.unit_cell"> unit_cell_tests = [] {
        "cubic centerings contain the expected basis sites"_test = [] {
            auto const simple{ UnitCell::conventional<Bravais::cP>(400_pm) };
            auto const body{ UnitCell::conventional<Bravais::cI>(400_pm) };
            auto const face{ UnitCell::conventional<Bravais::cF>(400_pm) };

            ut::expect(ut::eq(simple.size(), std::size_t{ 1 }));
            ut::expect(ut::eq(body.size(), std::size_t{ 2 }));
            ut::expect(ut::eq(face.size(), std::size_t{ 4 }));
            ut::expect(simple.bravais() == Bravais::cP);
            ut::expect(body.bravais() == Bravais::cI);
            ut::expect(face.bravais() == Bravais::cF);
            ut::expect(face.system() == System::cubic);
        };

        "basis coordinates retain crystallographic ordering"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cF>(405_pm) };
            ut::expect(cell.sites() == UnitCell::Sites{ site::origin, site::base, site::front, site::side });
            auto extended{ cell };
            extended.insert({ 0.25, 0.25, 0.25 });
            ut::expect(ut::eq(extended.size(), std::size_t{ 5 }));
            ut::expect(extended.sites().back() == Coordinate{ 0.25, 0.25, 0.25 });
            ut::expect(ut::eq(cell.size(), std::size_t{ 4 }));
        };

        "compound geometries have the expected basis and nearest-neighbor distances"_test = [] {
            auto const cs_cl{ UnitCell::conventional<Bravais::cI>(421_pm) };
            ut::expect(ut::eq(cs_cl.size(), std::size_t{ 2 }));
            ut::expect(physics::is_close(cs_cl.nearest_neighbor_distance(), 421_pm * (std::numbers::sqrt3 / 2)));

            auto na_cl{ UnitCell::conventional<Bravais::cF>(569_pm) };
            na_cl.insert(site::center)
                .insert(unit::x / 2)
                .insert(unit::y / 2)
                .insert(unit::z / 2);
            ut::expect(ut::eq(na_cl.size(), std::size_t{ 8 }));
            ut::expect(physics::is_close(na_cl.nearest_neighbor_distance(), 569_pm / 2u));

            auto diamond{ UnitCell::conventional<Bravais::cF>(448_pm) };
            diamond.insert(site::origin + site::center / 2)
                .insert(site::front + site::center / 2)
                .insert(site::side + site::center / 2)
                .insert(site::base + site::center / 2);
            ut::expect(ut::eq(diamond.size(), std::size_t{ 8 }));
            ut::expect(physics::is_close(diamond.nearest_neighbor_distance(), 448_pm * (std::numbers::sqrt3 / 4)));
        };

        "representative noncubic cells construct with the correct basis"_test = [] {
            auto const hcp{ UnitCell::hcp(2u * Atom{ Co }.display_radius()) };
            auto graphite{ UnitCell::conventional<Bravais::hP>({ 246_pm, 670_pm }) };
            graphite.insert(site::hcp)
                .insert({ .0, .0, .5 })
                .insert({ 2. / 3., 1. / 3., .0 });

            ut::expect(hcp.bravais() == Bravais::hP);
            ut::expect(ut::eq(hcp.size(), std::size_t{ 2 }));
            ut::expect(graphite.system() == System::hexagonal);
            ut::expect(ut::eq(graphite.size(), std::size_t{ 4 }));
        };

        "atomic basis packing fractions are independent of geometric construction"_test = [] {
            using configuration::atomic::packing_fraction;
            auto const simple{ UnitCell::conventional<Bravais::cP>(400_pm) };
            auto const face{ UnitCell::conventional<Bravais::cF>(400_pm) };
            constexpr std::array simple_atoms{ Atom{ Au } };
            constexpr std::array face_atoms{ Atom{ Au }, Atom{ Au }, Atom{ Au }, Atom{ Au } };
            constexpr std::array ordered_atoms{ Atom{ Cu }, Atom{ Au }, Atom{ Au }, Atom{ Au } };

            ut::expect(physics::is_close(simple.nearest_neighbor_distance(), 400_pm));
            ut::expect(physics::is_close(face.nearest_neighbor_distance(), 400_pm / std::numbers::sqrt2));

            const auto simple_fraction{ packing_fraction(simple, simple_atoms) };
            const auto face_fraction{ packing_fraction(face, face_atoms) };
            ut::expect(ut::that % simple_fraction.value() > 0.0);
            ut::expect(ut::that % simple_fraction.value() < 1.0);
            ut::expect(ut::that % face_fraction.value() > 0.0);
            ut::expect(ut::that % face_fraction.value() < 1.0);
            ut::expect(ut::that % face_fraction.value() > simple_fraction.value());

            const auto expected{ (Atom{ Cu }.display_volume() + 3u * Atom{ Au }.display_volume()) / face.volume() };
            ut::expect(physics::is_close(packing_fraction(face, ordered_atoms), expected));
            ut::expect(ut::throws<std::invalid_argument>([&] { (void)packing_fraction(face, simple_atoms); }));
        };

        "fcc [111] supercell has the correct orthogonal basis and volume"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            auto const shape{ cell.oriented_periodic_supercell(Indices{ 1, 1, 1 }) };
            auto const equivalent{ cell.oriented_periodic_supercell(Indices{ 2, 2, 2 }) };

            constexpr std::array expected{
                std::array{ -1, 1, 0 },
                std::array{ -1, -1, 2 },
                std::array{ 1, 1, 1 },
            };
            auto const parameter{ (400_pm).value() };
            for (std::size_t i{}; i < 3; ++i)
                for (std::size_t j{}; j < 3; ++j)
                    ut::expect(ut::that %
                        std::abs(shape.vectors()[i][j].value() / parameter - expected[i][j]) <
                            1E-12) << "oriented basis component";

            ut::expect(shape.is_rectangular());
            ut::expect(shape.vectors() == equivalent.vectors())
                << "Miller indices must be reduced to a primitive direction";
            ut::expect(ut::that %
                std::abs(shape.volume().value() / (parameter * parameter * parameter) - 6.0) <
                    1E-12) << "the [111] supercell has volume 6a^3";
        };

        "zero Miller indices are rejected"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)cell.oriented_periodic_supercell(Indices{ 0, 0, 0 });
            }));
        };
    };
}
