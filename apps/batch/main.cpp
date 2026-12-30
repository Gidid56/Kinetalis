#include "pch.h"
#include "../launch.h"
#include "postprocess.h"
#include "batch/runner.h"

int main(int argc, char** argv)
{
    return cli::launch(cli::App::batch, {argv + 1, static_cast<std::size_t>(argc - 1)},
        [](cli::Options const& options, batch::campaign::Base const& campaign) {
            if (options.action == cli::Action::postprocess)
            {
                if (not campaign.postprocessor)
                    throw std::invalid_argument{"The selected campaign has no custom postprocessor."};
                const auto path{ cli::resolve_postprocess_path(options, campaign.name) };
                std::println("Postprocessing campaign: {}\nResults: {}", options.id, path.string());
                campaign.postprocessor(path);
                std::println("Postprocessing completed successfully.");
                return EXIT_SUCCESS;
            }
            std::println("Campaign: {}\nConcurrency: {}\nResults: {}", options.id,
                options.concurrency, std::filesystem::absolute(options.results).string());
            batch::Runner runner{options.results, options.concurrency};
            return runner.run(campaign) ? EXIT_SUCCESS : EXIT_FAILURE;
        });
}
