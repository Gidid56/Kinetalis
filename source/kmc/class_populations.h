#pragma once
#include "types.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <optional>
#include <vector>

namespace kmc
{
    // Candidate-slot populations, with net changes in first-change order.
    template <std::size_t processes>
    class ClassPopulations
    {
    public:
        using Selection = std::array<bool, processes + 1>;

        auto const& counts() const noexcept { return counts_; }
        auto const& changes() const noexcept { return changes_; }

        bool enabled(ProcessId id) const noexcept
        {
            assert(id < selection_.size());
            return selection_[id];
        }

        bool enabled() const noexcept
        {
            return std::ranges::any_of(selection_, [](bool selected) { return selected; });
        }

        void resize(std::size_t size)
        {
            counts_.resize(size);
            if (enabled())
                initial_.resize(size);
        }

        // A changed subscription requires reconstruction from the slot records.
        bool configure(Selection const& selection)
        {
            if (selection_ == selection)
                return false;

            selection_ = selection;
            std::ranges::fill(counts_, 0);
            changes_.clear();
            initial_.assign(enabled() ? counts_.size() : 0, std::nullopt);
            return true;
        }

        void count(RateClassKey key) { ++counts_[key]; }
        void begin_event() { changes_.clear(); }

        void update(RateClassKey key, std::ptrdiff_t change)
        {
            assert(key != RateClassKey{} and change != 0);
            auto& count{ counts_[key] };
            auto& initial{ initial_[key] };
            if (not initial)
            {
                initial = count;
                changes_.push_back(key);
            }

            if (change < 0)
            {
                assert(count >= static_cast<std::size_t>(-change));
                count -= static_cast<std::size_t>(-change);
            }
            else
                count += static_cast<std::size_t>(change);
        }

        void finish_event()
        {
            std::erase_if(changes_, [this](RateClassKey key) {
                auto& initial{ initial_[key] };
                assert(initial.has_value());
                const bool unchanged{ *initial == counts_[key] };
                initial.reset();
                return unchanged;
            });
        }

    private:
        Selection selection_{};
        std::vector<std::size_t> counts_;
        std::vector<std::optional<std::size_t>> initial_;
        RateClassKeys changes_;
    };
}
