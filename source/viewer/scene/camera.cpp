#include "pch.h"

#include "viewer/core.h"

#include "camera.h"

namespace Magnum
{
    namespace
    {
        /* Project a point in NDC onto the arcball sphere */
        Quaternion ndc_to_arc_ball(const Vector2& p)
        {
            const Float dist = Math::dot(p, p);

            /* Point is on sphere */
            if (dist <= 1.0f)
                return { { p.x(), p.y(), Math::sqrt(1.0f - dist) }, 0.0f };

            /* Point is outside sphere */
            else
            {
                const Vector2 proj = p.normalized();
                return { { proj.x(), proj.y(), 0.0f }, 0.0f };
            }
        }
    }

    ArcBall::ArcBall(
        const Vector3& eye,
        const Vector3& view_center,
        const Vector3& up_dir,
        Deg fov,
        Float near_plane,
        Float far_plane,
        const Vector2i& window_size)
        : fov_{ fov },
          near_plane_{ near_plane },
          far_plane_{ far_plane },
          window_size_{ window_size }
    {
        set_view_parameters(eye, view_center, up_dir);

        current_position_ = target_position_;
        current_zooming_ = target_zooming_;
        current_q_rotation_ = target_q_rotation_;
    }

    void
    ArcBall::set_view_parameters(const Vector3& eye, const Vector3& view_center, const Vector3& up_dir)
    {
        const Vector3 dir = view_center - eye;
        Vector3 z_axis = dir.normalized();
        Vector3 x_axis = (Math::cross(z_axis, up_dir.normalized())).normalized();
        Vector3 y_axis = (Math::cross(x_axis, z_axis)).normalized();
        x_axis = (Math::cross(z_axis, y_axis)).normalized();

        target_position_ = -view_center;
        target_zooming_ = -dir.length();
        target_q_rotation_ =
            Quaternion::fromMatrix(Matrix3x3{ x_axis, y_axis, -z_axis }.transposed()).normalized();

        position_t0_ = target_position_;
        zooming_t0_ = target_zooming_;
        q_rotation_t0_ = target_q_rotation_;

        update_internal_transformations();
    }

    void ArcBall::reset()
    {
        target_position_ = position_t0_;
        target_zooming_ = zooming_t0_;
        target_q_rotation_ = q_rotation_t0_;
    }

    void ArcBall::set_lagging(const Float lagging)
    {
        CORRADE_INTERNAL_ASSERT(lagging >= 0.0f && lagging < 1.0f);
        lagging_ = lagging;
    }

    void ArcBall::init_transformation(const Vector2& mouse_pos)
    {
        prev_mouse_pos_ndc_ = screen_coord_to_ndc(mouse_pos);
    }

    void ArcBall::rotate(const Vector2& mouse_pos)
    {
        const Vector2 mouse_pos_ndc = screen_coord_to_ndc(mouse_pos);
        const Quaternion current_q_rotation = ndc_to_arc_ball(mouse_pos_ndc);
        const Quaternion prev_q_rotation = ndc_to_arc_ball(prev_mouse_pos_ndc_);
        prev_mouse_pos_ndc_ = mouse_pos_ndc;
        target_q_rotation_ = (current_q_rotation * prev_q_rotation * target_q_rotation_).normalized();
    }

    void ArcBall::translate(const Vector2& mouse_pos)
    {
        const Vector2 mouse_pos_ndc = screen_coord_to_ndc(mouse_pos);
        const Vector2 translation_ndc = mouse_pos_ndc - prev_mouse_pos_ndc_;
        prev_mouse_pos_ndc_ = mouse_pos_ndc;
        translate_delta(translation_ndc);
    }

    void ArcBall::translate_delta(const Vector2& translation_ndc)
    {
        /* Half size of the screen viewport at the view center and perpendicular
            with the viewDir */
        const Float hh = Math::abs(target_zooming_) * Math::tan(fov_ * 0.5f);
        const Float hw = hh * Vector2{ window_size_ }.aspectRatio();

        target_position_ += inverse_view_.transformVector(
            { translation_ndc.x() * hw, translation_ndc.y() * hh, 0.0f });
    }

    void ArcBall::zoom(const Float factor)
    {
        if (factor <= 0.0f)
            return;
        target_zooming_ *= factor;
    }

    bool ArcBall::update_transformation()
    {
        const Vector3 diff_view_center = target_position_ - current_position_;
        const Quaternion diff_rotation = target_q_rotation_ - current_q_rotation_;
        const Float diff_zooming = target_zooming_ - current_zooming_;

        const Float d_view_center = Math::dot(diff_view_center, diff_view_center);
        const Float d_rotation = Math::dot(diff_rotation, diff_rotation);
        const Float d_zooming = diff_zooming * diff_zooming;

        /* Nothing change */
        if (d_view_center < 1.0e-10f && d_rotation < 1.0e-10f && d_zooming < 1.0e-10f)
        {
            return false;
        }

        /* Nearly done: just jump directly to the target */
        if (d_view_center < 1.0e-6f && d_rotation < 1.0e-6f && d_zooming < 1.0e-6f)
        {
            current_position_ = target_position_;
            current_q_rotation_ = target_q_rotation_;
            current_zooming_ = target_zooming_;

            /* Interpolate between the current transformation and the target
                transformation */
        }
        else
        {
            const Float t = 1 - lagging_;
            current_position_ = Math::lerp(current_position_, target_position_, t);
            current_zooming_ = Math::lerp(current_zooming_, target_zooming_, t);
            current_q_rotation_ = Math::slerpShortestPath(current_q_rotation_, target_q_rotation_, t);
        }

        update_internal_transformations();
        return true;
    }

    void ArcBall::update_internal_transformations()
    {
        view_ = DualQuaternion::translation(Vector3::z_axis(current_zooming_)) *
                DualQuaternion{ current_q_rotation_ } * DualQuaternion::translation(current_position_);
        inverse_view_ = view_.inverted();
    }

    Vector2 ArcBall::screen_coord_to_ndc(const Vector2& mouse_pos) const
    {
        return { mouse_pos.x() * 2.0f / window_size_.x() - 1.0f,
            1.0f - 2.0f * mouse_pos.y() / window_size_.y() };
    }
}