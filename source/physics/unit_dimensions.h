#pragma once
#include <cstddef>
#include "dimensions.h"
#include "units.h"

#include <stdexcept>

namespace physics::unit::dimension
{
    template <Unit unit>
    consteval auto get()
    {
        if constexpr (unit == Unit::none)
            return Dimensionless{};

        // Base units
        else if constexpr (unit == Unit::second)
            return physics::dimension::Time{};
        else if constexpr (unit == Unit::meter)
            return physics::dimension::Length{};
        else if constexpr (unit == Unit::gram)
            return physics::dimension::Mass{};
        else if constexpr (unit == Unit::ampere)
            return physics::dimension::ElectricCurrent{};
        else if constexpr (unit == Unit::kelvin)
            return physics::dimension::Temperature{};
        else if constexpr (unit == Unit::mole)
            return physics::dimension::AmountOfSubstance{};
        else if constexpr (unit == Unit::candela)
            return physics::dimension::LuminousIntensity{};
        else if constexpr (unit == Unit::radian)
            return physics::dimension::Angle{};

        // Derived SI units
        else if constexpr (unit == Unit::steradian)
            return physics::dimension::SolidAngle{};
        else if constexpr (unit == Unit::hertz)
            return physics::dimension::Frequency{};
        else if constexpr (unit == Unit::newton)
            return physics::dimension::Force{};
        else if constexpr (unit == Unit::pascal)
            return physics::dimension::Pressure{};
        else if constexpr (unit == Unit::joule)
            return physics::dimension::Energy{};
        else if constexpr (unit == Unit::watt)
            return physics::dimension::Power{};
        else if constexpr (unit == Unit::coulomb)
            return physics::dimension::ElectricCharge{};
        else if constexpr (unit == Unit::volt)
            return physics::dimension::ElectricPotential{};
        else if constexpr (unit == Unit::farad)
            return physics::dimension::Capacitance{};
        else if constexpr (unit == Unit::ohm)
            return physics::dimension::ElectricalResistance{};
        else if constexpr (unit == Unit::siemens)
            return physics::dimension::ElectricalConductance{};
        else if constexpr (unit == Unit::weber)
            return physics::dimension::MagneticFlux{};
        else if constexpr (unit == Unit::tesla)
            return physics::dimension::MagneticFluxDensity{};
        else if constexpr (unit == Unit::henry)
            return physics::dimension::Inductance{};
        else if constexpr (unit == Unit::degree_celsius)
            return physics::dimension::Temperature{};
        else if constexpr (unit == Unit::lumen)
            return physics::dimension::LuminousFlux{};
        else if constexpr (unit == Unit::lux)
            return physics::dimension::Illuminance{};
        else if constexpr (unit == Unit::becquerel)
            return physics::dimension::Frequency{};
        else if constexpr (unit == Unit::gray)
            return physics::dimension::SpecificEnergy{};
        else if constexpr (unit == Unit::sievert)
            return physics::dimension::SpecificEnergy{};
        else if constexpr (unit == Unit::katal)
            return physics::dimension::CatalyticActivity{};

        // Time
        else if constexpr (unit == Unit::minute)
            return physics::dimension::Time{};
        else if constexpr (unit == Unit::hour)
            return physics::dimension::Time{};
        else if constexpr (unit == Unit::day)
            return physics::dimension::Time{};

        // Angle
        else if constexpr (unit == Unit::degree)
            return physics::dimension::Angle{};
        else if constexpr (unit == Unit::turn)
            return physics::dimension::Angle{};
        else if constexpr (unit == Unit::arcminute)
            return physics::dimension::Angle{};
        else if constexpr (unit == Unit::arcsecond)
            return physics::dimension::Angle{};

        // Length
        else if constexpr (unit == Unit::angstrom)
            return physics::dimension::Length{};
        else if constexpr (unit == Unit::astronomical_unit)
            return physics::dimension::Length{};
        else if constexpr (unit == Unit::nautical_mile)
            return physics::dimension::Length{};

        // Area
        else if constexpr (unit == Unit::are)
            return physics::dimension::Area{};
        else if constexpr (unit == Unit::hectare)
            return physics::dimension::Area{};
        else if constexpr (unit == Unit::barn)
            return physics::dimension::Area{};

        // Volume
        else if constexpr (unit == Unit::liter)
            return physics::dimension::Volume{};

        // Mass
        else if constexpr (unit == Unit::tonne)
            return physics::dimension::Mass{};
        else if constexpr (unit == Unit::dalton)
            return physics::dimension::Mass{};

        // Velocity and acceleration
        else if constexpr (unit == Unit::knot)
            return physics::dimension::Velocity{};
        else if constexpr (unit == Unit::gal)
            return physics::dimension::Acceleration{};

        // Mechanical
        else if constexpr (unit == Unit::bar)
            return physics::dimension::Pressure{};
        else if constexpr (unit == Unit::calorie)
            return physics::dimension::Energy{};
        else if constexpr (unit == Unit::electronvolt)
            return physics::dimension::Energy{};
        else if constexpr (unit == Unit::var)
            return physics::dimension::Power{};

        // Dimensionless
        else if constexpr (unit == Unit::neper)
            return Dimensionless{};
        else if constexpr (unit == Unit::bel)
            return Dimensionless{};
        else if constexpr (unit == Unit::percent)
            return Dimensionless{};
        else if constexpr (unit == Unit::ppm)
            return Dimensionless{};

        else
            static_assert(false, "invalid unit");
    }
    constexpr Dimensions<>::Representation representation(Unit unit)
    {
        switch (unit)
        {
            case Unit::none: return get<Unit::none>().representation();

            case Unit::second: return get<Unit::second>().representation();
            case Unit::meter: return get<Unit::meter>().representation();
            case Unit::gram: return get<Unit::gram>().representation();
            case Unit::ampere: return get<Unit::ampere>().representation();
            case Unit::mole: return get<Unit::mole>().representation();
            case Unit::kelvin: return get<Unit::kelvin>().representation();
            case Unit::candela: return get<Unit::candela>().representation();

            case Unit::radian: return get<Unit::radian>().representation();
            case Unit::steradian: return get<Unit::steradian>().representation();

            case Unit::hertz: return get<Unit::hertz>().representation();
            case Unit::newton: return get<Unit::newton>().representation();
            case Unit::pascal: return get<Unit::pascal>().representation();
            case Unit::joule: return get<Unit::joule>().representation();
            case Unit::watt: return get<Unit::watt>().representation();
            case Unit::coulomb: return get<Unit::coulomb>().representation();
            case Unit::volt: return get<Unit::volt>().representation();
            case Unit::farad: return get<Unit::farad>().representation();
            case Unit::ohm: return get<Unit::ohm>().representation();
            case Unit::siemens: return get<Unit::siemens>().representation();
            case Unit::weber: return get<Unit::weber>().representation();
            case Unit::tesla: return get<Unit::tesla>().representation();
            case Unit::henry: return get<Unit::henry>().representation();
            case Unit::degree_celsius: return get<Unit::degree_celsius>().representation();
            case Unit::lumen: return get<Unit::lumen>().representation();
            case Unit::lux: return get<Unit::lux>().representation();
            case Unit::becquerel: return get<Unit::becquerel>().representation();
            case Unit::gray: return get<Unit::gray>().representation();
            case Unit::sievert: return get<Unit::sievert>().representation();
            case Unit::katal: return get<Unit::katal>().representation();

            case Unit::minute: return get<Unit::minute>().representation();
            case Unit::hour: return get<Unit::hour>().representation();
            case Unit::day: return get<Unit::day>().representation();

            case Unit::turn: return get<Unit::turn>().representation();
            case Unit::degree: return get<Unit::degree>().representation();
            case Unit::arcminute: return get<Unit::arcminute>().representation();
            case Unit::arcsecond: return get<Unit::arcsecond>().representation();

            case Unit::are: return get<Unit::are>().representation();
            case Unit::hectare: return get<Unit::hectare>().representation();
            case Unit::barn: return get<Unit::barn>().representation();

            case Unit::liter: return get<Unit::liter>().representation();
            case Unit::tonne: return get<Unit::tonne>().representation();
            case Unit::gal: return get<Unit::gal>().representation();
            case Unit::bar: return get<Unit::bar>().representation();

            case Unit::var: return get<Unit::var>().representation();
            case Unit::calorie: return get<Unit::calorie>().representation();

            case Unit::angstrom: return get<Unit::angstrom>().representation();
            case Unit::dalton: return get<Unit::dalton>().representation();
            case Unit::electronvolt: return get<Unit::electronvolt>().representation();

            case Unit::astronomical_unit: return get<Unit::astronomical_unit>().representation();
            case Unit::nautical_mile: return get<Unit::nautical_mile>().representation();
            case Unit::knot: return get<Unit::knot>().representation();

            case Unit::neper: return get<Unit::neper>().representation();
            case Unit::bel: return get<Unit::bel>().representation();

            case Unit::percent: return get<Unit::percent>().representation();
            case Unit::ppm: return get<Unit::ppm>().representation();

            default: throw std::runtime_error{ "invalid unit" };
        }
    }

