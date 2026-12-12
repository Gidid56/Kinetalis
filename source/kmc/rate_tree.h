#pragma once
#include <cstddef>
#include <ranges>
#include "types.h"
#include "lattice/types.h"

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <vector>
#include <cmath>
#include <stdexcept>

namespace kmc::rate_tree
{
    using Index = lattice::Index;

    struct BlockUpdate
    {
        Index index;
        Rate rate;
    };

    inline constexpr std::size_t base_level{ 4 };
    inline constexpr std::size_t allocation_block_levels{ 8 };
    inline constexpr std::size_t max_height{ 32 };

    // Restrict a rounded residual to the half-open interval [0,total).
    // A positive residual at the upper endpoint is a rounding artifact.
    inline void bound_residual(Rate& residual, Rate total)
    {
        total.validate<physics::Domain::positive>();
        residual.validate();
        if (residual >= total)
            residual = Rate{ std::nextafter(total.value(), 0.0) };
    }

    // Select within a finite block or slot array. Subtraction can leave an
    // upper-endpoint residual after traversing every positive interval.
    template <class RateAt_>
    std::size_t select_interval(Rate& residual, std::size_t count, RateAt_ rate_at)
    {
        std::size_t last_positive{ count };
        for (std::size_t i{}; i < count; ++i)
        {
            const auto rate{ rate_at(i) };
            if (rate <= Rate{})
                continue;
            last_positive = i;
            if (residual < rate)
                return i;
            // The interval comparison above guarantees a nonnegative residual.
            residual = (residual - rate).template as<Rate>();
        }

        if (last_positive == count)
            throw std::logic_error{ "Selected rate interval contains no positive rates." };
        residual = Rate{ std::nextafter(rate_at(last_positive).value(), 0.0) };
        return last_positive;
    }

    namespace branch
    {
        template <std::size_t level>
        class Base
        {
        public:
            static constexpr std::size_t span{ math::power<level>(2ull) };
            static constexpr std::size_t index_bit{ 1ull << level };

            auto rate_sum() const { return rate_sum_; }

        protected:
            Rate rate_sum_{};
        };
    }

    template <std::size_t level>
    class Branch : public branch::Base<level>
    {
        enum Direction { left = 0, right = 1 };

    public:
        using branch::Base<level>::rate_sum_;
        using Child = Branch<level - 1>;
        using Branches = std::array<Child, 2>;

        static constexpr bool use_ptr{ (level - base_level) % allocation_block_levels == 0 };

        void construct(std::size_t required_size)
        {
            if (required_size == 0)
                return;

            if constexpr (use_ptr)
                if (not branches_)
                    branches_ = std::make_unique<Branches>();

            branch(Direction::left).construct(std::min(required_size, Child::span));

            if (required_size > Child::span)
                branch(Direction::right)
                    .construct(static_cast<std::size_t>(required_size - Child::span));
        }

        // Count only heap allocations below this branch; inline children
        // are already included in the containing object's sizeof.
        std::size_t dynamic_memory_bytes() const noexcept
        {
            if constexpr (level < base_level + allocation_block_levels)
                return 0;
            else if constexpr (use_ptr)
            {
                if (not branches_)
                    return 0;
                return sizeof(Branches) + branch(Direction::left).dynamic_memory_bytes() +
                    branch(Direction::right).dynamic_memory_bytes();
            }
            else
                return branch(Direction::left).dynamic_memory_bytes() +
                    branch(Direction::right).dynamic_memory_bytes();
        }

        bool direction(Index index) const { return index & Child::index_bit; }

        void update_rate(Index index, Rate new_rate)
        {
            branch(direction(index)).update_rate(index, new_rate);

            rate_sum_ = branch(Direction::left).rate_sum() + branch(Direction::right).rate_sum();
        }

        void update_rates(std::span<const BlockUpdate> updates)
        {
            if (updates.empty())
                return;

            auto const middle{ std::ranges::partition_point(updates, [&](auto const& update) {
                return not direction(update.index);
            }) };
            auto const split{ static_cast<std::size_t>(middle - updates.begin()) };

            branch(Direction::left).update_rates(updates.first(split));
            branch(Direction::right).update_rates(updates.subspan(split));
            rate_sum_ = branch(Direction::left).rate_sum() + branch(Direction::right).rate_sum();
        }

        Rate block_rate(Index index) const { return branch(direction(index)).block_rate(index); }

        Index index(Rate& selected_rate) const
        {
            const auto left_rate{ branch(Direction::left).rate_sum() };
            const auto right_rate{ branch(Direction::right).rate_sum() };
            const bool right{ right_rate > Rate{} and selected_rate >= left_rate };
            if (right)
                selected_rate = (selected_rate - left_rate).template as<Rate>();
            const auto child_rate{ right ? right_rate : left_rate };
            bound_residual(selected_rate, child_rate);
            return right * Child::index_bit | branch(right).index(selected_rate);
        }

        auto& branch(Index index)
        {
            if constexpr (use_ptr)
                return (*branches_)[index];
            else
                return branches_[index];
        }

        auto const& branch(Index index) const
        {
            if constexpr (use_ptr)
                return (*branches_)[index];
            else
                return branches_[index];
        }

    private:
        std::conditional_t<use_ptr, std::unique_ptr<Branches>, Branches> branches_{};
    };

    template <>
    class Branch<base_level> : public branch::Base<base_level>
    {
    public:
        void construct(std::size_t) { }
        std::size_t dynamic_memory_bytes() const noexcept { return 0; }

        void update_rate(Index, Rate new_rate) { rate_sum_ = new_rate; }

        void update_rates(std::span<const BlockUpdate> updates)
        {
            if (not updates.empty())
                rate_sum_ = updates.front().rate;
        }

        Rate block_rate(Index) const { return rate_sum_; }

        Index index(Rate&) const { return {}; }
    };

    struct Interface
    {
        virtual ~Interface() = default;

        virtual std::size_t memory_bytes() const noexcept = 0;

        virtual Rate rate_sum() const = 0;
        virtual Rate block_rate(Index) const = 0;
        virtual void update_rate(Index, Rate) = 0;
        virtual void update_rates(std::span<const BlockUpdate>) = 0;
        virtual Index index(Rate&) const = 0;
    };

    template <std::size_t level>
    struct Entry final : Interface
    {
        explicit Entry(std::size_t required_size) { branch.construct(required_size); }

        std::size_t memory_bytes() const noexcept override
        {
            return sizeof(*this) + branch.dynamic_memory_bytes();
        }

        Rate rate_sum() const override { return branch.rate_sum(); }

        Rate block_rate(Index index) const override { return branch.block_rate(index); }

        void update_rate(Index index, Rate new_rate) override
        {
            branch.update_rate(index, new_rate);
        }

        void update_rates(std::span<const BlockUpdate> updates) override
        {
            branch.update_rates(updates);
        }

        Index index(Rate& selected_rate) const override
        {
            bound_residual(selected_rate, branch.rate_sum());
            return branch.index(selected_rate);
        }

        Branch<level> branch;
    };

    template <std::size_t level = base_level>
    std::unique_ptr<Interface> make_entry(std::size_t required_size)
    {
        if (required_size <= Branch<level>::span)
            return std::make_unique<Entry<level>>(required_size);

        if constexpr (level < max_height)
            return make_entry<level + 1>(required_size);
        else
            throw std::length_error{ "rate tree exceeds maximum size" };
    }
}
