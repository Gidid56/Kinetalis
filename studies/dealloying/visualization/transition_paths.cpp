#include "transition_paths.h"
#include "dealloying/kinetics/gtc/geometry.h"
#include "chemistry/atom.h"
#include "kmc/event.h"

using namespace studies::dealloying;

viewer::atomic::Overlay visualization::transition_paths(process::Diffusion diffusion)
{
    return [diffusion = std::move(diffusion)](viewer::atomic::Microstate const& crystal,
        std::span<lattice::Index const> highlighted, std::vector<viewer::rendering::Sphere>& points) {
        using namespace physics::unit::literals;
        const auto radius = static_cast<float>((chemistry::Atom{chemistry::Element::Au}.display_radius() / 1_nm).value());
        auto const& geometry{ crystal.geometry() };
        auto for_each_diffusion_cluster = [&](auto&& function) {
            for (auto source_index : highlighted)
            {
                auto source{ crystal.site(source_index) };
                if (not diffusion.is_candidate(source))
                    continue;

                for (auto destination : geometry.neighbors(source_index))
                {
                    std::array<lattice::Index, 2> const cluster{ source_index, destination };
                    const kmc::event::Location location{ cluster[0], cluster[1] };

                    if (diffusion.is_candidate(location, crystal) and not diffusion.is_rejected(location, crystal))
                        std::invoke(function, cluster);
                }
            }
        };

        // Transition-state holograms first.
        for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
            for (auto const& position : studies::dealloying::kinetics::gtc::candidate_positions(cluster, crystal))
                points.push_back({viewer::to_magnum(position), radius, viewer::Color4{viewer::to_magnum(utility::color::lightSalmon), .75f}, 0});
        });

        // Final-site holograms follow.
        for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
            const auto position{ geometry.position(cluster[0]) +
                geometry.displacement(cluster[0], cluster[1]) };
            points.push_back({viewer::to_magnum(position), radius, viewer::Color4{viewer::to_magnum(utility::color::lightSteelBlue), .75f}, 0});
        });
    };
}
