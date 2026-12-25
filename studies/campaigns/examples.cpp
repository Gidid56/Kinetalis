#include "examples.h"
#include "catalysis/analysis/plans.h"
#include "catalysis/setups/setups.h"
#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "kmc/observers/surface.h"
#include "kmc/observers/time.h"
#include "magnetism/analysis/plans.h"
#include "magnetism/parameters.h"
#include "magnetism/setups/setups.h"
#include "simulation/limits.h"

namespace study::examples
{
    using namespace physics::unit::literals;

    namespace
    {
        // Bound work even when every candidate is rejected.
        template <class Factory>
        auto example(std::string name, Factory measurements)
        {
            return batch::make_campaign(std::move(name), [measurements](std::filesystem::path const& path) {
                auto plan = measurements(path);
                plan.template add<simulation::limit::Attempts>().set_limit(100'000);
                return plan;
            });
        }

        auto surface(std::filesystem::path const& path)
        {
            auto plan = dealloying::analysis::plan::basic(path);
            plan.add<kmc::observer::Time>(path);
            plan.add<kmc::observer::Surface>(path);
            return plan;
        }
    }

    dealloying::Campaign cavity()
    {
        auto campaign = example("Internal cavity", surface);
        campaign.seed = "1ac8bdf4-b642d7dc-c96d325a-3551ed4b-4dedef67-2a9f380d-134afaa5-4dab3c7a";
        for (auto potential : {0.82_V, 0.88_V})
            campaign.setups.push_back(dealloying::setup::internal_cavity(0.10, potential, 300_K, 10_nm));
        return campaign;
    }

    dealloying::Campaign nanoparticle()
    {
        auto campaign = example("Nanoparticle dealloying", surface);
        campaign.seed = "d8857ea5-dffeadc2-da9be196-db9a09b5-86dbc2a9-d8e746e3-e7adaedd-2c3152a5";
        for (auto radius : {2_nm, 4_nm})
            campaign.setups.push_back(dealloying::setup::nanoparticle(0.25, 0.98_V, 300_K, radius));
        return campaign;
    }

    batch::Campaign<catalysis::AdsorptionSimulation> adsorption()
    {
        auto campaign = example("Reversible CO adsorption", catalysis::analysis::plan::adsorption);
        campaign.seed = "a9f1fe31-7d2449d3-b19f9448-415a82dc-c0dff035-48c0efe6-855a768d-f561e5bc";
        campaign.setups.push_back(catalysis::setup::adsorption());
        return campaign;
    }

    batch::Campaign<catalysis::ZGBSimulation> zgb()
    {
        auto campaign = example("ZGB oxidation", catalysis::analysis::plan::zgb);
        campaign.seed = "37ac268c-b8e9d304-c38bfe68-3312d46e-8984627e-b6cd0db3-f41dc6c4-2d4cc955";
        for (auto y : {0.45, 0.55})
        {
            auto setup = catalysis::setup::zgb(y, 64);
            setup.name = std::format("ZGB; y_CO = {}; 64 x 64", y);
            campaign.setups.push_back(std::move(setup));
        }
        return campaign;
    }

    magnetism::Campaign<magnetism::model::Ising> ising()
    {
        using Model = magnetism::model::Ising;
        auto campaign = example("Ising ferromagnet", magnetism::analysis::plan::statistics<Model>);
        campaign.seed = "3ffb768a-6ce85a9f-6b5f1bbf-cd1377a6-553f5cd0-125775cd-00fc432e-e3b76583";
        for (auto temperature : {300_K, 1500_K})
        {
            Model model{temperature};
            model.hamiltonian().set(magnetism::hamiltonian::ferromagnetic);
            auto setup = magnetism::setup::random(model, magnetism::setup::fcc(4_nm));
            setup.name = std::format("Ising; T = {:K}", temperature);
            campaign.setups.push_back(std::move(setup));
        }
        return campaign;
    }

    magnetism::Campaign<Chiral> chiral()
    {
        auto campaign = example("Chiral magnet", magnetism::analysis::plan::statistics<Chiral>);
        campaign.seed = "e4159113-fef4eca3-483344c9-0bb306b2-c936eb1b-3bce7794-dbdbf793-f7ad3285";
        Chiral model{20_K};
        model.hamiltonian().set(magnetism::hamiltonian::chiral);
        model.hamiltonian().set_magnetic_field(1_T);
        auto setup = magnetism::setup::random(model, magnetism::setup::fcc(4_nm));
        setup.name = "Heisenberg; T = 20 K; B = 1 T";
        campaign.setups.push_back(std::move(setup));
        return campaign;
    }
}
