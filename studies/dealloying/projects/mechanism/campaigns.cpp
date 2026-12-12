#include "pch.h"
#include "campaigns.h"
#include "setups.h"
#include "dealloying/setups/setups.h"
#include "plans.h"
#include "dealloying/postprocess/outcomes.h"
#include "postprocess/amplitude_profiles.h"
#include "postprocess/pore_growth.h"
#include "utility/sequence.h"
#include "simulation/limit.h"
#include <utility>

using namespace physics::unit::literals;


namespace studies::dealloying::projects::mechanism
{
    namespace
    {
        inline std::vector<studies::dealloying::kinetics::LinearBondBreaking::Descriptor> modulation_descriptors()
        {
            std::vector<studies::dealloying::kinetics::LinearBondBreaking::Descriptor> descriptors;

            for (Coordination coordination{ 7 }; coordination <= 10; ++coordination)
                descriptors.emplace_back(Event::dissolution, chemistry::Element::Ag, coordination);

            for (Coordination coordination{ 5 }; coordination <= 7; ++coordination)
                descriptors.emplace_back(Event::diffusion, chemistry::Element::Au, coordination);

            return descriptors;
        }

        inline constexpr std::array<physics::Ratio, 4> modulation_ratios{
            0.5, 1u / physics::constant::sqrt2, physics::constant::sqrt2, 2
        };

        std::vector<physics::Fraction> const full_composition_range{ 0.04, 0.07, 0.10, 0.15, 0.20, 0.25, 0.30, 0.35, 0.40 };

        std::vector const temperature_range{ sequence::linear<kmc::Temperature>(250_K, 350_K, 25_K) };

        std::vector const small_overpotential_range{
            sequence::linear<physics::quantity::Voltage>(-6_mV, 6_mV, 2_mV)
        };
        std::vector const critical_overpotential_range{
            sequence::linear<physics::quantity::Voltage>(-30_mV, 10_mV, 2_mV)
        };
        std::vector const wide_overpotential_range{
            sequence::linear<physics::quantity::Voltage>(-50_mV, 0_mV, 10_mV)
        };
        std::vector<physics::quantity::Voltage> const subcritical_overpotentials{
            -200_mV,
            -100_mV,
            -50_mV,
            -20_mV,
        };

        inline auto internal_cavity_scan(
            BoxSizePreset box_size_preset,
            std::vector<physics::quantity::Voltage> overpotentials = { 0_V },
            std::vector<physics::Fraction> compositions = { 0.10 },
            std::vector<kmc::Temperature> temperatures = { 300_K })
        {
            std::vector<Setup> setups;

            for (auto temperature : temperatures)
                for (physics::Fraction const x0 : compositions)
                    for (auto overpotential : overpotentials)
                        setups.emplace_back(
                            internal_cavity(box_size_preset, x0, overpotential, temperature));

            return setups;
        }
    }

