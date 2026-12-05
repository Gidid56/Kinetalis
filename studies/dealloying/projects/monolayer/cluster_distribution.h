#pragma once
#include "output/writer.h"
#include "lattice/types.h"
#include <map>

namespace studies::dealloying::projects::monolayer
{
    // Number of Au connected components of each size (nearest-neighbor graph).
    using ClusterHistogram = std::map<std::size_t,std::size_t>;
    ClusterHistogram cluster_histogram(lattice::Lattice const& lattice);

    class ClusterDistribution : public output::Writer
    {
    public:
        using Writer::Writer;
        auto const& histogram() const { return histogram_; }

    private:
        std::string_view name() const override { return "cluster_distribution"; }
        void capture_snapshot(kmc::Simulation const&) override;
        void write_init(kmc::Simulation const&) override;
        void write_snapshot(kmc::Simulation const&) override;

        ClusterHistogram histogram_;
    };
}
