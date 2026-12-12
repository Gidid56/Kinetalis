#include "pch.h"
#include "gtc.h"
#include "path_cache.h"
#include <memory>

using physics::quantity::Energy;

using namespace kmc;
using studies::dealloying::Event;
using studies::dealloying::Coordination;
using namespace studies::dealloying::kinetics;
using namespace studies::dealloying::kinetics::gtc;

GTC::Descriptor GTC::classify(
    Event type, event::Location const& location, Microstate const& crystal) const
{
    auto const source{crystal.site(location.source())};
    Descriptor result{type, source.element(), source.coordination(), std::nullopt, 0};

    if (type == Event::diffusion)
    {
        if (location.size() != 2)
            throw std::invalid_argument{"GTC diffusion requires source and target."};

        // Lattice-independent canonical bit meanings; the expensive direction
        // to neighbor-list mapping is established only once per lattice.
        if (not environment_ or not environment_->belongs_to(crystal.geometry()))
            environment_ = std::make_shared<FccEnvironment>(crystal.shared_geometry());

        result.environment = environment_->classify(location.source(), location.sites()[1], crystal);
    }

    return result;
}

std::vector<std::vector<lattice::Position>> GTC::transition_paths(
    event::Location const& location, Microstate const& crystal) const
{
    if (location.size() != 2)
        return {};
    const auto descriptor{classify(Event::diffusion, location, crystal)};
    std::vector<std::vector<lattice::Position>> result;
    for (auto const& path : candidate_paths(descriptor.environment))
    {
        auto& positions{result.emplace_back()};
        positions.reserve(path.size());
        for (auto const& point : path)
            positions.push_back(environment_->world_position(location.source(), location.sites()[1], point));
    }
    return result;
}

RateClassKey GTC::key(Descriptor const& desc)
{
    if (desc.transition_state_coordination)
        physics::validate<physics::Domain::non_negative>(*desc.transition_state_coordination);

    if (auto it{keys_.find(desc)}; it != keys_.end())
        return it->second;

    if (descriptors_.size() > std::numeric_limits<RateClassKey>::max())
        throw std::overflow_error{"Increase RateClassKey size."};

    auto const key{static_cast<RateClassKey>(descriptors_.size())};
    keys_.emplace(desc, key);
    descriptors_.push_back(desc);
    return key;
}

Rate GTC::rate(Descriptor const& desc) const
{
    const PowerLawBondEnergy::Descriptor baseline{
        desc.event, desc.element, desc.coordination
    };

    if (desc.event != Event::diffusion)
        return PowerLawBondEnergy::rate(baseline);

    // A supplied path saddle overrides the geometric path calculation,
    // but never the final-site energy. The cached result already includes
    // the final-site bound for automatically classified hops.
    const double n_TS{desc.transition_state_coordination
        ? std::min(*desc.transition_state_coordination,
            static_cast<double>(final_coordination(desc.environment)))
        : saddle_coordination(desc.environment)};
    physics::validate<physics::Domain::non_negative>(n_TS);

    const Energy barrier{std::max<Energy>(Energy{},
        binding_energy(desc.element, static_cast<double>(desc.coordination)) -
        binding_energy(desc.element, n_TS))};

    return ElectrochemicalInterface::rate(
        desc.event, desc.element, barrier, modulation_ratio(baseline));
}

std::string GTC::settings(std::span<const Event> events) const
{
    return std::format(
        "Model = GTC (FCC NN-shell transition-state geometry)\n"
        "Geometry = canonical 18-bit occupancy; direct and 2-segment arcs\n"
        "Transition-state energy = max(path energy, final lattice-site energy)\n"
        "Transition-state coordination = best path bottleneck (64 samples per arc)\n"
        "No admissible arc = midpoint of the direct hop\n"
        "Spectator cutoff = 1.5 d_nn (Gaussian tail below exp(-9))\n"
        "{}{}",
        binding_settings(), ElectrochemicalInterface::settings(events));
}
