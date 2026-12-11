#pragma once
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include "kmc/observer.h"
#include "descriptor_format.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <concepts>

namespace kmc::observers
{
    template <class SimulationT>
    class RateClasses : public kmc::Observer<SimulationT>
    {
    public:
        explicit RateClasses(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using ModelT = typename SimulationT::ModelType;

        using Descriptor = typename ModelT::KineticsType::Descriptor;

    private:
        kmc::Subscription subscriptions() const override { return kmc::Subscription::none; }
        std::string_view name() const override { return "rates"; }

        void finalize(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            auto const& kinetics{
                simulation
                    .model().kinetics()
            };

            std::string csv{ std::format("key:class,{},rate/Hz\n",
                DescriptorFormat<Descriptor>::header()) };
            for (std::size_t i{ 1 }; i < kinetics.kinetic_classes().size(); ++i)
            {
                auto const key{ static_cast<kmc::RateClassKey>(i) };
                if (not kinetics.kinetic_classes()[i].is_initialized())
                    continue;

                std::format_to(std::back_inserter(csv), "{},{},{:v:Hz}\n",
                    i, DescriptorFormat<Descriptor>::row(kinetics.descriptor(key)),
                    kinetics.kinetic_classes()[i].rate);
            }
            utility::file::write<utility::file::Type::csv>((root_ / name()), csv);
        }
        std::filesystem::path root_;
    };
}
