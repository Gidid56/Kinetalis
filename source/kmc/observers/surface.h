#pragma once
#include <algorithm>
#include <stdexcept>
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/measurements/surface.h"
#include "utility/file.h"

namespace kmc::observers
{
    template <class SimulationT>
    class Surface : public kmc::Observer<SimulationT>
    {
    public:
        explicit Surface(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;
        using C = typename SimulationT::MicrostateType;
        static_assert(microstate::IsAtomicMicrostate<C>);
        using MicrostateType = C;

        void initialize(SimulationT const& simulation) override
        {
            crystal_ = &simulation.microstate();
            measurement_.initialize(*crystal_);

            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()),
                std::string{ "key:step,time/s" } + ",surface_sites,broken_bonds\n");
        }

        Subscription subscriptions() const override
        {
            return Subscription::snapshot | Subscription::selected | Subscription::processed;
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

        void snapshot(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:},{},{}\n", simulation.step(), simulation.time(), sites(), bonds()));
        }

        auto sites() const { return measurement_.sites(); }
        auto bonds() const { return measurement_.bonds(); }

    private:
        std::string_view name() const override { return "surface"; }

        C const* crystal_{};
        microstate::atomic::measurements::Surface<C> measurement_;
        std::filesystem::path root_;
    };
}
