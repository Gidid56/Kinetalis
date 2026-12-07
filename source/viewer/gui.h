#pragma once
#include <vector>
#include <optional>
#include <locale>
#include "viewer/core.h"
#include "kmc/event.h"
#include "sample.h"
#include "output/phases.h"
#include "utility/enums.h"

class viewer::GUI : public Magnum::ImGuiIntegration::Context
{
public:
    explicit GUI(Viewer&, ImGuiContext*);

    void synchronize();
    void draw();

    void reset();

    void showViewerControls();
    void showSimulationControls();
    void showSimulationStatus();
    void showKineticStatistics();
    void showDealloyingAnalysis();
    void showLatticeStats(Lattice const&);
    void showSelection(lattice::Index, Lattice const&);

    void highlight(lattice::Index index) { selectedSite_ = index; }
    void clearHighlight() { selectedSite_.reset(); }

    auto showAtoms() const { return showAtoms_; }
    auto showFrame() const { return showFrame_; }
    auto showPaths() const { return showPaths_; }
    auto showAxes() const { return showAxes_; }

    auto& viewer() { return viewer_; }

private:
    Viewer& viewer_;

    gui::Status status_{};
    std::vector<gui::Sample> pendingSamples_;

    bool showAtoms_{ true }, showFrame_{ true }, showPaths_{ false }, showAxes_{ false };

    std::optional<lattice::Index> selectedSite_;

    std::vector<double> times_;

    enums::array<output::Phases::Phase, std::vector<double>> phaseFractions_{}, phaseDiameters_{};
    enums::array<kmc::event::Type, std::vector<double>> event_fluxes_{};

    std::locale locale_{ "" };
};
