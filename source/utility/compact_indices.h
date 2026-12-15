#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <variant>
#include <vector>

namespace utility
{
    // Fixed-width unsigned index storage, selected once from the maximum index.
    class CompactIndices
    {
        using Storage = std::variant<std::vector<std::uint8_t>, std::vector<std::uint16_t>,
            std::vector<std::uint32_t>, std::vector<std::uint64_t>>;
        Storage indices_;

    public:
        explicit CompactIndices(std::uint64_t maximum = 0)
        {
            if (maximum <= std::numeric_limits<std::uint8_t>::max())
                return;
            if (maximum <= std::numeric_limits<std::uint16_t>::max())
                indices_.emplace<1>();
            else if (maximum <= std::numeric_limits<std::uint32_t>::max())
                indices_.emplace<2>();
            else
                indices_.emplace<3>();
        }

        std::size_t size() const noexcept
        {
            return std::visit([](auto const& values) { return values.size(); }, indices_);
        }

        std::size_t index_bytes() const noexcept
        {
            return std::size_t{ 1 } << indices_.index();
        }

        std::size_t storage_bytes() const noexcept { return size() * index_bytes(); }

        void reserve(std::size_t count)
        {
            std::visit([count](auto& values) { values.reserve(count); }, indices_);
        }

        void push_back(std::uint64_t index)
        {
            std::visit([index](auto& values) {
                using Index = typename std::remove_reference_t<decltype(values)>::value_type;
                if (index > std::numeric_limits<Index>::max())
                    throw std::overflow_error{"Index exceeds compact storage width."};
                values.push_back(static_cast<Index>(index));
            }, indices_);
        }

        std::uint64_t at(std::size_t index) const
        {
            if (index >= size()) throw std::out_of_range{"Invalid compact index position."};
            return (*this)[index];
        }

        std::uint64_t operator[](std::size_t index) const noexcept
        {
            // Most lattice stencils and basis identifiers fit in one byte.
            if (auto const* values = std::get_if<0>(&indices_))
                return (*values)[index];

            return std::visit([index](auto const& values) -> std::uint64_t {
                return values[index];
            }, indices_);
        }
    };
}
