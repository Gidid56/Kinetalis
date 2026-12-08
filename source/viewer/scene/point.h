#pragma once
#include "viewer/state.h"
#include "viewer/core.h"
#include "../state.h"

class viewer::scene::Point
{
public:
    Point() = default;

    enum class State
    {
        initial,
        transition,
        final
    };

    explicit Point(lattice::Site const&);
    explicit Point(lattice::Position const&, State);

    void set_position(lattice::Position const& position) { position_ = to_magnum(position); }
    void set_radius(chemistry::atom::Radius radius)
    {
        using namespace physics::unit::literals;

        radius_ = static_cast<Magnum::Float>((radius / 1_nm).value());
    }
    void set_color(lattice::Index, SiteState const&, ViewMode, bool highlighted);

private:
    Magnum::Vector3 position_{};
    Magnum::Float radius_{};
    Magnum::Color4 color_{};
    Magnum::Int index_{ -1 };
};
