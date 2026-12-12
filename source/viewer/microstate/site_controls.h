#pragma once
#include "viewer/control_layout.h"
#include "viewer/rendering/slice.h"
#include "lattice/geometry.h"
#include <algorithm>
#include <cmath>

namespace viewer::ui
{
    // Shared size and slab controls for lattice-based physical views.
    class SiteControls
    {
    public:
        explicit SiteControls(Geometry const& geometry)
        {
            using namespace physics::unit::literals;
            spacing_ = static_cast<float>((geometry.unit_cell().nearest_neighbor_distance() / 1_nm).value());
            if (not std::isfinite(spacing_) or spacing_ <= 0.f) spacing_ = .3f;
            if (geometry.size()) minimum_ = maximum_ = to_magnum(geometry.position(0));
            for (auto const& position : geometry.positions())
            {
                const auto p = to_magnum(position);
                for (std::size_t axis{}; axis < 3; ++axis)
                {
                    minimum_[axis] = std::min(minimum_[axis], p[axis]);
                    maximum_[axis] = std::max(maximum_[axis], p[axis]);
                }
            }
        }

        float spacing() const noexcept { return spacing_; }

        static float label_width()
        {
            return std::max({CalcTextSize("Color").x, CalcTextSize("Size / nm").x,
                CalcTextSize("Center").x, CalcTextSize("Width").x});
        }

        static float axis_width()
        {
            return CalcTextSize("Z").x + GetFrameHeight() + 2 * GetStyle().FramePadding.x;
        }

        rendering::Slice slice() const noexcept
        {
            if (not enabled_) return {};
            const auto extent = maximum_[axis_] - minimum_[axis_];
            const auto center = minimum_[axis_] + center_ * extent;
            const auto half_width = .5f * width_ * extent;
            return {axis_, center - half_width, center + half_width};
        }

        void show(float& size, float default_size)
        {
            const auto labels = label_width();
            labeled_input("Size / nm", labels);
            snap_slider_float("##size", size, .05f * spacing_, 2.f * spacing_, default_size);

            constexpr char const* axes[]{"X", "Y", "Z"};
            const auto start = GetCursorPosX();
            const auto available = GetContentRegionAvail().x;
            const auto width = axis_width();
            Checkbox("Slice", &enabled_);
            if (available >= control_width("Slice") + GetStyle().ItemSpacing.x + width)
                SameLine(start + available - width);
            SetNextItemWidth(width);
            Combo("##slice_axis", &axis_, axes, 3);
            if (IsItemHovered()) SetTooltip("Slice axis");

            if (enabled_)
            {
                labeled_input("Center", labels);
                snap_slider_float("##slice_center", center_, 0.f, 1.f, .5f, "%.2f");
                labeled_input("Width", labels);
                snap_slider_float("##slice_width", width_, .001f, 1.f, .1f);
            }
        }

    private:
        Vector3 minimum_{}, maximum_{};
        float spacing_{};
        bool enabled_{};
        int axis_{2};
        float center_{.5f}, width_{.1f};
    };
}
