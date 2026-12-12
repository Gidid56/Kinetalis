#pragma once
#include "viewer/physical.h"
#include "viewer/rendering/arrows.h"
#include "viewer/synchronization/state_buffer.h"
#include "spin_state.h"
#include <functional>
#include <memory>
#include <string>

namespace viewer::spin
{
    class View final : public PhysicalView
    {
    public:
        template <microstate::spin::IsValue Value_>
        explicit View(microstate::Spins<Value_> const& state)
            : View{state.geometry(),
                [&state](lattice::Index index) { return direction(state.spin(index)); },
                [&state] { return state.to_xyz_file(); },
                std::same_as<Value_, microstate::spin::XY>}
        {}

        Geometry const& geometry() const noexcept override { return geometry_; }
        void synchronize(Task) override;
        void draw(Camera3D&, bool picking = false) override;
        void select(ObjectId) override;
        void clear_selection() override;
        void show_controls() override;
        void show_inspection() override;
        void show_export_controls(Task) override;

        template <microstate::spin::IsValue Value_>
        void publish(lattice::Index index, Value_ const& value) noexcept
        {
            states_.publish(index, pack(value));
        }

    private:
        using Read = std::function<math::Vector<3>(lattice::Index)>;
        using Export = std::function<std::string()>;
        View(Geometry const&, Read, Export, bool planar);

        Geometry const& geometry_;
        Read read_;
        Export export_;
        StateBuffer<rendering::Orientation> states_;
        rendering::Arrows glyphs_;
        rendering::ArrowStyle style_;
        Vector3 minimum_{}, maximum_{};
        static constexpr float default_center{.5f}, default_width{.1f};
        float spacing_{}, default_length_{};
        float slice_center_{default_center}, slice_width_{default_width};
        Task task_{Task::pause};
        std::string export_error_;
    };
}

namespace viewer
{
    template <microstate::spin::IsValue Value_>
    struct MicrostateVisualization<microstate::Spins<Value_>>
    {
        static std::unique_ptr<PhysicalView> create(microstate::Spins<Value_> const& state)
        {
            return std::make_unique<spin::View>(state);
        }
    };
}
