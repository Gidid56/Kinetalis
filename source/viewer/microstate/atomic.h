#pragma once
#include "viewer/physical.h"
#include "site_controls.h"
#include "element_colors.h"
#include "viewer/rendering/spheres.h"
#include "viewer/rendering/lines.h"
#include "viewer/synchronization/state_buffer.h"
#include "microstate/element/elements.h"
#include <functional>
#include <memory>
#include <atomic>
#include <vector>
#include <span>
#include <optional>

namespace viewer::atomic
{
    using Microstate = microstate::Elements<>;
    using Coordination = microstate::element::Count;
    struct State
    {
        chemistry::Element element{};
        Coordination coordination{};
        bool is_bulk(std::size_t max_neighbors) const noexcept { return coordination == max_neighbors; }
    };
    enum class ViewMode { elements, coordination, id };

    using Overlay = std::function<void(Microstate const&,
        std::span<lattice::Index const>, std::vector<rendering::Sphere>&,
        std::vector<rendering::Line>&)>;

    class View final : public PhysicalView
    {
    public:
        explicit View(Microstate const&, Overlay = {});
        ~View() override;

        Geometry const& geometry() const noexcept override { return live_.geometry(); }
        void synchronize(Task) override;
        void draw(Camera3D&, bool picking) override;
        void select(ObjectId) override;
        void clear_selection() override;
        void show_export_controls(Task) override;
        void show_controls() override;
        std::vector<VisibilityControl> visibility_controls() override;
        void show_inspection() override;
        viewer::Replay* replay() noexcept override;

        Replay& enable_replay(std::size_t max_records);
        void display(Microstate const& state) noexcept { displayed_ = &state; }
        void publish_sites(std::span<lattice::Index const>, bool moves_atom, Microstate const&);

    private:
        static std::uint16_t pack(State) noexcept;
        static State unpack(std::uint16_t) noexcept;
        static State capture(Microstate::Site const&) noexcept;
        void publish(Microstate::Site const&) noexcept;
        void update(lattice::Index, State);
        void update_all();
        void update_overlays();

        Microstate const& live_;
        Microstate const* displayed_;
        Overlay overlay_;
        StateBuffer<std::uint16_t> states_;
        std::unique_ptr<std::atomic_bool[]> highlighted_;
        std::atomic<ObjectId> selected_{}; // Atom tracked by the worker.
        std::optional<ObjectId> inspected_site_; // Render-thread override: inspect a fixed site (0 clears inspection).
        rendering::Spheres spheres_;
        rendering::Lines paths_;
        ui::SiteControls controls_;
        float diameter_{};
        std::unique_ptr<Replay> replay_;
        ui::ElementColors elements_{};
        ViewMode mode_{ViewMode::coordination};
        Task task_{Task::pause};
        bool show_bulk_{}, overlays_dirty_{true};
        std::vector<lattice::Index> highlighted_sites_;
        std::string export_error_;
    };
}

namespace viewer
{
    template <>
    struct MicrostateVisualization<atomic::Microstate>
    {
        static std::unique_ptr<PhysicalView> create(atomic::Microstate const& state)
        {
            return std::make_unique<atomic::View>(state);
        }
    };
}
