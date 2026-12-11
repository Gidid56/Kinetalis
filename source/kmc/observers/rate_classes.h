#pragma once
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include "writer.h"
#include "descriptor_format.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <concepts>

namespace kmc::observers
{
    template <class SimulationT>
    class RateClasses : public kmc::observers::Writer<SimulationT>
    {
    public:
        using ModelT = typename SimulationT::ModelType;
        using Writer = kmc::observers::Writer<SimulationT>;
        using typename Writer::Subscription;
        using Writer::Writer;
        using Writer::writer_path;
        using Writer::default_header;
        using Writer::snapshot_name;
        using Writer::root_path;
        using Writer::last_snapshot;
        using Descriptor = typename ModelT::KineticsType::Descriptor;

    private:
        std::string_view name() const override { return "rates"; }
        bool uses_snapshot_resolution() const override { return false; }

        void write_final(SimulationT const& simulation) override
        {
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
            utility::file::write<utility::file::Type::csv>(writer_path(), csv);
        }
    };
}
