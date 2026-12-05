#pragma once
#include "types.h"
// A lattice site stores its occupancy, local coordination and cached simulation flags.
// Neighbor indices refer to the owning lattice's contiguous neighbor list.

class lattice::Site
{
public:
    enum class Flags : std::uint8_t
    {
        none,
        pristine = 1 << 0,
        source_eligible = 1 << 1,
        site_update_queued = 1 << 2,
        block_update_queued = 1 << 3,
    };

    MAGIC_ENUM_DEFINE_FRIEND_BITWISE_OPERATORS(Flags);

    explicit Site(Position const& position, chemistry::Element element, Index index)
        : position_{ position },
          site_index_{ index },
          element_{ element }
    { }
    explicit Site(Site& basis, Position const& translation)
        : position_{ basis.position_ + translation },
          site_index_{ basis.site_index_ },
          element_{ basis.element_ }
    { }

    void set_element(Lattice&, chemistry::Element);
    void set_index(Index index) { site_index_ = index; }
    void set_position(Position const& position) { position_ = position; }

    template <Flags flag>
    void set(bool enabled)
    {
        if (enabled)
            flags_ |= flag;
        else
            flags_ &= ~flag;
    }
    void set_pristine(bool enabled) { set<Flags::pristine>(enabled); }
    void set_source_eligible(bool enabled) { set<Flags::source_eligible>(enabled); }
    void set_site_update_queued(bool enabled) { set<Flags::site_update_queued>(enabled); }
    void set_block_update_queued(bool enabled) { set<Flags::block_update_queued>(enabled); }
    void set_layer(Layer layer) { layer_.set(layer); }

    void insert(Site*, Index);

    void update_neighbors(Lattice&, std::int_fast8_t);

    physics::quantity::Displacement layer_position(math::Axis) const;

    bool is_occupied() const { return element_ != chemistry::Element::none; }
    bool is_vacant() const { return element_ == chemistry::Element::none; }
    bool is_surface() const { return coordination_ != max_neighbors_; }
    bool is_bulk() const { return coordination_ == max_neighbors_; }

    template <Flags flag>
    bool is() const
    {
        return bool(flags_ & flag);
    }
    bool is_pristine() const { return is<Flags::pristine>(); }
    bool is_source_eligible() const { return is<Flags::source_eligible>(); }
    bool is_site_update_queued() const { return is<Flags::site_update_queued>(); }
    bool is_block_update_queued() const { return is<Flags::block_update_queued>(); }

    chemistry::Element element() const { return element_; }
    Coordination coordination(chemistry::Element) const;
    Coordination coordination() const { return coordination_; }
    auto max_neighbors() const { return max_neighbors_; }
    auto vacant_neighbors() const { return max_neighbors_ - coordination_; }
    //auto diffusionVector() const { return original_ - position_; }

    auto& element_neighbors() const { return *element_neighbors_; }
    auto flags() const { return flags_; }
    auto index() const { return site_index_; }
    auto neighbor_index() const { return neighbor_index_; }
    auto& position() const { return position_; }
    Layer layer() const { return layer_.get(); }
    //auto& original() const { return original_; }

private:
    chemistry::Element element_{};
    Coordination coordination_{}, max_neighbors_{};
    [[no_unique_address]] ElementNeighbors element_neighbors_{};
    Flags flags_{};
    [[no_unique_address]] utility::Storage<Layer, use_layers> layer_{};

    Index site_index_{}, neighbor_index_{};

    Position position_{};
    //Position original_{};
};
