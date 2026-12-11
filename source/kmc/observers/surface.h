#pragma once
#include <algorithm>
#include <stdexcept>
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/surface.h"
#include "utility/file.h"

namespace kmc::observers
{
    template <class SimulationT>
    class Surface : public kmc::observers::Writer<SimulationT>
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

        void capture_init(SimulationT const& simulation) override
        {
            crystal_ = &simulation.microstate();
            measurement_.initialize(*crystal_);
        }

        Subscription subscriptions() const override
        {
            return Writer::subscriptions() | Subscription::selected | Subscription::processed;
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
            utility::file::write<utility::file::Type::csv>(writer_path(),
                std::string{ default_header } + ",surface_sites,broken_bonds\n");
        }

        void write_snapshot(SimulationT const& simulation) override
        {
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:},{},{}\n", simulation.step(), simulation.time(), sites(), bonds()));
        }

        auto sites() const { return measurement_.sites(); }
        auto bonds() const { return measurement_.bonds(); }

    private:
        std::string_view name() const override { return "surface"; }

        C const* crystal_{};
        microstate::atomic::measurements::Surface<C> measurement_;
    };
}