    Campaign regime_postprocessing()
    {
        return {
            .parameters = {
                .name = "critical composition",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
        };
    }

    Campaign pore_morphology()
    {
        return {
            .parameters = {
                .name = "pore surface morphology",
                .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
                .replicate_count = 1,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = internal_cavity_scan(BoxSizePreset::dealloying, { -40_mV }, {0.10}),
            .analysis_plan = plans::geometry,
        };
    }

    Campaign pore_growth()
    {
        return {
            .parameters = {
                .name = "pore growth (scan)",
                .seed = "74fad755-112a3ee6-b6877ff0-68894d24-d135688c-053f4e8d-616db4c3-f78bc7d3",
                .replicate_count = 20,
                .postprocessor = postprocess::process_pore_growth,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::bifurcation,
                { -40_mV, 0_mV, 40_mV },
                { 0.10, 0.15, 0.20 },
                { 300_K }),
            .analysis_plan = plans::pore_growth,
        };
    }

    Campaign subcritical_amplitude_profiles()
    {
        return {
            .parameters = {
                .name = "subcritical amplitude profiles",
                .seed = "2141d92c-785407a0-c6ec0f1a-0f0fdc4a-247c9228-ddb4a89a-9b2eeb3e-398926f0",
                .replicate_count = 20,
                .postprocessor = postprocess::process_amplitude_profiles,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::passivation,
                { -40_mV, -20_mV, -10_mV },
                { 0.07, 0.10, 0.15, 0.20, 0.30 }),
            .analysis_plan = plans::amplitude_profiles,
        };
    }

    Campaign subcritical_passivation()
    {
        return {
            .parameters = {
                .name = "subcritical passivation",
                .seed = "dbb8b3d1-919fc29d-adae49f7-7d15f484-65f84f76-bbed03fb-773a454a-bec55b19",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::passivation,
                subcritical_overpotentials,
                full_composition_range),
            .analysis_plan = plans::regime_outcome,
        };
    }

    Campaign critical_potential_validation()
    {
        auto setups{ internal_cavity_scan(
            BoxSizePreset::bifurcation,
            small_overpotential_range, // critical_overpotential_range,
            { 0.02 }) };
        for (auto& setup : setups)
        {
            setup.geometry->retain_positions = false;
            setup.geometry->retain_basis_indices = false;
        }

        return {
            .parameters = {
                .name = "critical potential validation",
                .seed = "15f1f6e6-04a81617-12dcc955-347e6662-f61ab94d-8ebcb122-e4514d7b-ea4a224f",
                .replicate_count = 4,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = std::move(setups),
            .analysis_plan = [](std::filesystem::path const& path) {
                auto plan{ plans::regime_outcome(path) };
                plan.get<simulation::limit::Runtime>().set_limit(8_h);
                return plan;
            },
        };
    }

    Campaign critical_potential_vs_composition()
    {
        return {
            .parameters = {
                .name = "critical composition",
                .seed = "15f1f6e6-04a81617-12dcc955-347e6662-f61ab94d-8ebcb122-e4514d7b-ea4a224f",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::bifurcation,
                critical_overpotential_range,
                full_composition_range),
            .analysis_plan = plans::regime_outcome,
        };
    }

    Campaign critical_potential_vs_temperature()
    {
        return {
            .parameters = {
                .name = "critical temperature",
                .seed = "f6bc3225-293bbc55-55aff5a8-036904c6-b18609f3-da660643-7efd5e4a-f71e9547",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::bifurcation,
                critical_overpotential_range,
                { 0.10 },
                temperature_range),
            .analysis_plan = plans::regime_outcome,
        };
    }

    Campaign surface_excess_scan()
    {
        return {
            .parameters = {
                .name = "surface excess (x07)",
                .seed = "e02fce6d-918aa9ff-9b9ef10b-b64ab64c-a42205a1-62cd5c7d-5e3ce747-887a7707",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_surface_excess,
            },
            .setups =
                internal_cavity_scan(BoxSizePreset::bifurcation, critical_overpotential_range, { 0.07 }),
            .analysis_plan = plans::regime_outcome,
        };
    }

    namespace
    {
        inline auto spherical_geometry_scan_setups(lattice::Radius radius_step = 1_nm,
            lattice::Radius max_radius = 50_nm)
        {
            std::vector<Setup> setups;

            for (bool inverted : { true, false })
                for (auto radius{ radius_step }; radius < max_radius; radius += radius_step)
                    setups.emplace_back(spherical_geometry(radius, inverted));

            return setups;
        }
    }

    Campaign spherical_geometry_scan()
    {
        return {
            .parameters = {
                .name = "surface geometry",
                .seed = "6995b027-5c2c8adf-d53c824a-80303835-17e233cc-c2936033-91ad59b1-dae4793f",
                .replicate_count = 20,
            },
            .setups = spherical_geometry_scan_setups(0.5_nm, 30_nm),
        };
    }

    namespace
    {
        inline auto modulation_scan()
        {
            std::vector<Setup> setups;

            for (auto& descriptor : modulation_descriptors())
                for (auto ratio : modulation_ratios)
                    for (auto overpotential : wide_overpotential_range)
                    {
                        kinetics::LinearBondBreaking::Modulation modulation{ descriptor, ratio };
                        setups.emplace_back(
                            internal_cavity(
                                BoxSizePreset::bifurcation,
                                0.10,
                                overpotential,
                                300_K,
                                modulation));
                    }

            return setups;
        }
    }

    Campaign rate_sensitivity()
    {
        return {
            .parameters = {
                .name = "sensitivity test",
                .seed = "ecc5a451-fe78db88-24ac533e-9e219cd5-a0b71b23-efcc8525-94b3c53c-aa554d81",
                .replicate_count = 20,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = modulation_scan(),
            .analysis_plan = plans::regime_outcome,
        };
    }

    Campaign bifurcation_radius()
    {
        return {
            .parameters = {
                .name = "bifurcation radius",
                .seed = "ecb3fdf8-c7aee8e8-f2c709c2-125e82b0-7c8c8f25-c0e7ddef-9880f432-79e4f8f8",
                .replicate_count = 40,
                .postprocessor = dealloying::postprocess::summarize_regimes,
            },
            .setups = internal_cavity_scan(
                BoxSizePreset::passivation,
                { 5_mV },
                { 0.07, 0.10, 0.15, 0.20, 0.25, 0.30, 0.35, 0.40 }),
            .analysis_plan = plans::regime_outcome,
        };
    }
}
