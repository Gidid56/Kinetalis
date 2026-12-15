#include "dealloying/setups/setups.h"
#include <boost/ut.hpp>
#include <stdexcept>
#include "physics/physics.h"

using physics::Fraction;

namespace ut = boost::ut;
using namespace boost::ut::literals;
using namespace physics::unit::literals;

namespace
{
    ut::suite<"dealloying.internal_cavity"> cavity_tests = [] {
        "process species are selected at compile time"_test = [] {
            using namespace study::dealloying;
            using enum chemistry::Element;
            using SilverRemoval = process::Dissolution<Ag>;
            using GoldRemoval = process::Dissolution<Au>;
            using BothRemoval = process::Dissolution<Ag, Au>;
            using BothDiffusion = process::Diffusion<Ag, Au>;
            using AnyDiffusion = process::Diffusion<>;
            static_assert(std::same_as<AnyDiffusion::Transition, kmc::transition::AnyDiffusion<chemistry::Element>>);
            static_assert(AnyDiffusion::slot_count == 12);
            static_assert(SilverRemoval::slot_count == 1 and BothRemoval::slot_count == 1);
            static_assert(BothDiffusion::slot_count == 12);
            auto setup{ setup::internal_cavity(0.25, 4_nm) };
            kinetics::LinearBondBreaking::Microstate state{ setup.create_geometry() };
            const auto source{ state.geometry().neighbors(0) };
            for (auto element : { Ag, Au, Cu, none })
            {
                state.set_occupation(source, element);
                auto site{ state.site(0) };
                ut::expect(SilverRemoval{}.is_candidate(site) == (element == Ag));
                ut::expect(GoldRemoval{}.is_candidate(site) == (element == Au));
                ut::expect(BothRemoval{}.is_candidate(site) == (element == Ag or element == Au));
                ut::expect(BothDiffusion{}.is_candidate(site) == (element == Ag or element == Au));
                ut::expect(AnyDiffusion{}.is_candidate(site) == (element != none));
            }
        };

        "invalid internal-cavity concentration and dimensions are rejected"_test = [] {
            using study::dealloying::setup::internal_cavity;
            ut::expect(ut::throws<std::domain_error>([] {
                (void)internal_cavity(Fraction{1.01}, 4_nm);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)internal_cavity(Fraction{10.0}, 4_nm);
            }));
            ut::expect(ut::throws<std::domain_error>([] {
                (void)internal_cavity(0.25, 0_nm);
            }));
        };
    };
}
