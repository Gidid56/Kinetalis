#pragma once
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <format>

namespace kmc::observers
{
    template <class Simulation_>
    class Time : public kmc::Observer<Simulation_>
    {
    public:
        explicit Time(std::filesystem::path const& root = {}) : root_{ root } {}
        using typename kmc::Observer<Simulation_>::Subscription;

    private:
        kmc::Subscription subscriptions() const override { return kmc::Subscription::snapshot; }
        std::string_view name() const override { return "time"; }

        void initialize(Simulation_ const&) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()), std::format("{}\n", "key:step,time/s"));
        }

        void snapshot(Simulation_ const& simulation) override
        {
            if (root_.empty()) return;
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:}\n", simulation.step(), simulation.time()));
        }
        std::filesystem::path root_;
    };
}
