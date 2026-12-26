#pragma once
#include "../launch.h"
#include "parameters.h"
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace campaign_browser
{
    namespace catalogue = study::catalogue;

    struct CampaignName
    {
        std::string_view study, campaign;
    };

    constexpr CampaignName campaign_name(std::string_view id)
    {
        const auto dot = id.find('.');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 == id.size())
            return {{}, id};
        return {id.substr(0, dot), id.substr(dot + 1)};
    }

    struct Study
    {
        std::string_view name;
        std::vector<catalogue::Entry> campaigns;
    };

    // Group metadata only; campaign factories are never invoked here.
    inline auto const& studies()
    {
        static const auto groups = [] {
            std::vector<Study> result;
            catalogue::for_each([&](catalogue::Entry entry, auto) {
                const auto name = campaign_name(entry.id).study;
                auto group = std::ranges::find(result, name, &Study::name);
                if (group == result.end()) result.push_back({name, {entry}});
                else group->campaigns.push_back(entry);
            });
            return result;
        }();
        return groups;
    }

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
    struct SetupPreview
    {
        std::string name;
        Parameters parameters;
    };

    struct Preview
    {
        catalogue::Entry entry{};
        std::string_view algorithm;
        std::vector<SetupPreview> setups;
        std::size_t replicates{};
    };

    class Browser
    {
    public:
        template <class Simulation>
        Browser(cli::Options const& options, batch::Campaign<Simulation> const& campaign)
            : selection{std::string{options.id}, options.setup, options.replicate, campaign.seed},
              active_{selection}
        {
            catalogue::for_each([&](auto entry, auto) {
                if (entry.id == options.id) active_preview_ = describe(entry, campaign);
            });
            if (active_preview_.entry.id.empty()) throw std::invalid_argument{"Unknown campaign"};
        }

        Preview const& preview() const { return draft_ ? *draft_ : active_preview_; }
        auto const& active() const { return active_; }
        bool changed() const { return active_ != selection; }

        void browse(std::string_view id)
        {
            if (id == preview().entry.id) return;
            if (active_ && id == active_->id)
            {
                cancel();
                return;
            }
            bool found = catalogue::visit(id, [&](catalogue::Entry entry, auto const& campaign) {
                auto next = describe(entry, campaign);
                selection = Selection{std::string{id}, 0, 0, campaign.seed};
                draft_.emplace(std::move(next));
            });
            if (!found) throw std::invalid_argument{"Unknown campaign"};
        }

        void cancel()
        {
            if (!active_) return;
            draft_.reset();
            selection = *active_;
        }

        // Call between frames. An unsuccessful replacement can be retried
        // even after the old session has been released.
        void load(bool randomize, auto&& open)
        {
            bool found = catalogue::visit(selection.id, [&](auto entry, auto&& campaign) {
                cli::Options options;
                options.id = selection.id;
                options.setup = selection.setup;
                options.replicate = selection.replicate;
                options.seed = randomize ? std::string_view{"random"} : std::string_view{selection.seed};
                cli::prepare_sample(cli::App::viewer, options, campaign);
                auto next = describe(entry, campaign);
                active_.reset();
                open(options, campaign);
                active_preview_ = std::move(next);
                draft_.reset();
                selection.seed = campaign.seed;
                active_ = selection;
            });
            if (!found) throw std::invalid_argument{"Unknown campaign"};
        }

        Selection selection;

    private:
        template <class Simulation>
        static Preview describe(catalogue::Entry entry, batch::Campaign<Simulation> const& campaign)
        {
            if (campaign.setups.empty() || campaign.replicate_count == 0)
                throw std::invalid_argument{"Campaign has no samples"};
            Preview result{entry, Simulation::algorithm_name, {}, campaign.replicate_count};
            result.setups.reserve(campaign.setups.size());
            for (auto const& setup : campaign.setups)
                result.setups.push_back({setup.name, setup_parameters(setup)});
            return result;
        }

        std::optional<Selection> active_;
        Preview active_preview_;
        std::optional<Preview> draft_;
    };
}
