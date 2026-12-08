#pragma once
#include <vector>
#include <optional>
#include <locale>
#include "viewer/core.h"
#include "kmc/event.h"
#include "sample.h"
#include "dealloying/analysis/phases.h"
#include "utility/enums.h"

class viewer::GUI : public Magnum::ImGuiIntegration::Context
{
public:
    explicit GUI(Viewer&, ImGuiContext*);

    void synchronize();
    void draw();

    void reset();

    void show_viewer_controls();
    void show_simulation_controls();
    void show_simulation_status();
    void show_kinetic_statistics();
    void show_dealloying_analysis();
    void show_lattice_stats(Geometry const&);
    void show_selection(lattice::Index, Geometry const&);

    void highlight(lattice::Index index) { selected_site_ = index; }
    void clear_highlight() { selected_site_.reset(); }

    auto show_atoms() const { return show_atoms_; }
    auto show_frame() const { return show_frame_; }
    auto show_paths() const { return show_paths_; }
    auto show_axes() const { return show_axes_; }

    auto& viewer() { return viewer_; }

private:
    Viewer& viewer_;

    gui::Status status_{};
    std::vector<gui::Sample> pending_samples_;

    bool show_atoms_{ true }, show_frame_{ true }, show_paths_{ false }, show_axes_{ false };

    std::optional<lattice::Index> selected_site_;

    std::vector<double> times_;

    enums::array<studies::dealloying::analysis::Phases::Phase, std::vector<double>> phase_fractions_{}, phase_diameters_{};
    enums::array<studies::dealloying::Event, std::vector<double>> event_fluxes_{};

    std::locale locale_{ "" };
};
