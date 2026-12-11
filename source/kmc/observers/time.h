#pragma once
#include "output/writer.h"
#include "kmc/simulation.h"
#include "utility/file.h"

#include <format>

namespace kmc::observers
{
    class Time : public output::Writer
    {
    public:
        using output::Writer::Writer;

    private:
        std::string_view name() const override { return "time"; }

        void write_init(kmc::Simulation const&) override
        {
            utility::file::write<utility::file::Type::csv>(writer_path(), std::format("{}\n", default_header));
        }

        void write_snapshot(kmc::Simulation const& simulation) override
        {
            utility::file::append<utility::file::Type::csv>(writer_path(),
                std::format("{},{:v:}\n", simulation.step(), simulation.time()));
        }
    };
}
