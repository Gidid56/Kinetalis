#include "pch.h"
#include "../launch.h"
#include "catalysis/viewer.h"
#include "dealloying/viewer.h"
#include "magnetism/viewer.h"

int main(int argc, char** argv)
{
    return cli::launch(cli::App::viewer, {argv + 1, static_cast<std::size_t>(argc - 1)},
        []<class Simulation>(cli::Options const& options, batch::Campaign<Simulation> const& campaign) {
            auto const& setup = campaign.setups.at(options.setup);
            std::println("Campaign: {}\nSetup {}: {}", options.id, options.setup, setup.name);
            std::println("Replicate: {}\nCampaign seed: {}\nSample seed: {}", options.replicate,
                campaign.seed, simulation::RNG::seed_to_string(setup.seed.value()));
            viewer::Application<Simulation> window{setup, campaign.analysis_plan};
            return window.run().exec();
        });
}
