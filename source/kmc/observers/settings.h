#pragma once
#include "writer.h"
#include "kmc/simulation.h"
#include "utility/file.h"
#include "utility/build_info.h"
#include <format>

namespace kmc::observers
{
    template <class SimulationT>
    class Settings : public Writer<SimulationT>
    {
    public:
        using Writer<SimulationT>::Writer;
        using Writer<SimulationT>::root_path;

    private:
        std::string_view name() const override { return "settings"; }
        bool uses_snapshot_resolution() const override { return false; }

        void write_init(SimulationT const& kmc) override
        {
            utility::file::write<utility::file::Type::txt>(root_path() / "kinetics", kmc.kinetics_settings());
            auto const& microstate{ kmc.microstate() };
            utility::file::write<utility::file::Type::txt>(root_path() / "geometry", std::format("{}", microstate.geometry()));
            utility::file::write<utility::file::Type::txt>(root_path() / "microstate", std::format("{}", microstate));
            utility::file::write<utility::file::Type::txt>(root_path() / "seed", std::format("{}", kmc.rng()));
            utility::file::write<utility::file::Type::txt>(root_path() / "processes", kmc.process_settings());
            utility::file::write<utility::file::Type::txt>(root_path() / "provenance", kinetalis::build_info());
        }
    };
}
