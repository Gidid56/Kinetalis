#pragma once
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/composition.h"
#include "utility/enums.h"
#include "utility/file.h"
#include <limits>
#include <utility>
#include <vector>

namespace kmc::observers
{
    template <class SimulationT>
    class Composition : public kmc::observers::Writer<SimulationT>
    {
    public:
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;
        using Writer = kmc::observers::Writer<SimulationT>;
        using typename Writer::Subscription;
        using Writer::Writer;
        using Writer::writer_path;
        using Writer::default_header;
        using Writer::snapshot_name;
        using Writer::root_path;
        using Writer::last_snapshot;
        using Element = chemistry::Element;


        auto& set_elements(std::vector<Element> selected_elements)
        {
            measurement_.set_elements(std::move(selected_elements));
            return *this;
        }

        auto const& measurement() const noexcept { return measurement_; }

    private:
        std::string_view name() const override { return "composition"; }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
        }

        void capture_init(SimulationT const& simulation) override
        {
            crystal_ = &simulation.microstate();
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

        void write_init(SimulationT const&) override
        {
            std::string header{ default_header };
            for (auto element : measurement_.elements())
                std::format_to(std::back_inserter(header), ",{}_fraction", element);
            utility::file::write<utility::file::Type::csv>(writer_path(), header += '\n');
        }

        void write_snapshot(SimulationT const& simulation) override
        {
            std::string line{ std::format("{},{:v:}", simulation.step(), simulation.time()) };
            for (auto element : measurement_.elements())
                std::format_to(std::back_inserter(line), ",{}", measurement_.fraction(element, crystal_->size()));
            utility::file::append<utility::file::Type::csv>(writer_path(), line += '\n');
        }

        C const* crystal_{};
        microstate::atomic::measurements::Composition<C> measurement_;
    };
}
