#include "pch.h"
#include "gtc.h"
#include "path_cache.h"
#include <memory>

using namespace kmc;
using namespace studies::dealloying::kinetics;
using namespace studies::dealloying::kinetics::gtc;

GTC::Descriptor GTC::classify(
    event::Type type, event::Location const& location, lattice::Lattice const& lattice) const
{
    auto const& source{location.source()};
    Descriptor result{type, source.element(), source.coordination(), std::nullopt, 0};

    if (type == event::Type::diffusion)
    {
        if (location.size() != 2)
            throw std::invalid_argument{"GTC diffusion requires source and target."};

        // Lattice-independent canonical bit meanings; the expensive direction
        // to neighbor-list mapping is established only once per lattice.
        if (not environment_ or not environment_->belongs_to(lattice))
            environment_ = std::make_shared<FccEnvironment>(lattice);

        result.environment = environment_->classify(source, *location.sites()[1]);
    }

    return result;
}

RateClassKey GTC::key(Descriptor const& desc)
{
    if (desc.transition_state_coordination)
        physics::validate_value<physics::Domain::non_negative,
            physics::NumericalRange::finite, std::invalid_argument>(
            *desc.transition_state_coordination, "GTC saddle coordination must be finite and nonnegative.");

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

    if (desc.event != event::Type::diffusion)
        return PowerLawBondEnergy::rate(baseline);

    // A supplied path saddle overrides the geometric path calculation,
    // but never the final-site energy. The cached result already includes
    // the final-site bound for automatically classified hops.
    const double n_TS{desc.transition_state_coordination
        ? std::min(*desc.transition_state_coordination,
            static_cast<double>(final_coordination(desc.environment)))
        : saddle_coordination(desc.environment)};
    physics::validate_value<physics::Domain::non_negative,
        physics::NumericalRange::finite, std::invalid_argument>(
        n_TS, "GTC saddle coordination must be finite and nonnegative.");

    const ActivationEnergy barrier{std::max<EnergyDifference>((0_eV).to<EnergyDifference>(),
        binding_energy(desc.element, static_cast<double>(desc.coordination)) -
        binding_energy(desc.element, n_TS))};

    return ElectrochemicalInterface::rate(
        desc.event, desc.element, barrier, modulation_ratio(baseline));
}

std::string GTC::output_text(std::span<const event::Type> events) const
{
    return std::format(
        "Model = GTC (FCC NN-shell transition-state geometry)\n"
        "Geometry = canonical 18-bit occupancy; direct and 2-segment arcs\n"
        "Transition-state energy = max(path energy, final lattice-site energy)\n"
        "Transition-state coordination = best path bottleneck (64 samples per arc)\n"
        "No admissible arc = midpoint of the direct hop\n"
        "Spectator cutoff = 1.5 d_nn (Gaussian tail below exp(-9))\n"
        "{}{}",
        binding_parameters_text(), ElectrochemicalInterface::output_text(events));
}
