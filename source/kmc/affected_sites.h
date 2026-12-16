#pragma once
#include "rate_tree.h"
#include "lattice/geometry.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace kmc
{
    // A deduplicated neighborhood of changed sites. Shells are ordered by
    // their minimum graph distance from any event endpoint.
    class AffectedSites
    {
    public:
        void resize(std::size_t size) { queued_.resize(size); }
        void clear() { sites_.clear(); }
        bool contains(lattice::Index index) const { return queued_[index]; }
        void release(lattice::Index index) { queued_[index] = false; }

        template <std::size_t hops, bool uniform, bool partial>
        void visit(std::span<lattice::Neighborhood const> sites,
            lattice::Geometry const& geometry, auto&& update)
        {
            if constexpr (uniform and not partial and hops <= 1)
            {
                // Preserve the registration and summation order for short-range models.
                for (auto const& endpoint : sites)
                {
                    if constexpr (hops > 0)
                        for (auto neighbor : endpoint)
                            add(neighbor);
                    add(endpoint.index());
                }

                for (auto site : sites_)
                    update.template operator()<0>(site, find_endpoint(sites, site));
            }
            else
            {
                [[maybe_unused]] const auto ends{ collect_shells<hops>(sites, geometry) };

                if constexpr (uniform and not partial)
                {
                    // Preserve uniform reconstruction while reusing expanded shells.
                    for (std::size_t i{}; i < ends[0]; ++i)
                        update.template operator()<0>(sites_[i], find_endpoint(sites, sites_[i]));
                    if constexpr (hops > 1)
                        for (std::size_t i{ ends[0] }; i < ends[hops - 1]; ++i)
                            update.template operator()<0>(sites_[i], &expanded_[i - ends[0]]);
                    for (std::size_t i{ hops > 0 ? ends[hops - 1] : ends[0] }; i < sites_.size(); ++i)
                        update.template operator()<0>(sites_[i], nullptr);
                }
                else
                    visit_shells<partial>(ends, sites, update, std::make_index_sequence<hops + 1>{});
            }
        }

        std::uint64_t dirty_slots(lattice::Neighborhood const& neighbors) const
        {
            std::uint64_t mask{};
            const auto count{ std::min<std::size_t>(64, neighbors.size()) };
            for (SlotId slot{}; slot < count; ++slot)
                if (contains(neighbors[slot]))
                    mask |= std::uint64_t{ 1 } << slot;
            return mask;
        }

    private:
        static lattice::Neighborhood const* find_endpoint(std::span<lattice::Neighborhood const> sites,
            lattice::Index index)
        {
            for (auto const& endpoint : sites)
                if (endpoint.index() == index)
                    return &endpoint;
            return nullptr;
        }

        void add(lattice::Index index)
        {
            if (contains(index))
                return;
            queued_[index] = true;
            sites_.push_back(index);
        }

        template <std::size_t hops>
        auto collect_shells(std::span<lattice::Neighborhood const> sites,
            lattice::Geometry const& geometry)
        {
            std::array<std::size_t, hops + 1> ends{};
            for (auto const& site : sites)
                add(site.index());
            ends[0] = sites_.size();

            if constexpr (hops > 0)
            {
                for (auto const& neighbors : sites)
                    for (auto neighbor : neighbors)
                        add(neighbor);
                ends[1] = sites_.size();

                if constexpr (hops > 1)
                {
                    expanded_.clear();
                    for (std::size_t shell{ 2 }; shell <= hops; ++shell)
                    {
                        for (auto i{ ends[shell - 2] }; i < ends[shell - 1]; ++i)
                        {
                            expanded_.push_back(geometry.neighbors(sites_[i]));
                            for (auto neighbor : expanded_.back())
                                add(neighbor);
                        }
                        ends[shell] = sites_.size();
                    }
                }
            }
            return ends;
        }

        template <std::size_t shell, std::size_t hops, bool partial>
        void visit_shell(auto const& ends, std::span<lattice::Neighborhood const> sites, auto& update)
        {
            const auto begin{ shell == 0 ? 0 : ends[shell - 1] };
            const auto end{ ends[shell] };

            // Outside-in traversal leaves only the inner shells marked.
            if constexpr (partial)
                for (auto i{ begin }; i < end; ++i)
                    release(sites_[i]);

            for (auto i{ begin }; i < end; ++i)
            {
                if constexpr (shell == 0)
                    update.template operator()<shell>(sites_[i], find_endpoint(sites, sites_[i]));
                else if constexpr (shell < hops)
                    update.template operator()<shell>(sites_[i], &expanded_[i - ends[0]]);
                else
                    update.template operator()<shell>(sites_[i], nullptr);
            }
        }

        template <bool partial, std::size_t... shells>
        void visit_shells(auto const& ends, std::span<lattice::Neighborhood const> sites,
            auto& update, std::index_sequence<shells...>)
        {
            (visit_shell<partial ? sizeof...(shells) - 1 - shells : shells,
                sizeof...(shells) - 1, partial>(ends, sites, update), ...);
        }

        std::vector<lattice::Index> sites_;
        std::vector<bool> queued_;
        // Views of expanded nonendpoint sites, in queue order beginning at ends[0].
        // Only multi-hop traversal fills this event-local cache.
        std::vector<lattice::Neighborhood> expanded_;
    };

    class AffectedBlocks
    {
    public:
        void resize(std::size_t sites)
        {
            constexpr auto block_size{ std::size_t{ 1 } << rate_tree::base_level };
            queued_.resize((sites + block_size - 1) / block_size);
        }

        void clear() { blocks_.clear(); }
        bool contains(lattice::Index index) const
        {
            return queued_[index >> rate_tree::base_level];
        }

        void add(lattice::Index index)
        {
            constexpr auto mask{ (lattice::Index{ 1 } << rate_tree::base_level) - 1 };
            if (contains(index))
                return;
            queued_[index >> rate_tree::base_level] = true;
            blocks_.push_back({ index & ~mask, {} });
        }

        void reset() { std::fill(queued_.begin(), queued_.end(), false); }

        void apply(rate_tree::Interface& tree, auto&& rate)
        {
            if (blocks_.size() > 1)
                std::ranges::sort(blocks_, {}, &rate_tree::BlockUpdate::index);
            for (auto& block : blocks_)
            {
                block.rate = rate(block.index);
                queued_[block.index >> rate_tree::base_level] = false;
            }
            tree.update_rates(blocks_);
        }

    private:
        std::vector<rate_tree::BlockUpdate> blocks_;
        std::vector<bool> queued_;
    };
}
