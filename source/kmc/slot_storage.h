#pragma once
#include "model.h"

#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace kmc
{
    // One descriptor for all eligible locations of a process at a source.
    template <class K, class P, class C, class Site>
    concept IsSourceClassified = requires(K& kinetics, P const& process,
        C const& microstate, Site const& source, event::Location const& location)
    {
        { kinetics.classify_source(process, source) } ->
            std::same_as<decltype(kinetics.classify(process, location, microstate))>;
    };

    template <class ModelT, class ProcessesT = typename ModelT::ProcessesType>
    class SlotStorage;

    // Fixed-stride site records. Mask words have the same unsigned type as
    // keys, so records are contiguous with no padding or per-site allocations.
    template <class ModelT, class... Ps>
    class SlotStorage<ModelT, Processes<Ps...>>
    {
    public:
        using SlotKey = typename ModelT::KineticsType::SlotKey;
        using Microstate = typename ModelT::MicrostateType;
        using Site = std::remove_cvref_t<decltype(std::declval<Microstate const&>().site(lattice::Index{}))>;

        static_assert(std::unsigned_integral<SlotKey> and not std::same_as<SlotKey, bool>);
        static_assert(std::numeric_limits<SlotKey>::max() <= std::numeric_limits<RateClassKey>::max());

        static constexpr auto word_bits{ static_cast<std::size_t>(std::numeric_limits<SlotKey>::digits) };
        static constexpr std::size_t mask_words(std::size_t slots)
        {
            return slots / word_bits + (slots % word_bits != 0);
        }

        static constexpr SlotKey mask_bit(SlotId slot)
        {
            return static_cast<SlotKey>(SlotKey{ 1 } << (slot % word_bits));
        }

        template <class P>
        static constexpr bool compressed{
            IsSourceClassified<typename ModelT::KineticsType, P, Microstate, Site> and
            1 + mask_words(P::slot_count) < P::slot_count
        };

    private:
        struct Slot
        {
            std::size_t key{};
            std::size_t mask{};
            SlotKey bit{}; // Zero for an independent key.
        };

        struct Layout
        {
            std::array<Slot, ModelT::slots_per_site> slots{};
            std::size_t words{};
        };

        static constexpr Layout make_layout()
        {
            Layout result{};
            std::size_t first{};
            auto append = [&]<class P>() {
                if constexpr (compressed<P>)
                {
                    for (SlotId slot{}; slot < P::slot_count; ++slot)
                        result.slots[first + slot] = {
                            result.words, result.words + 1 + slot / word_bits, mask_bit(slot)
                        };
                    result.words += 1 + mask_words(P::slot_count);
                }
                else
                {
                    for (SlotId slot{}; slot < P::slot_count; ++slot)
                        result.slots[first + slot] = { result.words + slot, 0, 0 };
                    result.words += P::slot_count;
                }
                first += P::slot_count;
            };
            (append.template operator()<Ps>(), ...);
            return result;
        }

        static constexpr auto layout_{ make_layout() };

    public:
        static constexpr std::size_t words_per_site{ layout_.words };
        static constexpr std::size_t bytes_per_site{ words_per_site * sizeof(SlotKey) };

        void resize(std::size_t site_count)
        {
            if (words_per_site != 0 and site_count > words_.max_size() / words_per_site)
                throw std::length_error{ "Event-slot storage exceeds maximum size." };
            words_.resize(site_count * words_per_site);
        }

        RateClassKey key(lattice::Index index, SlotId slot) const noexcept
        {
            const auto first{ static_cast<std::size_t>(index) * words_per_site };
            if constexpr (words_per_site == ModelT::slots_per_site)
                return words_[first + slot];
            else
            {
                auto const& entry{ layout_.slots[slot] };
                if (entry.bit != 0 and (words_[first + entry.mask] & entry.bit) == 0)
                    return {};
                return words_[first + entry.key];
            }
        }

        void set_independent(lattice::Index index, SlotId slot, RateClassKey key) noexcept
        {
            auto const& entry{ layout_.slots[slot] };
            assert(entry.bit == 0);
            words_[static_cast<std::size_t>(index) * words_per_site + entry.key] =
                static_cast<SlotKey>(key);
        }

        // Replace the entire shared process only after inspecting its old
        // logical slots for population changes.
        template <class P>
        void set_shared(lattice::Index index, SlotId first, RateClassKey key,
            std::array<SlotKey, mask_words(P::slot_count)> const& masks) noexcept
        {
            static_assert(compressed<P>);
            const auto offset{ static_cast<std::size_t>(index) * words_per_site + layout_.slots[first].key };
            words_[offset] = static_cast<SlotKey>(key);
            for (std::size_t word{}; word < masks.size(); ++word)
                words_[offset + 1 + word] = masks[word];
        }

    private:
        std::vector<SlotKey> words_;
    };
}
