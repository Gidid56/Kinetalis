#include "examples.h"
#include "make_campaign.h"

namespace study::examples
{
    using namespace physics::unit::literals;

    dealloying::Campaign cavity()
    {
        auto campaign = make_campaign("Internal cavity", {
            dealloying::setup::internal_cavity(0.10, 0.88_V, 300_K, 20_nm),
            dealloying::setup::internal_cavity(0.10, 0.82_V, 300_K, 20_nm)
        }, 10'000'000);
        campaign.seed = "1ac8bdf4-b642d7dc-c96d325a-3551ed4b-4dedef67-2a9f380d-134afaa5-4dab3c7a";
        return campaign;
    }

    dealloying::Campaign nanoparticle()
    {
        auto campaign = make_campaign("Nanoparticle dealloying", {
            dealloying::setup::nanoparticle(0.25, 0.98_V, 300_K, 4_nm),
            dealloying::setup::nanoparticle(0.25, 0.98_V, 300_K, 8_nm)
        }, 10'000'000);
        campaign.seed = "d8857ea5-dffeadc2-da9be196-db9a09b5-86dbc2a9-d8e746e3-e7adaedd-2c3152a5";
        return campaign;
    }

    batch::Campaign<catalysis::AdsorptionSimulation> adsorption()
    {
        auto setup = [](physics::quantity::Energy delta_g) {
            auto parameters = catalysis::rate_law::adsorption;
            parameters.delta_g = delta_g;
            auto result = catalysis::setup::adsorption(catalysis::AdsorptionKinetics{parameters}, 96);
            result.name = std::format("CO adsorption; delta G = {:meV}", delta_g);
            return result;
        };
        auto campaign = make_campaign("Reversible CO adsorption", {
            setup(0_meV),
            setup(-50_meV),
            setup(50_meV)
        }, 20'000'000);
        campaign.seed = "a9f1fe31-7d2449d3-b19f9448-415a82dc-c0dff035-48c0efe6-855a768d-f561e5bc";
        return campaign;
    }

    batch::Campaign<catalysis::ZGBSimulation> zgb()
    {
        auto campaign = make_campaign("ZGB oxidation", {
            catalysis::setup::zgb(0.45, 128),
            catalysis::setup::zgb(0.55, 128),
            catalysis::setup::zgb(0.30, 128)
        }, 10'000'000);
        campaign.seed = "37ac268c-b8e9d304-c38bfe68-3312d46e-8984627e-b6cd0db3-f41dc6c4-2d4cc955";
        return campaign;
    }

    magnetism::Campaign<magnetism::model::Ising> ising()
    {
        auto campaign = make_campaign("Ising ferromagnet", {
            magnetism::setup::ising(300_K, 10_nm),
            magnetism::setup::ising(1500_K, 10_nm)
        }, 100'000'000);
        campaign.seed = "3ffb768a-6ce85a9f-6b5f1bbf-cd1377a6-553f5cd0-125775cd-00fc432e-e3b76583";
        return campaign;
    }

    magnetism::Campaign<Chiral> chiral()
    {
        auto campaign = make_campaign("Chiral magnet", {
            magnetism::setup::chiral(20_K, 1_T, 12_nm),
            magnetism::setup::chiral(20_K, 0_T, 12_nm),
            magnetism::setup::chiral(20_K, 10_T, 12_nm)
        }, 100'000'000);
        campaign.seed = "e4159113-fef4eca3-483344c9-0bb306b2-c936eb1b-3bce7794-dbdbf793-f7ad3285";
        return campaign;
    }
}
