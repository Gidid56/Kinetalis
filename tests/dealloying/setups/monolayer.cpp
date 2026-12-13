#include "dealloying/setups/setups.h"
#include "simulation/rng.h"
#include <boost/ut.hpp>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <algorithm>
#include <array>
#include "physics/physics.h"

using physics::quantity::Length;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    namespace setups = studies::dealloying::setups;

    ut::suite<"dealloying.monolayer"> monolayer_tests = [] {
        "minimal slab retains a complete mobile neighbor shell"_test = [] {
            using enum chemistry::Element;
            constexpr std::array orientations{
                lattice::MillerIndices{1,1,1}, lattice::MillerIndices{0,0,1},
                lattice::MillerIndices{1,1,0}, lattice::MillerIndices{2,2,2}
            };
            constexpr std::array expected_coordination{9,8,7,9};
            constexpr std::array supporting_planes{1,1,2,1};
            for (std::size_t i{}; i < orientations.size(); ++i)
            {
                auto const orientation{ orientations[i] };
                simulation::RNG rng{ simulation::Seed{1,2,3,4,5,6,7,8} };
                auto full{ setups::monolayer(chemistry::Composition{Au}, 4_nm, orientation).create_microstate(rng) };
                auto empty{ setups::monolayer(chemistry::Composition{none}, 4_nm, orientation).create_microstate(rng) };
                ut::expect(full.geometry().periodic_boundaries() == (math::Axis::x | math::Axis::y));
                ut::expect(full.geometry().orientation() == orientation);
                const auto spacing{setups::monolayer_spacing(orientation)};
                static_assert(std::same_as<std::remove_cvref_t<decltype(spacing)>, Length>);
                const auto height{(2*supporting_planes[i]+1)*spacing};
                ut::expect(physics::is_close(full.geometry().shape().parameters().z(), height, 1_fm, 0.0));
                ut::expect(full.sites().size() == empty.sites().size());
                if (full.sites().size() != empty.sites().size() or full.sites().empty())
                    continue;

                std::size_t mobile{}, support{}, vacuum{};
                std::optional<physics::quantity::Position> mobile_z;
                for (std::size_t j{}; j < full.sites().size(); ++j)
                {
                    auto const& site{full.site(static_cast<lattice::Index>(j))};
                    const bool mobile_site{setups::is_monolayer_site(site, spacing)};
                    const auto z{ site.position().z() };
                    if (mobile_site)
                    {
                        ++mobile;
                        if (mobile_z)
                            ut::expect(physics::is_close(z, *mobile_z, 1_fm, 0.0));
                        else
                            mobile_z = z;
                        ut::expect(site.element() == Au);
                        ut::expect(empty.site(static_cast<lattice::Index>(j)).element() == none);
                        ut::expect(site.max_neighbors() == 12u);
                        ut::expect(site.is_surface());
                        ut::expect(static_cast<int>(site.coordination()) == expected_coordination[i]);
                    }
                    else if (z < physics::quantity::Position{})
                    {
                        ++support;
                        ut::expect(site.element() == Au);
                        ut::expect(empty.site(static_cast<lattice::Index>(j)).element() == Au);
                    }
                    else
                    {
                        ++vacuum;
                        ut::expect(site.element() == none);
                        ut::expect(empty.site(static_cast<lattice::Index>(j)).element() == none);
                    }
                }
                ut::expect(mobile > 0u);
                ut::expect(support == mobile*supporting_planes[i]);
                ut::expect(vacuum == mobile*supporting_planes[i]);
            }
        };

        "mobile plane uses lower-inclusive upper-exclusive boundaries"_test = [] {
            constexpr Length spacing{ 200_pm };
            const auto box{ lattice::shape::cube(spacing) };
            struct TestSite
            {
                lattice::Position coordinate;
                auto const& position() const { return coordinate; }
            };
            const TestSite lower{ box.position({ 0.5, 0.5, 0. }) };
            const TestSite upper{ box.position({ 0.5, 0.5, 1. }) };
            ut::expect(setups::is_monolayer_site(lower, spacing));
            ut::expect(not setups::is_monolayer_site(upper, spacing));
        };

        "invalid monolayer parameters are rejected"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                (void)setups::monolayer(chemistry::Composition{}, 0_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)setups::monolayer(chemistry::Composition{chemistry::Element::Au},
                    4_nm, {0,0,0});
            }));
        };
    };
}
