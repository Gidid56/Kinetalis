#include "physics/physics.h"
#include "physics/equations/magnetism.h"

#include <boost/ut.hpp>

#include <cmath>
#include <format>
#include <string>
#include <type_traits>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using namespace physics;
    using namespace physics::constant::symbols;
    using namespace physics::quantity;
    using namespace physics::unit::literals;

    template <class T_>
    using RemoveCVRef = std::remove_cvref_t<T_>;

    static_assert(std::same_as<RemoveCVRef<decltype(nu_Cs)>, Frequency>);
    static_assert(std::same_as<RemoveCVRef<decltype(c)>, Speed>);
    static_assert(std::same_as<RemoveCVRef<decltype(h)>, Quantity<dimension::Action, Reference::none, Domain::non_negative>>);
    static_assert(std::same_as<RemoveCVRef<decltype(e)>, Quantity<dimension::ElectricCharge, Reference::none, Domain::non_negative>>);
    static_assert(std::same_as<RemoveCVRef<decltype(k_B)>, Quantity<dimension::Entropy, Reference::none, Domain::non_negative>>);
    static_assert(std::same_as<RemoveCVRef<decltype(N_A)>, Quantity<decltype(-dimension::AmountOfSubstance{}), Reference::none, Domain::non_negative>>);
    static_assert(std::same_as<RemoveCVRef<decltype(K_cd)>, LuminousEfficacy>);
    static_assert(std::same_as<RemoveCVRef<decltype(m_e)>, Mass>);
    static_assert(std::same_as<RemoveCVRef<decltype(constant::full_turn)>, AngleMagnitude>);
    static_assert(decltype(c)::reference_value == Reference::none);
    static_assert(decltype(h)::reference_value == Reference::none);
    static_assert(decltype(k_B)::reference_value == Reference::none);
    static_assert(decltype(e)::reference_value == Reference::none);
    static_assert(decltype(N_A)::reference_value == Reference::none);
    static_assert(alpha == 7.297'352'564'3E-3_ratio);
    static_assert(g_e == -2.002'319'304'360'92_factor);
    static_assert(decltype(c)::domain_value == Domain::non_negative);
    static_assert(decltype(h)::domain_value == Domain::non_negative);
    static_assert(decltype(e)::domain_value == Domain::non_negative);
    static_assert(decltype(k_B)::domain_value == Domain::non_negative);
    static_assert(decltype(N_A)::domain_value == Domain::non_negative);
    static_assert(decltype(G)::domain_value == Domain::non_negative);
    static_assert(decltype(G)::reference_value == Reference::none);
    static_assert(dimension::IsSame<typename decltype(G)::dimension_type,
        decltype(dimension::Volume{} - dimension::Mass{} - dimension::Time{}.power<2>())>);
    static_assert(decltype(epsilon_0)::domain_value == Domain::non_negative);
    static_assert(decltype(mu_0)::domain_value == Domain::non_negative);
    static_assert(decltype(sigma)::domain_value == Domain::non_negative);
    static_assert(c.value() > 0.0 and h.value() > 0.0 and e.value() > 0.0);
    static_assert(k_B.value() > 0.0 and N_A.value() > 0.0 and G.value() > 0.0);
    static_assert(epsilon_0.value() > 0.0 and mu_0.value() > 0.0 and sigma.value() > 0.0);
    static_assert(std::same_as<std::remove_cvref_t<decltype(pi)>, Ratio>);
    static_assert(g_e.value() < 0.0);

    ut::suite<"physics.constants"> constant_tests = [] {
        "SI defining constants expose useful quantity types"_test = [] {
            static_assert(IsLike<decltype(c), Velocity >,
                "speed of light should be velocity");
            static_assert(
                IsLike<decltype(h), Action>,
                "Planck constant should be action");
            static_assert(
                IsLike<decltype(e), ElectricCharge>,
                "elementary charge should be electric charge");
            static_assert(
                IsLike<decltype(k_B), Entropy>,
                "Boltzmann constant should be energy per temperature");

            ut::expect(ut::eq(299'792'458.0, c.value()));
            ut::expect(ut::eq(6.626'070'15E-34, h.value()));
            ut::expect(ut::eq(1.602'176'634E-19, e.value()));
        };

        "derived constants retain the expected dimensions"_test = [] {
            static_assert(
                IsLike<decltype(hbar), AngularMomentum>);
            static_assert(
                IsLike<decltype(mu_B), MagneticMoment>);
            static_assert(dimension::IsSame<typename decltype(F)::dimension_type,
                decltype(dimension::ElectricCharge{} - dimension::AmountOfSubstance{})>);
            static_assert(dimension::IsSame<typename decltype(k_J)::dimension_type,
                decltype(dimension::Frequency{} - dimension::ElectricPotential{})>);
            static_assert(dimension::IsSame<typename decltype(k_e)::dimension_type,
                decltype(-dimension::Permittivity{})>);
            static_assert(
                dimension::IsSame<typename decltype(sigma)::dimension_type, decltype(dimension::Intensity{} - dimension::Temperature{}.power<4>())>);

            ut::expect(ut::eq(h.value(), (hbar * constant::full_turn).value()))
                << "hbar * full turn should recover h";
            ut::expect(ut::eq(F.value(), (N_A * e).value()))
                << "Faraday constant identity";
            ut::expect(ut::eq(R.value(), (N_A * k_B).value()))
                << "molar gas constant identity";
        };

        "Zeeman energy converts magnetic moment and tesla to energy"_test = [] {
            constexpr auto energy = equations::magnetism::zeeman_energy(mu_B, 1_T);
            static_assert(std::same_as<std::remove_cvref_t<decltype(energy)>, Energy>);
            const auto in_meV = (energy / Energy{1_meV}).value();
            ut::expect(std::abs(in_meV - 0.057883818) < 1.e-9);
            ut::expect(equations::magnetism::zeeman_energy(mu_B, -1_T) == -energy);
            ut::expect(equations::magnetism::zeeman_energy(mu_B, 0_T) == Energy{});
        };

        "constants work directly in calculations"_test = [] {
            const auto rest_energy{ 1_kg * c * c };
            const auto photon_energy{ h * 500_THz };

            static_assert(
                IsLike<decltype(rest_energy), Energy>);
            static_assert(
                IsLike<decltype(photon_energy), Energy>);

            ut::expect(
                ut::eq(
                    std::string{ "8.988e+16 J" },
                    std::format("{:J;.3e}", rest_energy)));

            ut::expect(
                ut::eq(
                    std::string{ "2.067834 eV" },
                    std::format("{:eV;.6f}", photon_energy)));
        };

        "descriptive names are aliases of symbol names"_test = [] {
            ut::expect(ut::eq(F.value(), constant::faraday.value()));
            ut::expect(ut::eq(hbar.value(), constant::reduced_planck.value()));
            ut::expect(ut::eq(mu_B.value(), constant::bohr_magneton.value()));
            ut::expect(ut::eq(sigma.value(), constant::stefan_boltzmann.value()));
        };
    };
}
