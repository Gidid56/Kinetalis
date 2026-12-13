#include "lattice/unit_cell.h"
#include "chemistry/atom.h"

#include <algorithm>
#include <array>
#include <boost/ut.hpp>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <ranges>
#include "physics/physics.h"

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
        const auto cell = UnitCell::conventional<Bravais::cF>(400_pm);
        const auto oriented = cell.oriented_periodic_supercell(MillerIndices{ 1, 1, 1 });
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
                .insert(Coordinate::unit_x() / 2)
                .insert(Coordinate::unit_y() / 2)
                .insert(Coordinate::unit_z() / 2);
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

        "fcc [111] supercell has the correct orthogonal basis and volume"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            auto const shape{ cell.oriented_periodic_supercell(MillerIndices{ 1, 1, 1 }) };
            auto const equivalent{ cell.oriented_periodic_supercell(MillerIndices{ 2, 2, 2 }) };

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

        "primitive monoclinic basis transforms the scaled conventional vectors"_test = [] {
            const Parameters parameters{400_pm, 600_pm, 800_pm};
            const auto conventional{UnitCell::conventional<Bravais::mS>(parameters, 110_deg)};
            const auto primitive{UnitCell::primitive<Bravais::mS>(parameters, 110_deg)};
            ut::expect(primitive.vectors() ==
                vectors::primitive_transform(Centering::base).dot(conventional.vectors()));
            ut::expect(physics::is_close(primitive.volume(), conventional.volume() / 2u));
        };

        "negative cubic orientation reverses the z direction"_test = [] {
            const auto cell{UnitCell::conventional<Bravais::cF>(400_pm)};
            const auto oriented{cell.oriented_periodic_supercell({0, 0, -1})};
            ut::expect(oriented.vectors()[math::Axis::z] == -cell.vectors()[math::Axis::z]);
            ut::expect(oriented.is_rectangular());
            ut::expect(physics::is_close(oriented.volume(), cell.volume()));
        };

        "Miller orientation preserves the center and uses the existing cubic basis"_test = [] {
            auto cell{UnitCell::conventional<Bravais::cF>(400_pm)};
            cell.rotate(math::Axis::z, 30_deg);
            cell.set_center(Position{1_nm, 2_nm, 3_nm});
            const MillerIndices direction{1, 1, 1};
            const auto oriented{cell.oriented_periodic_supercell(direction)};
            ut::expect(oriented.center() == cell.center());
            ut::expect(oriented.vectors()[math::Axis::z].is_close(
                cell.vectors().transpose_dot(direction), Displacement{}, 1e-12));
            ut::expect(oriented.is_rectangular());
        };

        "nonorthogonal primitive cubic bases cannot use the cubic orientation shortcut"_test = [] {
            const auto cell{UnitCell::primitive<Bravais::cF>(400_pm)};
            ut::expect(ut::throws<std::domain_error>([&] {
                (void)cell.oriented_periodic_supercell({1, 1, 1});
            }));
        };

        "zero Miller indices are rejected"_test = [] {
            auto const cell{ UnitCell::conventional<Bravais::cF>(400_pm) };
            ut::expect(ut::throws<std::invalid_argument>([&] {
                (void)cell.oriented_periodic_supercell(MillerIndices{ 0, 0, 0 });
            }));
        };
    };
}
