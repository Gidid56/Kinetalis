#include "pch.h"
#include "../launch.h"
#include "batch/runner.h"

int main(int argc, char** argv)
{
    return cli::launch(cli::App::batch, {argv + 1, static_cast<std::size_t>(argc - 1)},
        [](cli::Options const& options, batch::campaign::Base const& campaign) {
            std::println("Campaign: {}\nConcurrency: {}\nResults: {}", options.id,
                options.concurrency, std::filesystem::absolute(options.results).string());
            batch::Runner runner{options.results, options.concurrency};
            return runner.run(campaign) ? EXIT_SUCCESS : EXIT_FAILURE;
        });
}
