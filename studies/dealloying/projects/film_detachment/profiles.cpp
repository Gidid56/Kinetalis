#include "pch.h"
#include "profiles.h"
#include "lattice/lattice.h"
#include <array>
#include <cmath>
#include <stdexcept>

namespace studies::dealloying::projects::film_detachment
{
    namespace
    {
        void validate_bounds(lattice::Displacement bottom, lattice::Displacement top)
        {
            if (not (bottom < top))
                throw std::invalid_argument{ "Gradient requires increasing spatial bounds." };
        }

        chemistry::Composition alloy(physics::Fraction x0)
        {
            if (not std::isfinite(x0.value()) or x0 < 0 or x0 > 1)
                throw std::invalid_argument{ "Gradient Au content must be between 0 and 1." };
            using enum chemistry::Element;
            return chemistry::Composition{ { Ag, physics::complement(x0) }, { Au, x0 } };
        }
    }

    lattice::FillFunction linear(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=, target = alloy(x0)](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.gradient_fill(rng, alloy(0.50_fraction), bottom, target, top);
        };
    }

    lattice::FillFunction exponential(physics::Fraction x0,
        lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=, target = alloy(x0)](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.gradient_fill(rng, alloy(0.50_fraction), bottom, target, top,
                [](double x) { return 1 - std::exp(-4 * x); });
        };
    }

    lattice::FillFunction stepped(lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=](Lattice& lattice, simulation::RandomEngine& rng) {
            constexpr std::array<physics::Fraction, 5> compositions{ 0.30_fraction, 0.35_fraction, 0.40_fraction, 0.45_fraction, 0.50_fraction };
            const auto thickness{ (top - bottom) / compositions.size() };
            auto sheet{ lattice::shape::sheet(thickness.to<Length>()) };
            sheet.move_by(math::Axis::z, top - thickness / 2);

            for (auto x0 : compositions)
            {
                lattice.fill(rng, alloy(x0), sheet);
                sheet.move_by(math::Axis::z, -thickness);
            }
        };
    }
}
