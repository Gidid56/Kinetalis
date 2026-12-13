#pragma once
#include "lattice/types.h"
#include "types.h"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace kmc::event
{
    enum class Outcome : std::uint8_t
    {
        active,
        accepted,
        rejected,
    };

    class Location
    {
    public:
        static constexpr std::size_t capacity{ 2 };

        explicit Location(lattice::Index source) noexcept : sites_{source}, size_{1} {}
        Location(lattice::Index source, lattice::Index target) noexcept
            : sites_{source, target}, size_{2} {}

        std::span<lattice::Index const> sites() const noexcept { return { sites_.data(), size_ }; }
        lattice::Index source() const noexcept { return sites_[0]; }
        std::size_t size() const noexcept { return size_; }

    private:
        std::array<lattice::Index, capacity> sites_{};
        std::size_t size_{};
    };

    class Record
    {
    public:
        Record(Location location, ProcessId process_id, bool rejected, RateClassKey class_key) noexcept
            : process{ process_id },
              outcome{ rejected ? Outcome::rejected : Outcome::accepted },
              class_key{ class_key },
              location_{ std::move(location) }
        { }

        Location const& location() const noexcept { return location_; }
        auto sites() const noexcept { return location_.sites(); }

        ProcessId process;
        Outcome outcome;
        RateClassKey class_key;

    private:
        Location location_;
    };
}
