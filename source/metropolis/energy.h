#pragma once
#include "lattice/types.h"
#include "observer.h"
#include "physics/literals.h"
#include "physics/format.h"
#include "utility/file.h"
#include <concepts>
#include <cstddef>
#include <filesystem>
#include <format>
#include <string_view>

namespace metropolis
{
    // Tracks the total model energy without reevaluating the Hamiltonian
    // after each accepted move. Requires a full energy evaluation at initialization.
    template <class Simulation_>
    requires requires(Simulation_ const& sim)
    {
        { sim.model().energy(sim.microstate()) } -> std::same_as<physics::quantity::Energy>;
    }
    class Energy final : public metropolis::Observer<Simulation_>
    {
    public:
        static constexpr auto geometry_data{lattice::geometry::Data::none};
        using Quantity = physics::quantity::Energy;
        using Microstate = typename Simulation_::Microstate;
        using Proposal = typename Simulation_::Model::Proposal;

        explicit Energy(std::filesystem::path const& root = {}) : root_{root} {}

        Quantity total() const noexcept { return total_; }

        Quantity mean() const
        {
            return count_ ? total_ / static_cast<double>(count_) : Quantity{};
        }

        void describe(simulation::Observables& out) const override
        {
            out.series("Energy per site", "eV", electron_volts(mean()),
                simulation::observable::Coordinate::sweeps);
        }

    private:
        std::string_view name() const override { return "energy"; }

        static double electron_volts(Quantity energy)
        {
            using namespace physics::unit::literals;
            return (energy / Quantity{1_eV}).value();
        }

        void initialize(Simulation_ const& sim) override
        {
            count_ = sim.microstate().geometry().size();
            total_ = sim.model().energy(sim.microstate());

            if (not root_.empty())
                utility::file::write<utility::file::Type::csv>(root_ / name(),
                    "key:attempt,sweeps,total_energy/eV,energy_per_site/eV\n");
        }

        void observe_accepted(Microstate const&, Proposal const&, Quantity delta) override
        {
            total_ += delta;
        }

        void snapshot(Simulation_ const& sim) override
        {
            if (root_.empty()) return;
            utility::file::append<utility::file::Type::csv>(root_ / name(),
                std::format("{},{},{:v:eV;.17g},{:v:eV;.17g}\n", sim.attempts(), sim.sweeps(),
                    total_, mean()));
        }

        Quantity total_{};
        std::size_t count_{};
        std::filesystem::path root_;
    };
}
