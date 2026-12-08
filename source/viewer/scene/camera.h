#pragma once
#include "viewer/core.h"

namespace Magnum
{
    /* Implementation of Ken Shoemake's arcball camera with smooth navigation
        feature: https://www.talisman.org/~erlkonig/misc/shoemake92-arcball.pdf */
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

        /* Set the camera view parameters: eye position, view center, up
            direction */
        void set_view_parameters(const Vector3& eye, const Vector3& view_center, const Vector3& up_dir);

        /* Reset the camera to its neighbors position, view center, and up dir */
        void reset();

        /* Update screen size after the window has been resized */
        void reshape(const Vector2i& window_size) { window_size_ = window_size; }

        /* Update any unfinished transformation due to lagging, return true if
            the camera matrices have changed */
        bool update_transformation();

        /* Get/set the amount of lagging such that the camera will (slowly)
            smoothly navigate. Lagging must be in [0, 1) */
        Float lagging() const { return lagging_; }
        void set_lagging(Float lagging);

        /* Initialize the first (screen) mouse position for camera
            transformation. This should be called in mouse pressed event. */
        void init_transformation(const Vector2& mouse_pos);

        /* Rotate the camera from the previous (screen) mouse position to the
            current (screen) position */
        void rotate(const Vector2& mouse_pos);

        /* Translate the camera from the previous (screen) mouse position to
            the current (screen) mouse position */
        void translate(const Vector2& mouse_pos);

        /* Translate the camera by the delta amount of (NDC) mouse position.
            Note that NDC position must be in [-1, -1] to [1, 1]. */
        void translate_delta(const Vector2& translation_ndc);

        /* Zoom the camera (positive delta = zoom in, negative = zoom out) */
        void zoom(Float delta);

        /* Field of view */
        Deg fov() const { return fov_; }

        /* Get the camera's view transformation as a qual quaternion */
        const DualQuaternion& view() const { return view_; }

        /* Get the camera's view transformation as a matrix */
        Matrix4 view_matrix() const { return view_.toMatrix(); }

        /* Get the camera's inverse view matrix (which also produces
            transformation of the camera) */
        Matrix4 inverse_view_matrix() const { return inverse_view_.toMatrix(); }

        /* Get the camera's transformation as a dual quaternion */
        const DualQuaternion& transformation() const { return inverse_view_; }

        /* Get the camera's transformation matrix */
        Matrix4 transformation_matrix() const { return inverse_view_.toMatrix(); }

        /* Return the distance from the camera position to the center view */
        Float view_distance() const { return Math::abs(target_zooming_); }

        auto field_of_view() const { return fov_; }
        auto near_plane() const { return near_plane_; }
        auto far_plane() const { return far_plane_; }

    protected:
        /* Update the camera transformations */
        void update_internal_transformations();

        /* Transform from screen coordinate to NDC - normalized device
            coordinate. The top-left of the screen corresponds to [-1, 1] NDC,
            and the bottom right is [1, -1] NDC. */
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

/* Arcball camera implementation integrated into the SceneGraph */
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
        /* Create a camera object of a concrete type */
        auto* camera_object = new Object<MatrixTransformation3D>{ &scene_ };
        (*(camera_ = new Camera3D{ *camera_object }))
            .setAspectRatioPolicy(Magnum::SceneGraph::AspectRatioPolicy::Extend)
            .setProjectionMatrix(Matrix4::perspectiveProjection(fov, 1.0f, near_plane, far_plane))
            .setViewport(viewport_size);

        /* Save the abstract transformation interface and initialize the
            camera position through that */
        (*(camera_object_ = camera_object))
            .rotate(transformation().rotation())
            .translate(transformation().translation());
    }

    /* Update screen and viewport size after the window has been resized */
    void reshape(const Vector2i& window_size, const Vector2i& viewport_size)
    {
        window_size_ = window_size;
        camera_->setViewport(viewport_size);
    }

    /* Update the SceneGraph camera if arcball has been changed */
    bool update()
    {
        /* call the internal update */
        if (!update_transformation())
            return false;

        (*camera_object_)
            .resetTransformation()
            .rotate(transformation().rotation())
            .translate(transformation().translation());

        return true;
    }

    /* Draw objects using the internal scenegraph camera */
    void draw() { camera_->draw(drawables_); }

    /* Accessor to the raw camera object */
    Camera3D& camera() const { return *camera_; }

    DrawableGroup3D& drawables() { return drawables_; }
    Scene<MatrixTransformation3D>& scene() { return scene_; }

private:
    DrawableGroup3D drawables_{};
    Scene<MatrixTransformation3D> scene_;
    AbstractTranslationRotation3D* camera_object_{};
    Camera3D* camera_{};
};
