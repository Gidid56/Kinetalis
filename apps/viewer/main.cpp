#include "pch.h"
#include "panel.h"
#include "catalysis/viewer.h"
#include "dealloying/viewer.h"
#include "magnetism/viewer.h"

namespace campaign_browser
{
    class Window final : public viewer::Viewer
    {
    public:
        template <class Simulation>
        Window(cli::Options const& options, batch::Campaign<Simulation> const& campaign)
            : browser_{options, campaign}
        {
            open(options, campaign);
        }

    private:
        template <class Simulation>
        void open(cli::Options const& options, batch::Campaign<Simulation> const& campaign)
        {
            auto const& setup = campaign.setups.at(options.setup);
            std::println("Campaign: {}\nSetup {}: {}", options.id, options.setup, setup.name);
            std::println("Replicate: {}\nCampaign seed: {}\nSample seed: {}", options.replicate,
                campaign.seed, simulation::RNG::seed_to_string(setup.seed.value()));
            load<Simulation>(setup, campaign.analysis_plan);
        }

        void draw_controls() override
        {
            try { pending_ = draw_panel(browser_); }
            catch (std::exception const& exception) { error_ = exception.what(); }
            if (!error_.empty())
                ImGui::TextWrapped("Could not load sample: %s", error_.c_str());
            if (session() && controller().task() == viewer::Task::pause && session()->completed())
                ImGui::TextDisabled("Finished. Restart to run again.");
        }

        void before_frame() override
        {
            auto request = std::exchange(pending_, Request::none);
            if (request == Request::none) return;
            try
            {
                browser_.load(request == Request::randomize, [this](auto const& options, auto const& campaign) {
                    open(options, campaign);
                });
                error_.clear();
            }
            catch (std::exception const& exception)
            {
                error_ = exception.what();
            }
        }

        Browser browser_;
        Request pending_{};
        std::string error_;
    };
}

int main(int argc, char** argv)
{
    return cli::launch(cli::App::viewer, {argv + 1, static_cast<std::size_t>(argc - 1)},
        [argc](cli::Options const& options, auto const& campaign) {
            campaign_browser::Window window{options, campaign};
            if (argc > 1) window.run();
            return window.exec();
        });
}
