#pragma once
#include "lattice/types.h"
#include "kmc/observer.h"
#include "kmc/simulation.h"
#include "utility/file.h"
#include "utility/build_info.h"
#include <format>

namespace kmc::observers
{
    template <class Simulation_>
    class Settings : public kmc::Observer<Simulation_>
    {
    public:
        static constexpr auto geometry_data{lattice::geometry::Data::none};
        explicit Settings(std::filesystem::path const& root = {}) : root_{ root } {}

    private:
        bool observes_snapshots() const override { return false; }
        std::string_view name() const override { return "settings"; }

        void initialize(Simulation_ const& kmc) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::txt>(root_ / "kinetics", kmc.kinetics_settings());
            auto const& microstate{ kmc.microstate() };
            utility::file::write<utility::file::Type::txt>(root_ / "geometry", std::format("{}", microstate.geometry()));
            utility::file::write<utility::file::Type::txt>(root_ / "microstate", std::format("{}", microstate));
            utility::file::write<utility::file::Type::txt>(root_ / "rng", std::format("{}", kmc.rng()));
            utility::file::write<utility::file::Type::txt>(root_ / "processes", kmc.process_settings());
            utility::file::write<utility::file::Type::txt>(root_ / "provenance", kinetalis::build_info());
        }
        std::filesystem::path root_;
    };
}
