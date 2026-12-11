#pragma once
#include "simulation/observer.h"
#include "utility/file.h"
#include "physics/format.h"

namespace simulation::observers
{
    template <class SimulationT>
    class Performance : public simulation::Observer<SimulationT>
    {
    public:
        explicit Performance(std::filesystem::path const& root = {}) : root_{ root } {}

    private:
        bool observes_stopping() const override { return false; }
        std::string_view name() const override { return "performance"; }
        void initialize(SimulationT const&) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()), "key:step,runtime/s,per_step/ns\n");
        }
        void snapshot(SimulationT const& sim) override
        {
            if (root_.empty()) return;
            if (not sim.step()) return;
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:},{:v:ns}\n", sim.step(), sim.run_duration(), sim.run_duration() / sim.step()));
        }
        std::filesystem::path root_;
    };
}
