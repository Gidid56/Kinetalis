#pragma once
#include "microstate/atomic/atomic.h"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace microstate::atomic::measurements
{
    template <microstate::IsAtomicMicrostate C>
    class SitePopulation
    {
    public:
        using SiteKey = std::pair<chemistry::Element, microstate::atomic::Count>;
        using Counts = std::map<SiteKey, std::size_t>;

        void set_elements(std::vector<chemistry::Element> elements) { elements_ = std::move(elements); }
        auto const& elements() const noexcept { return elements_; }
        auto const& counts() const noexcept { return counts_; }
        auto max_coordination() const noexcept { return max_coordination_; }

        void initialize(C const& crystal)
        {
            counts_.clear();

            std::set<chemistry::Element> encountered;
            max_coordination_ = 0;
            for (auto site : crystal.sites())
            {
                max_coordination_ = std::max(max_coordination_, site.max_neighbors());
                if (site.is_occupied())
                    encountered.insert(site.element());
                if (auto const key{ classify_site(site) })
                    ++counts_[*key];
            }
            if (elements_.empty())
                elements_.assign(encountered.begin(), encountered.end());
        }

        void remove(C const& crystal, std::span<lattice::Index const> sites)
        {
            update(crystal, sites, false);
        }

        void add(C const& crystal, std::span<lattice::Index const> sites)
        {
            update(crystal, sites, true);
        }

    private:
        static std::optional<SiteKey> classify_site(auto const& site)
        {
            if (not site.is_occupied() or not site.is_surface())
                return std::nullopt;
            return SiteKey{ site.element(), site.coordination() };
        }

        void adjust(auto const& site, microstate::atomic::Count coordination, bool add)
        {
            if (coordination == site.max_neighbors())
                return;
            const SiteKey key{ site.element(), coordination };
            if (add)
                ++counts_[key];
            else
            {
                auto& count{ counts_.at(key) };
                if (count == 0)
                    throw std::logic_error{ "Site population counter underflow." };
                --count;
            }
        }

        // Remove the initial occupation and insert the final occupation.
        // Common neighbors pass through the same intermediate coordination.
        void update(C const& crystal, std::span<lattice::Index const> locations, bool add)
        {
            if (std::ranges::count_if(locations, [&](auto index) {
                    return crystal.site(index).is_occupied();
                }) > 1)
                throw std::logic_error{ "SitePopulation requires at most one occupied event site." };

            for (auto index : locations)
            {
                auto const site{ crystal.site(index) };
                if (not site.is_occupied())
                    continue;

                adjust(site, site.coordination(), add);
                for (auto neighbor : crystal.neighbors(site))
                    if (neighbor.is_occupied())
                    {
                        adjust(neighbor, neighbor.coordination(), add);
                        adjust(neighbor, static_cast<microstate::atomic::Count>(
                            neighbor.coordination() - 1), not add);
                    }
            }
        }

        std::vector<chemistry::Element> elements_;
        std::size_t max_coordination_{};
        Counts counts_;
    };
}
