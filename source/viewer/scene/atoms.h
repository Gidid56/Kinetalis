#pragma once
#include "viewer/state.h"
#include "viewer/core.h"
#include "point.h"
#include "shaders.h"
#include "viewer/extension.h"

class viewer::scene::Atoms
{
public:
    explicit Atoms(Geometry const&, Bridge&, Extension const* = nullptr);

    void draw(Camera3D&, bool index = false);

    void set(ViewMode view_mode);
    void set_show_bulk(bool show_bulk);

    void update_all();
    void update_point(lattice::Index, SiteState const&);

    bool synchronize_highlight(lattice::Index index, bool highlighted);

    void reset_highlights();
    void clear_holograms();
    void rebuild_holograms();

    void mark_dirty() noexcept { points_dirty_ = true; }

    Geometry const& lattice() const noexcept { return lattice_; }
    auto view_mode() const { return view_mode_; }
    auto multi_sampling() const { return multi_sampling_; }
    auto show_bulk() const { return show_bulk_; }
    auto& show_bulk() { return show_bulk_; }
    auto& points() { return points_; }

private:
    Task task_{ Task::pause };
    ViewMode view_mode_{ ViewMode::coordination };
    bool show_bulk_{ false }, multi_sampling_{ false };
    bool points_dirty_{ true }, holograms_dirty_{ true };

    Geometry const& lattice_;
    Bridge& visual_bridge_;
    Extension const* extension_{};

    std::vector<scene::Point> points_;
    std::vector<lattice::Index> highlighted_sites_;

    atoms::Shaders shaders_;
    Mesh points_mesh_;
    Buffer points_buffer_;
};
