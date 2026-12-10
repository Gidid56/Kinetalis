#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <algorithm>
#include "writer.h"
#include "kmc/simulation.h"
#include "microstate/atomic/atomic.h"
#include "utility/enums.h"
#include "kmc/event.h"
#include "lattice/types.h"
#include <array>
#include <vector>

template <microstate::IsAtomicMicrostate C>
class output::CompositionProfile : public output::Writer
{
public:
    using MicrostateType = C;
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

    explicit CompositionProfile(std::filesystem::path const& root = {},
        math::Axis axis = math::Axis::z, std::vector<Element> selected_elements = {});

    auto const& layers() const noexcept { return layers_; }
    bool uses_direct_indexing() const noexcept { return direct_; }

    Subscription subscriptions() const override
    {
        return Writer::subscriptions() | Subscription::selected | Subscription::processed;
    }

    void capture_init(kmc::Simulation const&) override;
    void observe_selected(kmc::event::Record const&) override;
    void observe_processed(kmc::event::Record const&) override;

private:
    std::string_view name() const override { return "composition_profile"; }
    std::string settings() const override;
    void write_init(kmc::Simulation const&) override;
    void write_snapshot(kmc::Simulation const&) override;

    std::size_t layer_index(Position coordinate) const;

    struct Pending
    {
        std::size_t layer{};
        Element element{};
    };

    C const* crystal_{};
    std::vector<Element> elements_;
    math::Axis axis_;
    std::vector<Layer> layers_;
    Position origin_{};
    physics::Quantity<physics::dimension::Wavenumber> inverse_spacing_{};
    bool direct_{};
    std::array<Pending, kmc::event::Location::capacity> pending_{};
    std::size_t pending_count_{};
};

#include <cassert>
#include <set>
#include "utility/file.h"

namespace output
{
    using enum utility::file::Type;
    template <microstate::IsAtomicMicrostate C>
    CompositionProfile<C>::CompositionProfile(std::filesystem::path const& root, math::Axis axis, std::vector<Element> selected_elements)
        : Writer{ root }, elements_{ std::move(selected_elements) }, axis_{ axis }
    {
        if (axis != math::Axis::x and axis != math::Axis::y and axis != math::Axis::z)
            throw std::invalid_argument{ "Composition profile requires a Cartesian axis." };
    }

    template <microstate::IsAtomicMicrostate C>
    void CompositionProfile<C>::capture_init(kmc::Simulation const& simulation)
    {
        crystal_ = &kmc::microstate_of<C>(simulation);
        layers_.clear();
        pending_count_ = 0;
        origin_ = {};
        inverse_spacing_ = {};
        direct_ = false;

        const auto& shape{ crystal_->geometry().shape() };
        const auto scale{ shape.parameters().max() + physics::abs(
            shape.center()[axis_] - Position{}) };
        const lattice::Distance tolerance{ scale * physics::Ratio{ 4 * math::default_relative_tolerance<double>() } };
        std::set<Position> positions;
        for (auto const& site : crystal_->sites())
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
        for (auto const& site : crystal_->sites())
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

    template <microstate::IsAtomicMicrostate C>
    std::size_t CompositionProfile<C>::layer_index(Position coordinate) const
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

    template <microstate::IsAtomicMicrostate C>
    void CompositionProfile<C>::observe_selected(kmc::event::Record const& record)
    {
        pending_count_ = 0;
        if (record.outcome != kmc::event::Outcome::accepted)
            return;

        for (auto index : record.sites())
        {
            auto site{ crystal_->site(index) };
            pending_[pending_count_++] = { layer_index(site.position()[axis_]), site.element() };
        }
    }

    template <microstate::IsAtomicMicrostate C>
    void CompositionProfile<C>::observe_processed(kmc::event::Record const& record)
    {
        if (record.outcome != kmc::event::Outcome::accepted)
            return;

        for (std::size_t i{}; i < pending_count_; ++i)
        {
            auto const element{ crystal_->element(record.sites()[i]) };
            auto const before{ pending_[i] };
            if (element == before.element)
                continue;
            auto& populations{ layers_[before.layer].populations };
            auto& previous{ populations[before.element] };
            assert(previous > 0);
            --previous;
            ++populations[element];
        }
        pending_count_ = 0;
    }

    template <microstate::IsAtomicMicrostate C>
    std::string CompositionProfile<C>::settings() const
    {
        return std::format("axis = {}\n", magic_enum::enum_flags_name(axis_));
    }

    template <microstate::IsAtomicMicrostate C>
    void CompositionProfile<C>::write_init(kmc::Simulation const&)
    {
        std::string header{ "key:step,key:layer,z/nm,time/s,vacancy_fraction" };
        for (auto element : elements_)
            std::format_to(std::back_inserter(header), ",{}_fraction", element);
        utility::file::write<csv>(writer_path(), header += '\n');
    }

    template <microstate::IsAtomicMicrostate C>
    void CompositionProfile<C>::write_snapshot(kmc::Simulation const& simulation)
    {
        std::string rows;
        for (std::size_t i{}; i < layers_.size(); ++i)
        {
            auto const& layer{ layers_[i] };
            std::format_to(std::back_inserter(rows), "{},{},{:v:nm},{:v:},{}",
                simulation.step(), i, layer.position, simulation.time(), layer.fraction(Element::none));
            for (auto element : elements_)
                std::format_to(std::back_inserter(rows), ",{}", layer.fraction(element));
            rows += '\n';
        }
        utility::file::append<csv>(writer_path(), rows);
    }
}
