#pragma once
#include "viewer/physical.h"
#include "site_controls.h"
#include "element_colors.h"
#include "viewer/rendering/spheres.h"
#include "viewer/rendering/cylinders.h"
#include "viewer/synchronization/state_buffer.h"
#include "microstate/molecule/molecules.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace viewer::molecular
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;

    enum class ViewMode { ball_and_stick, space_filling, species };

    class View final : public PhysicalView
    {
    public:
        explicit View(Microstate const&);

        Geometry const& geometry() const noexcept override { return live_.geometry(); }
        void synchronize(Task) override;
        void draw(Camera3D&, bool picking = false) override;
        void select(ObjectId) override;
        void clear_selection() override;
        void show_controls() override;
        void show_inspection() override;
        void show_export_controls(Task) override;

        // Worker thread publishes occupation changes, never graphical data.
        void publish(lattice::Index index, SpeciesId id) noexcept
        {
            states_.publish(index, id);
        }

    private:
        bool visible(Vector3 const& anchor) const noexcept;
        void update(std::size_t index);
        void update_all();
        void update_bonds();
        void set_selection(ObjectId);

        Microstate const& live_;
        Microstate::SharedSpecies definitions_;
        StateBuffer<SpeciesId> states_;
        std::vector<SpeciesId> displayed_;
        std::size_t slots_per_site_;
        rendering::Spheres spheres_;
        rendering::Cylinders bonds_;
        ui::SiteControls controls_;
        rendering::Slice slice_{};
        float atom_size_{}, species_size_{};
        ui::ElementColors elements_{};
        ViewMode mode_{ViewMode::space_filling};
        ObjectId selected_{};
        bool bonds_dirty_{true};
        std::string export_error_;
    };
}

namespace viewer
{
    template <>
    struct MicrostateVisualization<molecular::Microstate>
    {
        static std::unique_ptr<PhysicalView> create(molecular::Microstate const& state)
        {
            return std::make_unique<molecular::View>(state);
        }
    };
}
