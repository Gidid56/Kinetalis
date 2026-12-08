#include "pch.h"

#include "viewer/core.h"

#include "atoms.h"

#include "lattice/geometry.h"
#include "dealloying/process.h"
#include "dealloying/kinetics/gtc/geometry.h"
#include "viewer/bridge.h"

using namespace viewer;

using namespace viewer::scene;
using namespace Magnum::GL;

Atoms::Atoms(Geometry const& lattice, Bridge& bridge)
    : lattice_{ lattice },
      visual_bridge_{ bridge },
      points_mesh_{ MeshPrimitive::Points }
{
    points_mesh_.addVertexBuffer(
        points_buffer_,
        0,
        GenericGL3D::Position{},
        Attribute<1, Magnum::Float>{},
        GenericGL3D::Color4{},
        Attribute<3, Magnum::Int>{});

    points_.reserve(std::size(lattice.sites()));

    for (auto& site : lattice.sites())
        points_.emplace_back(site);
    update_all();

    points_buffer_.setData(points_, BufferUsage::StreamDraw);
    points_mesh_.setCount((Magnum::Int)points_.size());

    shaders_.set_ambient_color(Color3{ 0.15f })
        .set_specular_color(Color3{ 0.15f })
        .set_light_intensity(0.75f)
        .set_shininess(10.0f);
}

void Atoms::draw(Camera3D& camera, bool index)
{
    const auto task{ visual_bridge_.task() };

    if (task != task_)
    {
        task_ = task;

        if (task_ == Task::pause)
        {
            holograms_dirty_ = true;
        }
        else
        {
            clear_holograms();
            holograms_dirty_ = false;
        }
    }

    if (task_ == Task::pause and holograms_dirty_)
        rebuild_holograms();

    if (points_dirty_)
    {
        points_buffer_.setData(points_, BufferUsage::StreamDraw);
        points_mesh_.setCount(static_cast<Magnum::Int>(points_.size()));
        points_dirty_ = false;
    }

    shaders_.set_transformation_matrix(camera.cameraMatrix())
        .set_projection_matrix(camera.projectionMatrix())
        .set_scale(
            camera.viewport().y() * camera.projectionMatrix()[1][1] * (multi_sampling_ ? 2 : 1))
        .set_show_id(index)
        .draw(points_mesh_);
}

void Atoms::set(ViewMode view_mode)
{
    std::swap(view_mode_, view_mode);

    if (view_mode_ != view_mode)
        update_all();
}

void Atoms::set_show_bulk(bool show_bulk)
{
    std::swap(show_bulk_, show_bulk);

    if (show_bulk_ != show_bulk)
        update_all();
}

void Atoms::update_all()
{
    for (lattice::Index index{}; index < lattice_.sites().size(); ++index)
    {
        update_point(index, visual_bridge_.state(index));
    }
    points_dirty_ = true;
}

void Atoms::update_point(lattice::Index index, SiteState const& site)
{
    const auto highlight_changed{ synchronize_highlight(index, site.highlighted) };

    auto& point{ points_.at(index) };

    if (not show_bulk_ and site.is_bulk())
        point.set_radius({});
    else
        point.set_radius(chemistry::Atom{ site.element }.display_radius());

    point.set_color(index, site, view_mode_, site.highlighted);

    if (highlight_changed and task_ == Task::pause)
        holograms_dirty_ = true;

    points_dirty_ = true;
}

bool Atoms::synchronize_highlight(lattice::Index index, bool highlighted)
{
    auto iterator{ std::ranges::find(highlighted_sites_, index) };

    if (highlighted)
    {
        if (iterator != highlighted_sites_.end())
            return false;

        highlighted_sites_.emplace_back(index);
        return true;
    }

    if (iterator == highlighted_sites_.end())
        return false;

    highlighted_sites_.erase(iterator);
    return true;
}

void Atoms::reset_highlights()
{
    const auto highlighted{ highlighted_sites_ };

    for (auto index : highlighted)
        visual_bridge_.set_highlighted(index, false);

    points_.resize(lattice_.sites().size());
    points_mesh_.setCount((Magnum::Int)points_.size());
    holograms_dirty_ = false;
}

void Atoms::clear_holograms()
{
    const auto site_count{ lattice_.sites().size() };

    if (points_.size() == site_count)
        return;

    points_.resize(site_count);
    points_dirty_ = true;
}

void Atoms::rebuild_holograms()
{
    assert(task_ == Task::pause);

    clear_holograms();
    holograms_dirty_ = false;

    // Temporary study-specific hologram filter until event models expose
    // their own candidate visualization interfaces.
    auto const& crystal{ visual_bridge_.displayed_configuration() };
    studies::dealloying::process::Diffusion diffusion{};

    auto for_each_diffusion_cluster = [&](auto&& function) {
        for (auto source_index : highlighted_sites_)
        {
            auto source{ crystal.site(source_index) };
            if (not diffusion.is_candidate(source))
                continue;

            for (auto destination : lattice_.neighbors(source_index))
            {
                std::array<lattice::Index, 2> const cluster{ source_index, destination };
                const kmc::event::Location location{ cluster[0], cluster[1] };

                if (diffusion.is_candidate(location, crystal) and not diffusion.is_rejected(location, crystal))
                    std::invoke(function, cluster);
            }
        }
    };

    // Transition-state holograms first.
    for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
        for (auto const& position : studies::dealloying::kinetics::gtc::candidate_positions(cluster, crystal))
            points_.emplace_back(position, scene::Point::State::transition);
    });

    // Final-site holograms follow.
    for_each_diffusion_cluster([&](std::array<lattice::Index, 2> const& cluster) {
        const auto position{ lattice_.position(cluster[0]) +
            lattice_.displacement(cluster[0], cluster[1]) };
        points_.emplace_back(position, scene::Point::State::final);
    });

    points_dirty_ = true;
}
