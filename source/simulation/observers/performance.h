#pragma once
#include "output/writer.h"
#include "utility/file.h"
#include "physics/format.h"

namespace simulation::observers
{
    class Performance : public output::Writer<simulation::Base>
    {
    public:
        using Writer::Writer;
    private:
        std::string_view name() const override { return "performance"; }
        void write_init(simulation::Base const&) override
        {
            utility::file::write<utility::file::Type::csv>(writer_path(), "key:step,runtime/s,per_step/ns\n");
        }
        void write_snapshot(simulation::Base const& sim) override
        {
            if (not sim.step()) return;
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:},{:v:ns}\n", sim.step(), sim.run_duration(), sim.run_duration() / sim.step()));
        }
    };
}
