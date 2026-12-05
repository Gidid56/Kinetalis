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

        chemistry::Composition alloy(chemistry::Composition::Quantity x0)
        {
            if (not std::isfinite(x0) or x0 < 0 or x0 > 100)
                throw std::invalid_argument{ "Gradient Au content must be between 0 and 100." };
            using enum chemistry::Element;
            return chemistry::Composition{ { Ag, 100 - x0 }, { Au, x0 } };
        }
    }

    lattice::FillFunction linear(chemistry::Composition::Quantity x0,
        lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=, target = alloy(x0)](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.gradient_fill(rng, alloy(50), bottom, target, top);
        };
    }

    lattice::FillFunction exponential(chemistry::Composition::Quantity x0,
        lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=, target = alloy(x0)](Lattice& lattice, simulation::RandomEngine& rng) {
            lattice.gradient_fill(rng, alloy(50), bottom, target, top,
                [](double x) { return 1 - std::exp(-4 * x); });
        };
    }

    lattice::FillFunction stepped(lattice::Displacement bottom, lattice::Displacement top)
    {
        validate_bounds(bottom, top);
        return [=](Lattice& lattice, simulation::RandomEngine& rng) {
            constexpr std::array<chemistry::Composition::Quantity, 5> compositions{ 30, 35, 40, 45, 50 };
            const auto thickness{ (top - bottom) / compositions.size() };
            auto sheet{ lattice::shape::sheet(Length{ thickness.value() }) };
            sheet.move_by(math::Axis::z, top - thickness / 2);

            for (auto x0 : compositions)
            {
                lattice.fill(rng, alloy(x0), sheet);
                sheet.move_by(math::Axis::z, -thickness);
            }
        };
    }
}
