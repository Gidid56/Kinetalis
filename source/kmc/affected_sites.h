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
        void visit(std::span<lattice::Index const> sites,
            std::span<lattice::NeighborRange const> neighborhoods,
            lattice::Geometry const& geometry, auto&& update)
        {
            if constexpr (uniform and not partial and hops <= 1)
            {
                // Preserve the registration and summation order for short-range models.
                for (std::size_t endpoint{}; endpoint < sites.size(); ++endpoint)
                {
                    if constexpr (hops > 0)
                        for (auto neighbor : neighborhoods[endpoint])
                            add(neighbor);
                    add(sites[endpoint]);
                }

                for (auto site : sites_)
                    update.template operator()<0>(site);
            }
            else
            {
                [[maybe_unused]] const auto ends{ collect_shells<hops>(sites, neighborhoods, geometry) };

                if constexpr (uniform and not partial)
                    for (auto site : sites_)
                        update.template operator()<0>(site);
                else
                    visit_shells<partial>(ends, update, std::make_index_sequence<hops + 1>{});
            }
        }

        std::uint64_t dirty_slots(lattice::NeighborRange neighbors) const
        {
            std::uint64_t mask{};
            const auto count{ std::min<std::size_t>(64, neighbors.size()) };
            for (SlotId slot{}; slot < count; ++slot)
                if (contains(neighbors[slot]))
                    mask |= std::uint64_t{ 1 } << slot;
            return mask;
        }

    private:
        void add(lattice::Index index)
        {
            if (contains(index))
                return;
            queued_[index] = true;
            sites_.push_back(index);
        }

        template <std::size_t hops>
        auto collect_shells(std::span<lattice::Index const> sites,
            std::span<lattice::NeighborRange const> neighborhoods,
            lattice::Geometry const& geometry)
        {
            std::array<std::size_t, hops + 1> ends{};
            for (auto site : sites)
                add(site);
            ends[0] = sites_.size();

            if constexpr (hops > 0)
            {
                for (auto neighbors : neighborhoods)
                    for (auto neighbor : neighbors)
                        add(neighbor);
                ends[1] = sites_.size();

                for (std::size_t shell{ 2 }; shell <= hops; ++shell)
                {
                    for (auto i{ ends[shell - 2] }; i < ends[shell - 1]; ++i)
                        for (auto neighbor : geometry.neighbors(sites_[i]))
                            add(neighbor);
                    ends[shell] = sites_.size();
                }
            }
            return ends;
        }

        template <std::size_t shell, bool partial>
        void visit_shell(auto const& ends, auto& update)
        {
            const auto begin{ shell == 0 ? 0 : ends[shell - 1] };
            const auto end{ ends[shell] };

            // Outside-in traversal leaves only the inner shells marked.
            if constexpr (partial)
                for (auto i{ begin }; i < end; ++i)
                    release(sites_[i]);

            for (auto i{ begin }; i < end; ++i)
                update.template operator()<shell>(sites_[i]);
        }

        template <bool partial, std::size_t... shells>
        void visit_shells(auto const& ends, auto& update, std::index_sequence<shells...>)
        {
            (visit_shell<partial ? sizeof...(shells) - 1 - shells : shells, partial>(ends, update), ...);
        }

        std::vector<lattice::Index> sites_;
        std::vector<bool> queued_;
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
