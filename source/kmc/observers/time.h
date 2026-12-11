#pragma once
#include "writer.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <format>

namespace kmc::observers
{
    template <class SimulationT>
    class Time : public Writer<SimulationT>
    {
    public:
        using Writer<SimulationT>::Writer;
        using Writer<SimulationT>::writer_path;
        using Writer<SimulationT>::default_header;

    private:
        std::string_view name() const override { return "time"; }

        void write_init(SimulationT const&) override
        {
            utility::file::write<utility::file::Type::csv>(writer_path(), std::format("{}\n", default_header));
        }

        void write_snapshot(SimulationT const& simulation) override
        {
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:}\n", simulation.step(), simulation.time()));
        }
    };
}
