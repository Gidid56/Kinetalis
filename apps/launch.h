#pragma once
#include "options.h"
#include "campaigns/catalogue.h"
#include "utility/process.h"
#include <print>
#include <sstream>

namespace cli
{
    namespace catalogue = study::catalogue;

    inline void help(App app)
    {
        const bool batch = app == App::batch;
        std::println("Usage: {} <campaign> {}",
            batch ? "kinetalis_batch" : "kinetalis_viewer",
            batch ? "[--concurrency N] [--results-dir PATH]" : "[--setup INDEX]");
        std::println("  --list            List campaigns\n"
                     "  --info ID         Show campaign settings and numbered setups\n"
                     "  --version         Show build provenance\n"
                     "  -h, --help        Show this help");
        if (batch)
            std::println("  --concurrency N   Maximum simultaneous samples (default {})\n"
                         "  --results-dir PATH  Output directory (default ./results, explicit relative paths use HOME)",
                Options{}.concurrency);
        else
            std::println("  --setup INDEX     Zero-based setup number (default 0)\n"
                         "  Without arguments the viewer opens dealloying.cavity.");
    }

    inline void list()
    {
        for (auto kind : {catalogue::Kind::example, catalogue::Kind::research})
        {
            std::println("{}", kind == catalogue::Kind::example ? "Examples" : "Research campaigns");
            catalogue::for_each([&](catalogue::Entry entry, auto) {
                if (entry.kind == kind)
                    std::println("  {:38} {}", entry.id, entry.description);
            });
        }
    }

    template <class Simulation>
    void info(catalogue::Entry entry, batch::Campaign<Simulation> const& campaign)
    {
        std::println("{}  ({})\n{}\nAlgorithm: {}\nSetups: {}  Replicates: {}  Samples: {}",
            entry.id, entry.kind == catalogue::Kind::example ? "example" : "research",
            entry.description, Simulation::algorithm_name, campaign.setup_count(), campaign.replicate_count,
            campaign.sample_count());
        for (std::size_t i{}; i < campaign.setup_count(); ++i)
            std::println("  {:4}  {}", i, campaign.setup_name(i));
        std::println("\nAnalysis plan");
        for (auto const& observer : campaign.analysis_plan({}))
        {
            std::println("  {}", observer->name());
            std::istringstream settings{observer->settings()};
            for (std::string line; std::getline(settings, line);)
                if (!line.empty())
                    std::println("    {}", line);
        }
    }

    // Defer runner and window construction until a valid launch has been selected.
    int launch(App app, std::span<char const* const> args, auto&& run)
    {
        try
        {
            const auto options = parse(app, args);
            switch (options.action)
            {
                case Action::help: help(app); return EXIT_SUCCESS;
                case Action::version: std::print("{}", utility::process::build_info()); return EXIT_SUCCESS;
                case Action::list: list(); return EXIT_SUCCESS;
                default: break;
            }

            int status{EXIT_SUCCESS};
            bool found = catalogue::visit(options.id, [&](catalogue::Entry entry, auto&& campaign) {
                if (options.action == Action::info)
                    info(entry, campaign);
                else if (options.setup >= campaign.setup_count())
                    throw std::invalid_argument{std::format(
                        "Setup {} is out of range for {}. Use --info {} to see valid indices.",
                        options.setup, entry.id, entry.id)};
                else
                    status = run(options, campaign);
            });
            if (!found)
                throw std::invalid_argument{std::format("Unknown campaign '{}'. Use --list for available IDs.", options.id)};
            return status;
        }
        catch (std::exception const& error)
        {
            std::println(stderr, "Error: {}", error.what());
            return EXIT_FAILURE;
        }
    }
}
