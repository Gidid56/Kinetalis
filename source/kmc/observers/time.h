#pragma once
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <format>

namespace kmc::observers
{
    template <class SimulationT>
    class Time : public kmc::Observer<SimulationT>
    {
    public:
        explicit Time(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<SimulationT>::Subscription;

    private:
        kmc::Subscription subscriptions() const override { return kmc::Subscription::snapshot; }
        std::string_view name() const override { return "time"; }

        void initialize(SimulationT const&) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()), std::format("{}\n", "key:step,time/s"));
        }

        void snapshot(SimulationT const& simulation) override
        {
            if (root_.empty()) return;
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:}\n", simulation.step(), simulation.time()));
        }
        std::filesystem::path root_;
    };
}
