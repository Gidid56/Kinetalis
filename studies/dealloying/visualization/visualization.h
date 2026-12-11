#pragma once
#include "viewer/extension.h"
#include "dealloying/model.h"
#include "dealloying/process.h"
#include "dealloying/analysis/regime.h"
#include "dealloying/analysis/phases.h"
#include "dealloying/analysis/event_flux.h"
#include "dealloying/analysis/descriptor_format.h"
#include "kmc/observers/kinetic_statistics.h"
#include "utility/enums.h"
#include <optional>
#include <functional>
#include <vector>

namespace studies::dealloying::visualization
{
    // Scientific panels and candidate-path rendering for the dealloying study.
    class Visualization final : public viewer::Extension
    {
    public:
        explicit Visualization(process::Diffusion diffusion = {}) : diffusion_{ diffusion } {}

        std::function<void(viewer::gui::Status&, viewer::gui::Sample*)> bind(AnalysisPlan& plan) const;
        void synchronize(viewer::gui::Status const&, std::span<viewer::gui::Sample const>) override;
        void show_status() const override;
        void draw() const override;
        bool moves_atom(std::string_view name) const override { return name == process::Diffusion::name; }
        void append_holograms(viewer::Atomic const&, std::span<lattice::Index const>,
            std::vector<viewer::scene::Point>&) const override;

    private:
        struct StatusData
        {
            std::optional<analysis::Regime::Condition> reached_conditions;
            kmc::observers::KineticStatistics<SimulationType>::Counts kinetic_counts{};
        };

        struct SampleData
        {
            std::optional<analysis::Phases::Data> phases_data;
            std::optional<analysis::EventFlux::Data> event_flux_data;
        };

        void show_kinetic_statistics() const;
        void show_dealloying_analysis() const;

        // Only accessed by the renderer after consuming a synchronized copy.
        StatusData status_{};
        std::vector<double> times_;
        enums::array<analysis::Phases::Phase, std::vector<double>> phase_fractions_{}, phase_correlation_lengths_{};
        enums::array<Event, std::vector<double>> event_fluxes_{};

        process::Diffusion diffusion_;
    };
}
