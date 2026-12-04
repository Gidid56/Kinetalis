#pragma once
#include "dealloying/analysis/plans.h"
#include "dealloying/setups/setups.h"
#include "dealloying/postprocess/outcomes.h"
#include "utility/sequence.h"

#include <numbers>

namespace studies::dealloying::campaigns
{
    inline std::vector<studies::dealloying::kinetics::LinearBondBreaking::Descriptor> modulated_descriptors()
    {
        std::vector<studies::dealloying::kinetics::LinearBondBreaking::Descriptor> descriptors;

        for (lattice::Coordination coordination{ 7 }; coordination <= 10; ++coordination)
            descriptors.emplace_back(kmc::event::Type::dissolution, chemistry::Element::Ag, coordination);

        for (lattice::Coordination coordination{ 5 }; coordination <= 7; ++coordination)
            descriptors.emplace_back(kmc::event::Type::diffusion, chemistry::Element::Au, coordination);

        return descriptors;
    }

    inline constexpr std::array ratios{ 0.5, 1.0 / std::numbers::sqrt2, std::numbers::sqrt2, 2.0 };

    std::vector const dilute_composition_range{ 4, 7 };
    std::vector const main_composition_range{ 10, 15, 20, 25, 30, 35, 40 };
    std::vector const full_composition_range{ 4, 7, 10, 15, 20, 25, 30, 35, 40 };
    std::vector const upper_composition_range{ 20, 25, 30, 35, 40 };

    std::vector const temperature_range{ sequence::linear<kmc::Temperature>(250_K, 350_K, 25_K) };

    std::vector const critical_potential_search_range{
        sequence::linear<ElectricPotential>(-30_mV, 10_mV, 2_mV)
    };
    std::vector const critical_potential_wide_search_range{
        sequence::linear<ElectricPotential>(-50_mV, 0_mV, 10_mV)
    };
    std::vector const critical_morphology_range{
        sequence::linear<ElectricPotential>(-77.1_mV, 82.9_mV, 20_mV)
    };
    std::vector const subcritical_potentials{
        -200_mV,
        -100_mV,
        -50_mV,
        -20_mV,
    };

    inline auto generate_setups(
        setups::CampaignType campaign_type,
        std::vector<ElectricPotential> overpotentials = { 0_V },
        std::vector<int> compositions = { 10 },
        std::vector<kmc::Temperature> temperatures = { 300_K })
    {
        std::vector<Setup> setups;

        for (auto temperature : temperatures)
            for (chemistry::Composition::Quantity const x0 : compositions)
                for (ElectricPotential overpotential : overpotentials)
                    setups.emplace_back(
                        setups::pore_dealloying(campaign_type, x0, overpotential, temperature));

        return setups;
    }

