#pragma once
#include "viewer/core.h"

namespace Magnum
{
    // Ken Shoemake's arcball: https://www.talisman.org/~erlkonig/misc/shoemake92-arcball.pdf
    class ArcBall
    {
    public:
        ArcBall(
            const Vector3& camera_position,
            const Vector3& view_center,
            const Vector3& up_dir,
            Deg fov,
            Float near_plane,
            Float far_plane,
            const Vector2i& window_size);

        void set_view_parameters(const Vector3& eye, const Vector3& view_center, const Vector3& up_dir);

        void reset();

        void reshape(const Vector2i& window_size) { window_size_ = window_size; }

        // Returns true if the camera matrices changed.
        bool update_transformation();

        // Lagging must be in [0, 1).
        Float lagging() const { return lagging_; }
        void set_lagging(Float lagging);

        // Call on mouse press before rotating or translating.
        void init_transformation(const Vector2& mouse_pos);

        void rotate(const Vector2& mouse_pos);

        void translate(const Vector2& mouse_pos);

        // Translation in normalized device coordinates, in [-1, 1].
        void translate_delta(const Vector2& translation_ndc);

        // Positive delta zooms in.
        void zoom(Float delta);

        Deg fov() const { return fov_; }

        const DualQuaternion& view() const { return view_; }

        Matrix4 view_matrix() const { return view_.toMatrix(); }

        Matrix4 inverse_view_matrix() const { return inverse_view_.toMatrix(); }

        const DualQuaternion& transformation() const { return inverse_view_; }

        Matrix4 transformation_matrix() const { return inverse_view_.toMatrix(); }

        Float view_distance() const { return Math::abs(target_zooming_); }

        auto field_of_view() const { return fov_; }
        auto near_plane() const { return near_plane_; }
        auto far_plane() const { return far_plane_; }

    protected:
        void update_internal_transformations();

        // Maps screen top-left to (-1, 1) and bottom-right to (1, -1).
        Vector2 screen_coord_to_ndc(const Vector2& mouse_pos) const;

        Deg fov_;
        Vector2i window_size_;

        Vector2 prev_mouse_pos_ndc_;
        Float lagging_{};
        Float near_plane_, far_plane_;

        Vector3 target_position_, current_position_, position_t0_;
        Quaternion target_q_rotation_, current_q_rotation_, q_rotation_t0_;
        Float target_zooming_, current_zooming_, zooming_t0_;
        DualQuaternion view_, inverse_view_;
    };
}

class viewer::camera::ArcBall : public Magnum::ArcBall
{
public:
    explicit ArcBall(
        const Vector3& camera_position,
        const Vector3& view_center,
        const Vector3& up_dir,
        Magnum::Deg fov,
        Magnum::Float near_plane,
        Magnum::Float far_plane,
        const Vector2i& window_size,
        const Vector2i& viewport_size)
        : Magnum::ArcBall{ camera_position, view_center, up_dir, fov, near_plane, far_plane, window_size }
    {
        auto* camera_object = new Object<MatrixTransformation3D>{ &scene_ };
        (*(camera_ = new Camera3D{ *camera_object }))
            .setAspectRatioPolicy(Magnum::SceneGraph::AspectRatioPolicy::Extend)
            .setProjectionMatrix(Matrix4::perspectiveProjection(fov, 1.0f, near_plane, far_plane))
            .setViewport(viewport_size);

        (*(camera_object_ = camera_object))
            .rotate(transformation().rotation())
            .translate(transformation().translation());
    }

    void reshape(const Vector2i& window_size, const Vector2i& viewport_size)
    {
        window_size_ = window_size;
        camera_->setViewport(viewport_size);
    }

    bool update()
    {
        if (!update_transformation())
            return false;

        (*camera_object_)
            .resetTransformation()
            .rotate(transformation().rotation())
            .translate(transformation().translation());

        return true;
    }

    void draw() { camera_->draw(drawables_); }

    Camera3D& camera() const { return *camera_; }

    DrawableGroup3D& drawables() { return drawables_; }
    Scene<MatrixTransformation3D>& scene() { return scene_; }

private:
    DrawableGroup3D drawables_{};
    Scene<MatrixTransformation3D> scene_;
    AbstractTranslationRotation3D* camera_object_{};
    Camera3D* camera_{};
};
