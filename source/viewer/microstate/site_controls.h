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
            if (not std::isfinite(spacing_) or spacing_ <= 0.f)
                spacing_ = .3f;
            if (geometry.size())
                minimum_ = maximum_ = to_magnum(geometry.position(0));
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

        bool supports_slicing() const noexcept
        {
            const auto extent{ maximum_ - minimum_ };
            return std::min({ extent.x(), extent.y(), extent.z() }) >= .5f * spacing_;
        }

        static float label_width()
        {
            return std::max({CalcTextSize("Color").x,
#ifndef NDEBUG
                CalcTextSize("Size / nm").x,
#endif
                CalcTextSize("Center").x, CalcTextSize("Width").x});
        }

        static float axis_width()
        {
            return CalcTextSize("Z").x + GetFrameHeight() + 2 * GetStyle().FramePadding.x;
        }

        rendering::Slice slice() const noexcept
        {
            if (not enabled_ or not supports_slicing())
                return {};
            const auto extent = maximum_[axis_] - minimum_[axis_];
            const auto center = minimum_[axis_] + center_ * extent;
            const auto half_width = .5f * width_ * extent;
            return { axis_, center - half_width, center + half_width };
        }

        void show(float& size, float default_size)
        {
            const auto labels = label_width();
#ifndef NDEBUG
            labeled_input("Size / nm", labels);
            snap_slider_float("##size", size, .05f * spacing_, 2.f * spacing_, default_size);
#else
            size = default_size;
#endif

            if (not supports_slicing())
                return;

            constexpr char const* axes[]{"X", "Y", "Z"};
            const auto available = GetContentRegionAvail().x;
            Checkbox("Slice", &enabled_);
            if (enabled_)
            {
                const auto& style = GetStyle();
                const auto width = axis_width() + style.FramePadding.x;
                const auto label = CalcTextSize("Axis").x;
                const auto required = control_width("Slice") + 2 * style.ItemSpacing.x
                    + label + width;
                if (available >= required)
                    SameLine();
                AlignTextToFramePadding();
                TextUnformatted("Axis");
                SameLine();
                SetNextItemWidth(std::min(width, std::max(1.f, GetContentRegionAvail().x)));
                Combo("##slice_axis", &axis_, axes, 3);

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
        int axis_{ 2 };
        float center_{ .5f }, width_{ .1f };
    };
}