    inline Campaign post_processing()
    {
        return {
            .name = "critical composition",
            .replicate_count = 20,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign pore_surface_morphology()
    {
        return {
            .name = "pore surface morphology",



            .seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d",
            .replicate_count = 1,
            .setups = generate_setups(setups::CampaignType::dealloying, { -40_mV }, {10}),
            .analysis_plan = analysis::plans::geometry,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign pore_growth()
    {
        return {
            .name = "pore growth (scan)",
            .seed = "74fad755-112a3ee6-b6877ff0-68894d24-d135688c-053f4e8d-616db4c3-f78bc7d3",
            .replicate_count = 20,
            .setups = generate_setups(
                setups::CampaignType::bifurcation,
                { -40_mV, 0_mV, 40_mV },
                { 10, 15, 20 },
                { 300_K }),
            .analysis_plan = analysis::plans::pore_growth,
            .postprocessor = postprocess::find_pore_growth,
        };
    }

    inline Campaign subcritical_amplitude_profiles()
    {
        return {
            .name = "subcritical amplitude profiles",
            .seed = "2141d92c-785407a0-c6ec0f1a-0f0fdc4a-247c9228-ddb4a89a-9b2eeb3e-398926f0",
            .replicate_count = 20,
            .setups = generate_setups(
                setups::CampaignType::passivation,
                { -40_mV, -20_mV, -10_mV },
                { 7, 10, 15, 20, 30 }),
            .analysis_plan = analysis::plans::amplitude_profiles,
            .postprocessor = postprocess::find_amplitude_profiles,
        };
    }

    inline Campaign passivation_study()
    {
        return {
            .name = "subcritical passivation",
            .seed = "dbb8b3d1-919fc29d-adae49f7-7d15f484-65f84f76-bbed03fb-773a454a-bec55b19",
            .replicate_count = 20,
            .setups = generate_setups(
                setups::CampaignType::passivation,
                subcritical_potentials,
                full_composition_range),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign critical_potential_composition()
    {
        return {
            .name = "critical composition",
            .seed = "15f1f6e6-04a81617-12dcc955-347e6662-f61ab94d-8ebcb122-e4514d7b-ea4a224f",
            .replicate_count = 20,
            .setups = generate_setups(
                setups::CampaignType::bifurcation,
                critical_potential_search_range,
                full_composition_range),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign critical_potential_temperature()
    {
        return {
            .name = "critical temperature",
            .seed = "f6bc3225-293bbc55-55aff5a8-036904c6-b18609f3-da660643-7efd5e4a-f71e9547",
            .replicate_count = 20,
            .setups = generate_setups(
                setups::CampaignType::bifurcation,
                critical_potential_search_range,
                { 10 },
                temperature_range),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign critical_potential_bifurcation()
    {
        return {
            .name = "surface excess (x07)",
            .seed = "e02fce6d-918aa9ff-9b9ef10b-b64ab64c-a42205a1-62cd5c7d-5e3ce747-887a7707",
            .replicate_count = 20,
            .setups =
                generate_setups(setups::CampaignType::bifurcation, critical_potential_search_range, { 7 }),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_surface_excess,
        };
    }

    inline auto radius_scan(auto min_radius = 1_nm, auto max_radius = 50_nm)
    {
        std::vector<Setup> setups;

        for (bool inverted : { true, false })
            for (auto radius{ 0_nm }; radius < max_radius; radius += min_radius)
                setups.emplace_back(setups::geometry_analysis(radius, inverted));

        return setups;
    }

    inline Campaign surface_geometry()
    {
        return {
            .name = "surface geometry",
            .seed = "6995b027-5c2c8adf-d53c824a-80303835-17e233cc-c2936033-91ad59b1-dae4793f",
            .replicate_count = 20,
            .setups = radius_scan(0.5_nm, 30_nm),
        };
    }

    inline auto generate_modulation()
    {
        std::vector<Setup> setups;

        for (auto& descriptor : modulated_descriptors())
            for (auto ratio : ratios)
                for (auto overpotential : critical_potential_wide_search_range)
                {
                    kinetics::LinearBondBreaking::Modulation modulation{ descriptor, ratio };
                    setups.emplace_back(
                        setups::pore_dealloying(
                            setups::CampaignType::bifurcation,
                            10,
                            overpotential,
                            300_K,
                            modulation));
                }

        return setups;
    }

    inline Campaign sensitivity_test()
    {
        return {
            .name = "sensitivity test",
            .seed = "ecc5a451-fe78db88-24ac533e-9e219cd5-a0b71b23-efcc8525-94b3c53c-aa554d81",
            .replicate_count = 20,
            .setups = generate_modulation(),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }

    inline Campaign bifurcation_radius()
    {
        return {
            .name = "bifurcation radius",
            .seed = "ecb3fdf8-c7aee8e8-f2c709c2-125e82b0-7c8c8f25-c0e7ddef-9880f432-79e4f8f8",
            .replicate_count = 40,
            .setups = generate_setups(
                setups::CampaignType::passivation,
                { 5_mV },
                { 7, 10, 15, 20, 25, 30, 35, 40 }),
            .analysis_plan = analysis::plans::regime_outcome,
            .postprocessor = postprocess::find_regime_outcome,
        };
    }
}
