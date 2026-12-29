#pragma once
#include "batch/campaign.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "kmc/observers/surface.h"
#include "kmc/observers/time.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/setups/setups.h"
#include "simulation/limits.h"
#include <initializer_list>
#include <stdexcept>
#include <vector>

namespace study
{
    namespace detail
    {
        inline auto measurements(dealloying::Model const&)
        {
            return [](std::filesystem::path const& path) {
                auto plan = dealloying::analysis::plan::basic(path);
                plan.add<kmc::observer::Time>(path);
                plan.add<kmc::observer::Surface>(path);
                return plan;
            };
        }

        template <class Kinetics, class Processes>
        auto measurements(kmc::Model<catalysis::Molecules, Kinetics, Processes> const&)
        {
            using Model = kmc::Model<catalysis::Molecules, Kinetics, Processes>;
            return &catalysis::analysis::plan::statistics<kmc::Simulation<Model>>;
        }

        template <class Spin, class Hamiltonian>
        auto measurements(magnetism::Model<Spin, Hamiltonian> const&)
        {
            return &magnetism::analysis::plan::statistics<magnetism::Model<Spin, Hamiltonian>>;
        }
    }

    // Keep the setup order stable. It determines both CLI indices and sample seeds.
    template <class Model>
    auto make_campaign(std::string name, std::vector<simulation::Setup<Model>> setups,
        simulation::Step attempts = 100'000)
    {
        if (setups.empty()) throw std::invalid_argument{"A campaign needs at least one setup."};
        if (attempts == 0) throw std::invalid_argument{"The attempt limit must be positive."};
        auto campaign = batch::make_campaign(std::move(name),
            [measure = detail::measurements(setups.front().model), attempts](std::filesystem::path const& path) {
                auto plan = measure(path);
                plan.template add<simulation::limit::Attempts>().set_limit(attempts);
                return plan;
            });
        campaign.setups = std::move(setups);
        return campaign;
    }

    template <class Model>
    auto make_campaign(std::string name, std::initializer_list<simulation::Setup<Model>> setups,
        simulation::Step attempts = 100'000)
    {
        return make_campaign(std::move(name), std::vector<simulation::Setup<Model>>(setups), attempts);
    }
}
