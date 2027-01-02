#include "pch.h"
#include "campaigns.h"
#include "setups.h"
#include "dealloying/setups/setups.h"
#include "dealloying/kinetics/parameters.h"
#include "plans.h"
#include "dealloying/postprocess/outcomes.h"
#include "postprocess/amplitude_profiles.h"
#include "postprocess/pore_growth.h"
#include "utility/sequence.h"
#include "simulation/limits.h"
#include <utility>

using namespace physics::unit::literals;


namespace study::dealloying::project::mechanism
{
    namespace
    {
        inline std::vector<study::dealloying::kinetics::coordination::Descriptor> modulation_descriptors()
        {
            std::vector<study::dealloying::kinetics::coordination::Descriptor> descriptors;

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
        // Narrow windows on the 2 mV grid, relative to the project reference.
        // Shift the sensitive scans using the historical measured response only
        // to locate the transition; the new outcomes determine Ecrit.
        std::vector const sensitivity_overpotential_range{
            sequence::linear<physics::quantity::Voltage>(-20_mV, 6_mV, 2_mV)
        };
        std::vector const sensitivity_ag8_range{
            sequence::linear<physics::quantity::Voltage>(-22_mV, 6_mV, 2_mV)
        };
        std::vector const sensitivity_strong_range{
            sequence::linear<physics::quantity::Voltage>(-22_mV, 10_mV, 2_mV)
        };
        constexpr std::array sensitivity_ag8_shifts{ 4_mV, 2_mV, -2_mV, -4_mV };
        constexpr std::array sensitivity_ag9_shifts{ 14_mV, 8_mV, -8_mV, -14_mV };
        constexpr std::array sensitivity_au6_shifts{ -16_mV, -8_mV, 8_mV, 16_mV };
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

        inline auto tst_critical_potential_scan(
            std::vector<physics::Fraction> const& compositions,
            std::vector<kmc::Temperature> const& temperatures = { 300_K })
        {
            std::vector<Setup> setups;
            for (auto temperature : temperatures)
            {
                // The TST reference potential reproduces the historical
                // dissolution/diffusion prefactor ratio at 300 K for alpha = 1.
                // Match the unclamped rate ratio at other temperatures to
                // locate the scan; the simulations determine Ecrit independently.
                auto const shift{ kinetics::parameters::tst.reference_potential *
                    (1.0 - (temperature / 300_K).value()) };
                auto const grid_shift{ (physics::round(shift / 2_mV) * 2_mV).as<physics::quantity::Voltage>() };

                for (auto x0 : compositions)
                    for (auto overpotential : critical_overpotential_range)
                    {
                        auto setup{ internal_cavity(BoxSizePreset::bifurcation, x0,
                            overpotential + grid_shift, temperature) };
                        setup.model.kinetics().set(kinetics::parameters::tst);
                        setups.emplace_back(std::move(setup));
                    }
            }
            return setups;
        }
    }

    Campaign regime_postprocessing()
    {
        Campaign campaign;
        campaign.name = "critical composition";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;

        return campaign;
    }

    Campaign pore_morphology()
    {
        Campaign campaign;
        campaign.name = "pore surface morphology";
        campaign.seed = "6cdcdd54-fb64f488-b620a9dc-c5bb7f71-cdff365b-3c80e0a6-b73997c2-274f505d";
        campaign.replicate_count = 1;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = internal_cavity_scan(BoxSizePreset::dealloying, { -40_mV }, { 0.10 });
        campaign.analysis_plan = plan::geometry;

        return campaign;
    }

    Campaign pore_growth()
    {
        Campaign campaign;
        campaign.name = "pore growth (scan)";
        campaign.seed = "74fad755-112a3ee6-b6877ff0-68894d24-d135688c-053f4e8d-616db4c3-f78bc7d3";
        campaign.replicate_count = 20;
        campaign.postprocessor = postprocess::process_pore_growth;
        campaign.setups = internal_cavity_scan(
            BoxSizePreset::bifurcation,
            { -40_mV, -20_mV, -10_mV, 0_mV, 10_mV, 20_mV, 40_mV },
            { 0.07, 0.10, 0.15, 0.20 },
            { 300_K });
        campaign.analysis_plan = plan::pore_growth;

        return campaign;
    }

    Campaign pore_growth_pilot()
    {
        auto campaign{ pore_growth() };
        campaign.name = "pore growth (pilot)";
        campaign.replicate_count = 3;
        campaign.analysis_plan = [](std::filesystem::path const& path) {
            auto plan{ plan::pore_growth(path) };
            plan.get<simulation::limit::Runtime>().set_limit(30_min);
            return plan;
        };

        return campaign;
    }

    Campaign subcritical_amplitude_profiles()
    {
        Campaign campaign;
        campaign.name = "subcritical amplitude profiles";
        campaign.seed = "2141d92c-785407a0-c6ec0f1a-0f0fdc4a-247c9228-ddb4a89a-9b2eeb3e-398926f0";
        campaign.replicate_count = 20;
        campaign.postprocessor = postprocess::process_amplitude_profiles;
        campaign.setups = internal_cavity_scan(
            BoxSizePreset::passivation,
            { -40_mV, -20_mV, -10_mV },
            { 0.07, 0.10, 0.15, 0.20, 0.30 });
        campaign.analysis_plan = plan::amplitude_profiles;

        return campaign;
    }