    constexpr bool contains(
        Dimensions<>::Representation const& representation,
        Dimensions<>::Representation const& required)
    {
        for (std::size_t i{}; i < representation.size(); ++i)
        {
            if (required[i] > 0 and required[i] > representation[i])
                return false;

            if (required[i] < 0 and required[i] < representation[i])
                return false;
        }

        return true;
    }

    constexpr bool contains(Dimensions<>::Representation const& representation, Unit unit)
    {
        switch (unit)
        {
            case Unit::none: return false;

            // Dimensionless units must match exactly; otherwise their zero
            // dimensions would be "contained" in every representation.
            case Unit::neper:
            case Unit::bel:
            case Unit::percent:
            case Unit::ppm: return representation == Dimensionless::representation();

            // Mechanical units may be useful even when another dimension
            // must subsequently compensate part of their representation.
            case Unit::newton:
            case Unit::pascal:
            case Unit::bar:
            case Unit::watt:
            case Unit::var: return contains(representation, physics::dimension::Mass::representation());

            case Unit::joule:
            case Unit::electronvolt:
            case Unit::calorie:
                return contains(representation, physics::dimension::Mass::representation()) or
                       contains(representation, physics::dimension::SpecificEnergy::representation());

            // Electrical units use the characteristic current exponent to
            // permit compound representations such as V/m and F/m.
            case Unit::volt:
                return contains(
                    representation,
                    physics::dimension::ElectricCurrent{}.power<-1>().representation());

            case Unit::farad:
            case Unit::siemens:
                return contains(
                    representation,
                    physics::dimension::ElectricCurrent{}.power<2>().representation());

            case Unit::ohm:
            case Unit::henry:
                return contains(
                    representation,
                    physics::dimension::ElectricCurrent{}.power<-2>().representation());

            default: return contains(representation, physics::unit::dimension::representation(unit));
        }
    }
}
