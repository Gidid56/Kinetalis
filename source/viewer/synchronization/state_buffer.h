#pragma once
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace viewer
{
    // Single producer, single consumer. Per-site updates coalesce; the
    // consumer never reads the live mutable microstate.
    template <class Packed_>
    class StateBuffer
    {
        static_assert(std::is_trivially_copyable_v<Packed_>);
        static_assert(std::atomic<Packed_>::is_always_lock_free);
    public:
        explicit StateBuffer(std::size_t size)
            : size_{ size }, words_{ size / 64 + (size % 64 != 0) },
              states_{ std::make_unique<std::atomic<Packed_>[]>(size) },
              dirty_{ std::make_unique<std::atomic<std::uint64_t>[]>(words_) } {}

        std::size_t size() const noexcept { return size_; }
        Packed_ state(std::size_t index) const noexcept
        {
            assert(index < size_);
            return states_[index].load(std::memory_order_acquire);
        }

        void publish(std::size_t index, Packed_ value) noexcept
        {
            assert(index < size_);
            states_[index].store(value, std::memory_order_relaxed);
            mark(index);
        }

        // The sole producer can avoid redundant stores and dirty-bit RMWs.
        // Initial publication and presentation-only changes remain explicit.
        void publish_if_changed(std::size_t index, Packed_ value) noexcept
        {
            assert(index < size_);
            if (states_[index].load(std::memory_order_relaxed) != value)
                publish(index, value);
        }

        // Also usable by the rendering thread for a presentation-only change.
        void mark(std::size_t index) noexcept
        {
            assert(index < size_);
            dirty_[index / 64].fetch_or(std::uint64_t{ 1 } << (index % 64),
                std::memory_order_release);
        }

        template <class Function_>
        bool consume(Function_&& function)
        {
            bool changed{};
            for (std::size_t word{}; word < words_; ++word)
            {
                if (dirty_[word].load(std::memory_order_acquire) == 0)
                    continue;
                auto bits = dirty_[word].exchange(0, std::memory_order_acquire);
                while (bits)
                {
                    auto const index = word * 64 + std::countr_zero(bits);
                    assert(index < size_);
                    std::invoke(function, index, state(index));
                    bits &= bits - 1;
                    changed = true;
                }
            }
            return changed;
        }

    private:
        std::size_t size_{}, words_{};
        std::unique_ptr<std::atomic<Packed_>[]> states_;
        std::unique_ptr<std::atomic<std::uint64_t>[]> dirty_;
    };
}
