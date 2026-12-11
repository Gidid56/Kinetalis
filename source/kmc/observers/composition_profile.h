#pragma once
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/composition_profile.h"
#include "utility/file.h"
#include <format>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class CompositionProfile : public kmc::observers::Writer<SimulationT>
    {
    public:
        using C = typename SimulationT::MicrostateType;
        using Writer = kmc::observers::Writer<SimulationT>;
        using typename Writer::Subscription;
        using Writer::writer_path;
        using Measurement = microstate::atomic::measurements::CompositionProfile<C>;
        using Layer = typename Measurement::Layer;
        using Element = chemistry::Element;
        using Position = physics::quantity::Position;

        explicit CompositionProfile(std::filesystem::path const& root = {},
            math::Axis axis = math::Axis::z) : Writer{root}, measurement_{axis} {}

        auto& set_elements(std::vector<Element> elements)
        {
            measurement_.set_elements(std::move(elements));
            return *this;
        }

        auto const& layers() const noexcept { return measurement_.layers(); }
        bool uses_direct_indexing() const noexcept { return measurement_.uses_direct_indexing(); }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void capture_init(SimulationT const& sim) override
        {
            crystal_ = &sim.microstate();
            measurement_.initialize(*crystal_);
        }

        void observe_selected(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.remove(*crystal_, record.sites());
        }

        void observe_processed(kmc::event::Record const& record) override
        {
            if (record.outcome == kmc::event::Outcome::accepted)
                measurement_.add(*crystal_, record.sites());
        }

    private:
        std::string_view name() const override { return "composition_profile"; }
        std::string settings() const override
        {
            return std::format("axis = {}\n", magic_enum::enum_flags_name(measurement_.axis()));
        }

        void write_init(SimulationT const&) override
        {
            std::string header{ "key:step,key:layer,z/nm,time/s,vacancy_fraction" };
            for (auto element : measurement_.elements())
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>(writer_path(), header += '\n');
        }

        void write_snapshot(SimulationT const& sim) override
        {
            std::string rows;
            auto const& layers{ measurement_.layers() };
            for (std::size_t i{}; i < layers.size(); ++i)
            {
                auto const& layer{ layers[i] };
                std::format_to(std::back_inserter(rows), "{},{},{:v:nm},{:v:},{}",
                    sim.step(), i, layer.position, sim.time(), layer.fraction(Element::none));
                for (auto element : measurement_.elements())
                    std::format_to(std::back_inserter(rows), ",{}", layer.fraction(element));
                rows += '\n';
            }
            utility::file::append<utility::file::Type::csv>(writer_path(), rows);
        }

        C const* crystal_{};
        Measurement measurement_;
    };
}
