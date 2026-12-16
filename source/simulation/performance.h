#pragma once
#include "lattice/types.h"
#include "simulation/observer.h"
#include "utility/file.h"
#include "physics/format.h"

namespace simulation
{
    template <class Simulation_>
    class Performance : public simulation::Observer<Simulation_>
    {
    public:
        explicit Performance(std::filesystem::path const& root = {}) : root_{ root } {}

    private:
        std::string_view name() const override { return "performance"; }
        void initialize(Simulation_ const&) override
        {
            if (root_.empty()) return;
            utility::file::write<utility::file::Type::csv>((root_ / name()), std::format("key:{},runtime/s,per_{}/ns\n", sampling_step_name<Simulation_>(), sampling_step_name<Simulation_>()));
        }
        void snapshot(Simulation_ const& sim) override
        {
            if (root_.empty()) return;
            const auto step{sampling_step(sim)};
            if (not step) return;
            const auto runtime{sim.run_duration()};
            utility::file::append<utility::file::Type::csv>((root_ / name()),
                std::format("{},{:v:},{:v:ns}\n", step, runtime, runtime / step));
        }
        std::filesystem::path root_;
    };
}