    Campaign subcritical_passivation()
    {
        Campaign campaign;
        campaign.name = "subcritical passivation";
        campaign.seed = "dbb8b3d1-919fc29d-adae49f7-7d15f484-65f84f76-bbed03fb-773a454a-bec55b19";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = internal_cavity_scan(
            BoxSizePreset::passivation,
            subcritical_overpotentials,
            full_composition_range);
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
    }

    Campaign critical_potential_validation()
    {
        auto setups{ internal_cavity_scan(
            BoxSizePreset::bifurcation,
            small_overpotential_range, // critical_overpotential_range,
            { 0.02 }) };

        Campaign campaign;
        campaign.name = "critical potential validation";
        campaign.seed = "15f1f6e6-04a81617-12dcc955-347e6662-f61ab94d-8ebcb122-e4514d7b-ea4a224f";
        campaign.replicate_count = 4;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = std::move(setups);
        campaign.analysis_plan = [](std::filesystem::path const& path) {
            auto plan{ plan::regime_outcome(path) };
            plan.get<simulation::limit::Runtime>().set_limit(10_min);
            return plan;
        };

        return campaign;
    }

    Campaign critical_potential_vs_composition()
    {
        Campaign campaign;
        campaign.name = "critical composition (TST)";
        campaign.seed = "15f1f6e6-04a81617-12dcc955-347e6662-f61ab94d-8ebcb122-e4514d7b-ea4a224f";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = tst_critical_potential_scan(full_composition_range);
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
    }

    Campaign critical_potential_vs_temperature()
    {
        Campaign campaign;
        campaign.name = "critical temperature (TST)";
        campaign.seed = "f6bc3225-293bbc55-55aff5a8-036904c6-b18609f3-da660643-7efd5e4a-f71e9547";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = tst_critical_potential_scan({ 0.10 }, temperature_range);
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
    }

    Campaign surface_excess_scan()
    {
        Campaign campaign;
        campaign.name = "surface excess (x07)";
        campaign.seed = "e02fce6d-918aa9ff-9b9ef10b-b64ab64c-a42205a1-62cd5c7d-5e3ce747-887a7707";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_surface_excess;
        campaign.setups =
            internal_cavity_scan(BoxSizePreset::bifurcation, critical_overpotential_range, { 0.07 });
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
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
        Campaign campaign;
        campaign.name = "surface geometry";
        campaign.seed = "6995b027-5c2c8adf-d53c824a-80303835-17e233cc-c2936033-91ad59b1-dae4793f";
        campaign.replicate_count = 20;
        campaign.setups = spherical_geometry_scan_setups(0.5_nm, 30_nm);

        return campaign;
    }

    namespace
    {
        inline auto modulation_scan()
        {
            // Include the unmodulated reference on the narrow, unshifted grid.
            auto setups{ internal_cavity_scan(
                BoxSizePreset::bifurcation, sensitivity_overpotential_range) };
            for (auto& setup : setups)
                setup.model.kinetics().set(kinetics::parameters::tst);

            for (auto const& descriptor : modulation_descriptors())
            {
                auto const ag8{ descriptor.event == Event::dissolution && descriptor.coordination == 8 };
                auto const ag9{ descriptor.event == Event::dissolution && descriptor.coordination == 9 };
                auto const au6{ descriptor.event == Event::diffusion && descriptor.coordination == 6 };
                auto const& range{ ag9 || au6 ? sensitivity_strong_range :
                    ag8 ? sensitivity_ag8_range : sensitivity_overpotential_range };

                for (std::size_t i{}; i < modulation_ratios.size(); ++i)
                {
                    auto const shift{ ag9 ? sensitivity_ag9_shifts[i] :
                        au6 ? sensitivity_au6_shifts[i] :
                        ag8 ? sensitivity_ag8_shifts[i] : 0_mV };
                    kinetics::coordination::Modulation modulation{ descriptor, modulation_ratios[i] };

                    for (auto overpotential : range)
                    {
                        auto setup{ internal_cavity(
                            BoxSizePreset::bifurcation,
                            0.10,
                            overpotential + shift,
                            300_K,
                            modulation) };
                        setup.model.kinetics().set(kinetics::parameters::tst);
                        setups.emplace_back(std::move(setup));
                    }
                }
            }

            return setups;
        }
    }

    Campaign rate_sensitivity()
    {
        Campaign campaign;
        campaign.name = "sensitivity test (TST)";
        campaign.seed = "ecc5a451-fe78db88-24ac533e-9e219cd5-a0b71b23-efcc8525-94b3c53c-aa554d81";
        campaign.replicate_count = 20;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = modulation_scan();
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
    }

    Campaign bifurcation_radius()
    {
        Campaign campaign;
        campaign.name = "bifurcation radius";
        campaign.seed = "ecb3fdf8-c7aee8e8-f2c709c2-125e82b0-7c8c8f25-c0e7ddef-9880f432-79e4f8f8";
        campaign.replicate_count = 40;
        campaign.postprocessor = dealloying::postprocess::summarize_regimes;
        campaign.setups = internal_cavity_scan(
            BoxSizePreset::passivation,
            { 5_mV },
            { 0.07, 0.10, 0.15, 0.20, 0.25, 0.30, 0.35, 0.40 });
        campaign.analysis_plan = plan::regime_outcome;

        return campaign;
    }
}
