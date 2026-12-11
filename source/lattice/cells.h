#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>
#include "types.h"

class lattice::Cells
{
public:
    static constexpr auto index_shifts{ Indices{ -1, 0, 1 }.cartesian_product() };

    explicit Cells(Positions const& sites, Distance cell_size) : Cells{ sites, Positions{}, cell_size } {}

    Cells(Positions const& sites, auto const& images, Distance cell_size) : cell_size_{ cell_size }
    {
        cell_size_.validate<physics::Domain::positive>();
        if (sites.empty())
            return;

        constexpr auto max_sites{ std::size_t{ std::numeric_limits<Index>::max() } - 1 };
        if (sites.size() > max_sites or images.size() > max_sites - sites.size())
            throw std::overflow_error{ "Increase lattice::Index size." };

        determine_bounds(sites, images);

        offsets_.assign(cell_count() + 1, Index{});

        count_sites(sites);
        count_sites(images);
        accumulate_offsets();
        sites_.resize(sites.size() + images.size());
        assign_sites(sites, 0);
        assign_sites(images, sites.size());

        // Restore offsets after using them as insertion cursors.
        for (std::size_t i{ offsets_.size() - 1 }; i > 0; --i)
            offsets_[i] = offsets_[i - 1];

        offsets_.front() = 0;
    }

private:
    void determine_bounds(Positions const& sites, auto const& images)
    {
        min_cell_ = indices(sites.front());
        max_cell_ = min_cell_;

        auto include = [&](auto const& group) {
            for (auto const& site : group)
            {
                auto const cell{ indices(site) };

                min_cell_ = { std::min(min_cell_.x(), cell.x()),
                    std::min(min_cell_.y(), cell.y()),
                    std::min(min_cell_.z(), cell.z()) };

                max_cell_ = { std::max(max_cell_.x(), cell.x()),
                    std::max(max_cell_.y(), cell.y()),
                    std::max(max_cell_.z(), cell.z()) };
            }
        };
        include(sites);
        include(images);

        // Widen before subtraction: individual valid cell indices need not
        // have a difference representable as int.
        for (std::size_t axis{}; axis < 3; ++axis)
        {
            const auto dimension{ static_cast<std::int64_t>(max_cell_[axis]) - min_cell_[axis] + 1 };
            if (dimension > std::numeric_limits<int>::max())
                throw std::overflow_error{ "Cell grid dimension exceeds the integer range." };
            dimensions_[axis] = static_cast<int>(dimension);
        }
    }

    void count_sites(auto const& sites)
    {
        for (auto const& site : sites)
            ++offsets_[linear_index(indices(site)) + 1];
    }

    void accumulate_offsets()
    {
        for (std::size_t i{ 1 }; i < offsets_.size(); ++i)
            offsets_[i] += offsets_[i - 1];
    }

    void assign_sites(auto const& sites, std::size_t first)
    {
        // Use offsets as insertion cursors to avoid another cell-sized allocation.
        for (std::size_t site_index{}; site_index < sites.size(); ++site_index)
        {
            auto const cell{ linear_index(indices(sites[site_index])) };
            sites_[offsets_[cell]++] = static_cast<Index>(first + site_index);
        }
    }

public:
    Indices indices(Position const& position) const
    {
        return (position / cell_size_).values().transform([](double value) {
            // Preserve truncation toward zero and leave room for neighbor shifts.
            const auto index{ math::round<int>(std::trunc(value)) };
            if (index == std::numeric_limits<int>::min() or index == std::numeric_limits<int>::max())
                throw std::out_of_range{ "Cell index leaves no room for neighbor shifts." };
            return index;
        });
    }

    std::span<Index const> sites(Indices const& cell) const
    {
        // Check absolute bounds before subtracting to avoid signed overflow
        // for neighboring cells outside the grid.
        if (offsets_.empty() or cell.x() < min_cell_.x() or cell.x() > max_cell_.x() or
            cell.y() < min_cell_.y() or cell.y() > max_cell_.y() or
            cell.z() < min_cell_.z() or cell.z() > max_cell_.z())
            return {};

        auto const index{ linear_index(cell) };
        auto const first{ offsets_[index] };
        auto const last{ offsets_[index + 1] };

        return std::span<Index const>{ sites_ }.subspan(first, last - first);
    }

private:
    std::size_t linear_index(Indices const& cell) const
    {
        auto const relative{ cell - min_cell_ };

        return (static_cast<std::size_t>(relative.x()) * static_cast<std::size_t>(dimensions_.y()) +
                   static_cast<std::size_t>(relative.y())) *
                   static_cast<std::size_t>(dimensions_.z()) +
               static_cast<std::size_t>(relative.z());
    }

    std::size_t cell_count() const
    {
        auto const x{ static_cast<std::size_t>(dimensions_.x()) };
        auto const y{ static_cast<std::size_t>(dimensions_.y()) };
        auto const z{ static_cast<std::size_t>(dimensions_.z()) };

        // Reserve one extra entry for the terminal offset.
        const auto limit{ offsets_.max_size() - 1 };
        if (x > limit / y or x * y > limit / z)
            throw std::overflow_error{ "Cell list is too large." };

        return x * y * z;
    }

    Distance cell_size_;
    Indices min_cell_{};
    Indices max_cell_{};
    Indices dimensions_{};

    std::vector<Index> offsets_;
    std::vector<Index> sites_;
};
