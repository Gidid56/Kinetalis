#pragma once
#include <cassert>
#include <cstddef>
#include <memory>
#include <deque>
#include <limits>
#include <stdexcept>

namespace viewer
{
    // Absolute record indices. Retain the latest window, releasing old blocks
    // as they become entirely unused. Storage is bounded by limit + one block.
    template <class Record_>
    class TrajectoryHistory
    {
    public:
        static constexpr std::size_t block_size{65'536};
        explicit TrajectoryHistory(std::size_t limit = std::numeric_limits<std::size_t>::max())
            : limit_{limit}
        {
            if (limit == 0) throw std::invalid_argument{"Trajectory history limit must be positive."};
        }
        std::size_t first() const noexcept { return first_; }
        std::size_t end() const noexcept { return end_; }
        std::size_t size() const noexcept { return end_ - first_; }

        void prepare_append()
        {
            if (end_ / block_size - first_ / block_size == blocks_.size())
                blocks_.push_back(std::make_unique<Record_[]>(block_size));
        }

        void append(Record_ const& record) noexcept
        {
            assert(end_ / block_size - first_ / block_size < blocks_.size());
            blocks_[end_ / block_size - first_ / block_size][end_ % block_size] = record;
            ++end_;
            if (size() > limit_)
            {
                const auto old_block = first_ / block_size;
                ++first_;
                if (first_ / block_size != old_block)
                    blocks_.pop_front();
            }
        }

        Record_ const& operator[](std::size_t index) const noexcept
        {
            assert(index >= first_ and index < end_);
            return blocks_[index / block_size - first_ / block_size][index % block_size];
        }

    private:
        std::deque<std::unique_ptr<Record_[]>> blocks_;
        std::size_t limit_, first_{}, end_{};
    };
}
