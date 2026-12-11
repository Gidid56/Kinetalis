#pragma once
#include "output/writer.h"
#include "utility/file.h"
#include "physics/format.h"

namespace simulation::observers
{
    template <class SimulationT>
    class Performance : public output::Writer<SimulationT>
    {
    public:
        using output::Writer<SimulationT>::Writer;
        using output::Writer<SimulationT>::writer_path;
    private:
        std::string_view name() const override { return "performance"; }
        void write_init(SimulationT const&) override
        {
            utility::file::write<utility::file::Type::csv>(writer_path(), "key:step,runtime/s,per_step/ns\n");
        }
        void write_snapshot(SimulationT const& sim) override
        {
            if (not sim.step()) return;
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:},{:v:ns}\n", sim.step(), sim.run_duration(), sim.run_duration() / sim.step()));
        }
    };
}
