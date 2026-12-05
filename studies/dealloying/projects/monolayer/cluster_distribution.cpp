#include "pch.h"
#include "cluster_distribution.h"
#include "kmc/simulation.h"
#include "lattice/lattice.h"
#include "utility/file.h"
#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <vector>

namespace studies::dealloying::projects::monolayer
{
    ClusterHistogram cluster_histogram(lattice::Lattice const& lattice)
    {
        using chemistry::Element;
        ClusterHistogram result;
        std::vector<bool> visited(lattice.sites().size());
        std::vector<lattice::Index> stack;
        for (auto const& site : lattice.sites())
        {
            if (site.element() != Element::Au or visited[site.index()])
                continue;

            std::size_t size{};
            visited[site.index()] = true;
            stack.push_back(site.index());
            while (not stack.empty())
            {
                const auto index{ stack.back() };
                stack.pop_back();
                ++size;
                for (auto const* neighbor : lattice.neighbors(lattice.sites()[index]))
                    if (neighbor->element() == Element::Au and not visited[neighbor->index()])
                    {
                        visited[neighbor->index()] = true;
                        stack.push_back(neighbor->index());
                    }
            }
            ++result[size];
        }
        return result;
    }

    void ClusterDistribution::capture_snapshot(kmc::Simulation const& simulation)
    {
        histogram_ = cluster_histogram(simulation.lattice());
    }

    void ClusterDistribution::write_init(kmc::Simulation const&)
    {
        using namespace utility::file;
        write<Type::csv>(writer_path() / "exact", "key:step,key:size,time/s,count\n");
        write<Type::csv>(writer_path() / "binned",
            "key:step,key:bin,time/s,min_size,max_size,count,atoms\n");
    }

    void ClusterDistribution::write_snapshot(kmc::Simulation const& simulation)
    {
        using namespace utility::file;
        constexpr std::size_t bins{ std::numeric_limits<lattice::Index>::digits };
        std::array<std::size_t,bins> counts{}, atoms{};
        std::string exact, binned;
        for (auto const& [size,count] : histogram_)
        {
            std::format_to(std::back_inserter(exact), "{},{},{:v:},{}\n",
                simulation.step(),size,simulation.time(),count);
            const auto bin{ std::bit_width(size)-1 };
            counts[bin] += count;
            atoms[bin] += size*count;
        }
        for (std::size_t bin{}; bin < bins; ++bin)
        {
            const auto lower{ std::uint64_t{1} << bin };
            std::format_to(std::back_inserter(binned), "{},{},{:v:},{},{},{},{}\n",
                simulation.step(),bin,simulation.time(),lower,2*lower-1,counts[bin],atoms[bin]);
        }
        append<Type::csv>(writer_path() / "exact",exact);
        append<Type::csv>(writer_path() / "binned",binned);
    }
}
