#include "dealloying/configurations/configurations.h"
#include "simulation/random_engine.h"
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
    namespace configurations = studies::dealloying::configurations;

    ut::suite<"dealloying.monolayer"> monolayer_tests = [] {
        "minimal slab retains a complete mobile neighbor shell"_test = [] {
            using enum chemistry::Element;
            constexpr std::array orientations{
                lattice::Indices{1,1,1}, lattice::Indices{0,0,1},
                lattice::Indices{1,1,0}, lattice::Indices{2,2,2}
            };
            constexpr std::array expected_coordination{9,8,7,9};
            constexpr std::array supporting_planes{1,1,2,1};
            for (std::size_t i{}; i < orientations.size(); ++i)
            {
                auto const orientation{ orientations[i] };
                simulation::RandomEngine rng{ simulation::Seed{1,2,3,4,5,6,7,8} };
                auto full{ configurations::monolayer(chemistry::Composition{Au}, 4_nm, orientation).create(rng) };
                auto empty{ configurations::monolayer(chemistry::Composition{none}, 4_nm, orientation).create(rng) };
                ut::expect(full.geometry().periodic_boundaries() == (math::Axis::x | math::Axis::y));
                ut::expect(full.geometry().miller_indices() == orientation);
                const auto spacing{configurations::monolayer_spacing(orientation)};
                static_assert(std::same_as<std::remove_cvref_t<decltype(spacing)>, Length>);
                const auto height{(2*supporting_planes[i]+1)*spacing};
                ut::expect(physics::abs(full.geometry().shape().parameters().z() - height) <=
                    lattice::epsilon::distance);
                ut::expect(full.sites().size() == empty.sites().size());
                if (full.sites().size() != empty.sites().size() or full.sites().empty())
                    continue;

                std::size_t mobile{}, support{}, vacuum{};
                std::optional<physics::quantity::Position> mobile_z;
                for (std::size_t j{}; j < full.sites().size(); ++j)
                {
                    auto const& site{full.site(static_cast<lattice::Index>(j))};
                    const bool mobile_site{configurations::is_monolayer_site(site, spacing)};
                    const auto z{ site.position().z() };
                    if (mobile_site)
                    {
                        ++mobile;
                        if (mobile_z)
                            ut::expect(physics::abs(z - *mobile_z) <= lattice::epsilon::distance);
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

        "invalid monolayer parameters are rejected"_test = [] {
            ut::expect(ut::throws<std::domain_error>([] {
                (void)configurations::monolayer(chemistry::Composition{}, 0_nm);
            }));
            ut::expect(ut::throws<std::invalid_argument>([] {
                (void)configurations::monolayer(chemistry::Composition{chemistry::Element::Au},
                    4_nm, {0,0,0});
            }));
        };
    };
}
