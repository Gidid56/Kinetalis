#pragma once
#include "../launch.h"
#include "parameters.h"
#include <optional>
#include <string>
#include <vector>

namespace campaign_browser
{
    namespace catalogue = study::catalogue;

    struct Selection
    {
        std::string id;
        std::size_t setup{}, replicate{};
        std::string seed;
        bool operator==(Selection const&) const = default;

        std::string command() const
        {
            return std::format("kinetalis_viewer {} --setup {} --replicate {} --seed {}",
                id, setup, replicate, seed);
        }
    };

    // Browsing retains labels and formatted parameters for one campaign. Building a lattice
    // is an explicit operation, independent of changing the preview.
    struct Preview
    {
        catalogue::Entry entry{};
        std::string_view algorithm;
        std::vector<std::string> setups;
        std::size_t replicates{};
        std::vector<Parameters> values;
    };

    class Browser
    {
    public:
        Browser(cli::Options const& options, std::string const& resolved_seed)
            : active_{Selection{std::string{options.id}, options.setup, options.replicate, resolved_seed}}
        {
            cancel();
        }

        Preview const& preview() const { return preview_; }
        auto const& active() const { return active_; }
        bool changed() const { return active_ != selection; }

        void browse(std::string_view id)
        {
            if (id == preview_.entry.id) return;
            bool found = catalogue::visit(id, [&](catalogue::Entry entry, auto const& campaign) {
                using Simulation = typename std::remove_cvref_t<decltype(campaign)>::Simulation;
                Preview next{entry, Simulation::algorithm_name, {}, campaign.replicate_count, {}};
                for (auto const& setup : campaign.setups)
                {
                    next.setups.push_back(setup.name);
                    next.values.push_back(setup_parameters(setup));
                }
                selection = active_ && active_->id == id ? *active_ :
                    Selection{std::string{id}, 0, 0, campaign.seed};
                preview_ = std::move(next);
            });
            if (!found) throw std::invalid_argument{"Unknown campaign"};
        }

        void cancel()
        {
            if (!active_) return;
            browse(active_->id);
            selection = *active_;
        }

        // Call between frames. An unsuccessful replacement can be retried
        // even after the old session has been released.
        void load(bool randomize, auto&& open)
        {
            bool found = catalogue::visit(selection.id, [&](auto, auto&& campaign) {
                cli::Options options;
                options.id = selection.id;
                options.setup = selection.setup;
                options.replicate = selection.replicate;
                options.seed = randomize ? std::string_view{"random"} : std::string_view{selection.seed};
                cli::prepare_sample(cli::App::viewer, options, campaign);
                active_.reset();
                open(options, campaign);
                selection.seed = campaign.seed;
                active_ = selection;
            });
            if (!found) throw std::invalid_argument{"Unknown campaign"};
        }

        Selection selection;

    private:
        std::optional<Selection> active_;
        Preview preview_;
    };
}
