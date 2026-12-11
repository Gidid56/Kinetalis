#pragma once
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"
#include "lattice/types.h"
#include <algorithm>
#include <cassert>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace microstate::atomic::measurements
{
template <microstate::IsAtomicMicrostate C>
class CompositionProfile
{
public:
    using Element = chemistry::Element;
    using Position = physics::quantity::Position;
    struct Layer
    {
        Position position{};
        std::size_t site_count{};
        enums::array<Element, std::size_t> populations{};

        std::size_t count(Element element) const { return populations[element]; }
        double fraction(Element element) const
        {
            return static_cast<double>(count(element)) / site_count;
        }
    };

    explicit CompositionProfile(math::Axis axis = math::Axis::z) : axis_{axis}
    {
        if (axis != math::Axis::x and axis != math::Axis::y and axis != math::Axis::z)
            throw std::invalid_argument{ "Composition profile requires a Cartesian axis." };
    }

    void set_elements(std::vector<Element> elements) { elements_ = std::move(elements); }
    auto const& elements() const noexcept { return elements_; }
    auto const& layers() const noexcept { return layers_; }
    bool uses_direct_indexing() const noexcept { return direct_; }
    math::Axis axis() const noexcept { return axis_; }

    void initialize(C const& crystal)
    {
        layers_.clear();
        origin_ = {};
        inverse_spacing_ = {};
        direct_ = false;

        const auto& shape{ crystal.geometry().shape() };
        const auto scale{ shape.parameters().max() + physics::abs(
            shape.center()[axis_] - Position{}) };
        const lattice::Distance tolerance{ scale * physics::Ratio{ 4 * math::default_relative_tolerance<double>() } };
        std::set<Position> positions;
        for (auto const& site : crystal.sites())
        {
            const auto z{ site.position()[axis_] };
            z.validate();
            const auto upper{ positions.lower_bound(z) };
            if (upper != positions.end() and physics::abs(*upper - z) <= tolerance)
                continue;
            if (upper != positions.begin() and physics::abs(*std::prev(upper) - z) <= tolerance)
                continue;
            positions.emplace_hint(upper, z);
        }

        if (positions.empty())
            return;

        layers_.reserve(positions.size());
        for (auto z : positions)
            layers_.push_back({ z });

        origin_ = *positions.begin();
        direct_ = layers_.size() == 1;
        if (layers_.size() > 1)
        {
            const auto spacing{ (*positions.rbegin() - origin_) / (layers_.size() - 1) };
            if (spacing > 4u * tolerance)
            {
                direct_ = true;
                for (std::size_t i{}; i < layers_.size(); ++i)
                    if (physics::abs(layers_[i].position - (origin_ + i * spacing)) > tolerance)
                    {
                        direct_ = false;
                        break;
                    }
                if (direct_)
                    inverse_spacing_ = 1 / spacing;
            }
        }

        // Assign against the final plane positions, not the order of discovery.
        enums::array<Element, bool> encountered{};
        for (auto const& site : crystal.sites())
        {
            auto& layer{ layers_[layer_index(site.position()[axis_])] };
            ++layer.site_count;
            ++layer.populations[site.element()];
            encountered[site.element()] = true;
        }
        if (elements_.empty())
            for (auto element : magic_enum::enum_values<Element>())
                if (element != Element::none and encountered[element])
                    elements_.push_back(element);
    }

    void remove(C const& crystal, std::span<lattice::Index const> sites)
    {
        for (auto index : sites)
        {
            auto site{ crystal.site(index) };
            auto& count{ layers_[layer_index(site.position()[axis_])].populations[site.element()] };
            assert(count > 0);
            --count;
        }
    }

    void add(C const& crystal, std::span<lattice::Index const> sites)
    {
        for (auto index : sites)
        {
            auto site{ crystal.site(index) };
            ++layers_[layer_index(site.position()[axis_])].populations[site.element()];
        }
    }

private:
    std::size_t layer_index(Position coordinate) const
    {
        assert(not layers_.empty());
        if (direct_)
        {
            if (layers_.size() == 1)
                return 0;
            const auto index{ static_cast<std::size_t>(
                ((coordinate - origin_) * inverse_spacing_ + 0.5).value()) };
            assert(index < layers_.size());
            return index;
        }

        auto const upper{ std::lower_bound(layers_.begin(), layers_.end(), coordinate,
            [](Layer const& layer, Position z) { return layer.position < z; }) };
        if (upper == layers_.begin())
            return 0;
        if (upper == layers_.end())
            return layers_.size() - 1;
        const auto lower{ std::prev(upper) };
        const auto closest{ coordinate - lower->position <= upper->position - coordinate
            ? lower : upper };
        return static_cast<std::size_t>(closest - layers_.begin());
    }

    std::vector<Element> elements_;
    math::Axis axis_;
    std::vector<Layer> layers_;
    Position origin_{};
    physics::Quantity<physics::dimension::Wavenumber> inverse_spacing_{};
    bool direct_{};
};
}
