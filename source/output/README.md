# Output

The output module supplies optional serialization and accepted-step snapshot infrastructure. Physical measurements belong to the observer modules of the systems they measure.

## Observer catalogue

| Observer | Responsibility |
| --- | --- |
| [Simulation performance](../simulation/observers/performance.h) | Runtime and computational cost |
| [Atomic configuration](../microstate/atomic/observers/configuration.h) | XYZ snapshots of an atomic microstate |
| [KMC observers](../kmc/observers/README.md) | Structural and chemical evolution, physical time, kinetic statistics and activity |
| [Atomic measurements](../microstate/atomic/measurements/) | Reusable composition, layer profiles, surface and site populations |
| [Study observers](../../studies/dealloying/analysis/) | Study-specific physical quantities |

## Optional serialization

`output::Writer<SimulationT, SnapshotT>` extends the typed simulation observer. It coordinates capture, optional filesystem output and snapshot numbering. The default snapshot metadata consists of an accepted-step index. KMC adds physical time through its own [writer](../kmc/observers/writer.h).

~~~cpp
#include "output/writer.h"
#include "physics/quantities.h"

template <class SimulationT>
class SolidFraction : public output::Writer<SimulationT>
{
public:
    using output::Writer<SimulationT>::Writer;

    auto value() const { return fraction_; }

private:
    std::string_view name() const override { return "solid_fraction"; }

    void capture_snapshot(SimulationT const& sim) override
    {
        fraction_ = sim.microstate().solid_fraction();
    }

    physics::Fraction fraction_{};
};
~~~

The capture hooks execute independently of the destination. With an empty root path, filesystem hooks are skipped. A measurement that needs no serialization can derive directly from `simulation::Observer<SimulationT>`.

Initial and terminal snapshots use accepted-step keys. A terminal snapshot at an already recorded step is not duplicated; finalization still receives the actual final simulation state.

Tabular outputs use explicit units and leading `key:` columns for [batch aggregation](../batch/README.md). Existing KMC datasets retain their established file names, column order and physical-time coordinates.

- [Observer lifecycle and analysis plans](../simulation/README.md)
- [Writer interface](writer.h)
- [Output regression tests](../../tests/output/)
