#pragma once
#include "options.h"
#include "batch/seeds.h"
#include "campaigns/catalogue.h"
#include "utility/process.h"
#include <optional>
#include <print>
#include <sstream>
#include <utility>

namespace cli
{
    namespace catalogue = study::catalogue;

    inline void help(App app)
    {
        const bool batch = app == App::batch;
        std::println("Usage: {} <campaign> [--seed SEED] {}",
            batch ? "kinetalis_batch" : "kinetalis_viewer",
            batch ? "[--concurrency N] [--results-dir PATH]" : "[--setup INDEX] [--replicate INDEX]");
        std::println("  --list            List campaigns\n"
                     "  --info ID         Show campaign settings and numbered setups\n"
                     "  --seed SEED       Campaign seed (eight hex words separated by hyphens) or random\n"
                     "  --version         Show build provenance\n"
                     "  -h, --help        Show this help");
        if (batch)
            std::println("  --concurrency N   Maximum simultaneous samples (default {})\n"
                         "  --results-dir PATH  Output directory (default ./results, explicit relative paths use HOME)\n"
                         "  --postprocess [PATH]  Re-run the campaign-specific reduction (default: latest completed campaign)",
                Options{}.concurrency);
        else
            std::println("  --setup INDEX     Zero-based setup number (default 0)\n"
                         "  --replicate INDEX Zero-based replicate number (default 0)\n"
                         "  Without arguments the viewer opens dealloying.cavity paused.");
    }

    struct CampaignLabels
    {
        char const* name;
        char const* heading;
    };

    inline CampaignLabels labels(catalogue::Kind kind)
    {
        using enum catalogue::Kind;
        switch (kind)
        {
        case example: return {"example", "Examples"};
        case custom: return {"custom", "Custom campaigns"};
        case research: return {"research", "Research campaigns"};
        }
        std::unreachable();
    }

    // The catalogue emits consecutive groups. Skip headings for empty groups.
    inline void grouped_campaigns(auto heading, auto item)
    {
        std::optional<catalogue::Kind> previous;
        catalogue::for_each([&](catalogue::Entry entry, auto) {
            if (previous != entry.kind)
            {
                heading(labels(entry.kind).heading);
                previous = entry.kind;
            }
            item(entry);
        });
    }

    inline void list()
    {
        grouped_campaigns([](char const* title) { std::println("{}", title); },
            [](catalogue::Entry entry) { std::println("  {:38} {}", entry.id, entry.description); });
    }

    template <class Simulation>
    void info(catalogue::Entry entry, batch::Campaign<Simulation> const& campaign)
    {
        std::println("{}  ({})\n{}\nAlgorithm: {}\nSetups: {}  Replicates: {}  Samples: {}",
            entry.id, labels(entry.kind).name,
            entry.description, Simulation::algorithm_name, campaign.setup_count(), campaign.replicate_count,
            campaign.sample_count());
        std::println("Campaign seed: {}", campaign.seed.empty() ? "random" : campaign.seed);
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

    template <class Simulation>
    void prepare_sample(App app, Options const& options, batch::Campaign<Simulation>& campaign)
    {
        if (options.setup >= campaign.setup_count() || options.replicate >= campaign.replicate_count)
            throw std::invalid_argument{std::format(
                "Invalid sample for {}. Expected setup < {} and replicate < {} (both zero-based).",
                options.id, campaign.setup_count(), campaign.replicate_count)};

        if (!options.seed.empty())
            campaign.seed = options.seed == "random" ? "" : options.seed;
        // Resolve a random root once, before allocating a lattice or creating output.
        simulation::RNG root{campaign.seed};
        campaign.seed = simulation::RNG::seed_to_string(root.seed());
        if (app == App::viewer)
            campaign.setups.at(options.setup).seed =
                batch::campaign::sample_seed(root.seed(), options.setup, options.replicate);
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
                else
                {
                    if (options.action == Action::run)
                        prepare_sample(app, options, campaign);
                    status = run(options, campaign);
                }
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
