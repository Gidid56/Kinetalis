#include "pch.h"
#include "schematics.h"
#include "simulation/random_engine.h"
#include <stdexcept>

using namespace physics::unit::literals;

namespace studies::dealloying::schematics
{
    configuration::Atomic<> passivation(int dissolved_layers, int total_layers, int noble_factor)
    {
        using namespace lattice;
        using enum chemistry::Element;

        if (total_layers <= 0 or noble_factor <= 0 or dissolved_layers < 0 or
            dissolved_layers > total_layers or dissolved_layers > noble_factor)
            throw std::invalid_argument{ "Invalid passivation schematic layer counts." };

        configuration::atomic::UnitCell unit_cell{ configuration::atomic::UnitCell::conventional<Bravais::cF>(chemistry::Atom{ Au }) };
        Geometry geometry{ unit_cell.geometry() };
        geometry.scale_shape(Parameters::all(1.5_nm));
        geometry.set_periodic_boundaries(math::Axis::x | math::Axis::y | math::Axis::z);
        geometry.construct_sites();
        geometry.construct_neighbor_list();

        configuration::Atomic<> crystal{ std::move(geometry) };

        simulation::RandomEngine rng{
            "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d"
        };

        crystal.set_label("passivation schematic");

        auto layer{ crystal.geometry().shape() };
        layer.scale(math::Vector<3>{ 1.0, 1.0, 1.0 / total_layers });

        const auto full_z{ crystal.geometry().shape().vectors().z() };
        const auto layer_z{ layer.vectors().z() };
        layer.move_by((layer_z - full_z) / 2);

        const auto layer_sites{ crystal.sites().size() / total_layers };
        const auto noble_sites{ layer_sites / noble_factor };

        const std::map<chemistry::Element, std::size_t> alloy{
            { Au, noble_sites }, { Ag, layer_sites - noble_sites } };
        const std::map<chemistry::Element, std::size_t> dealloyed{
            { Au, dissolved_layers * noble_sites } };

        for (int i = 0; i < total_layers; ++i)
        {
            if (i < total_layers - dissolved_layers)
            {
                crystal.fill_exact(rng, alloy, layer);
            }
            else if (i == total_layers - dissolved_layers)
            {
                crystal.fill_exact(rng, dealloyed, layer);
            }
            else
            {
                crystal.fill(none, layer);
            }

            layer.move_by(layer_z);
        }
        return crystal;
    }
}
