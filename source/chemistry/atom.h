#pragma once
#include <string>
#include "element.h"
#include "physics/physics.h"

#include <cstdint>
#include <format>
#include <iterator>
#include <numbers>
#include <optional>

namespace chemistry::atom
{
    using namespace physics::unit::literals;
    using Radius = physics::quantity::Length;
    using physics::quantity::Volume;

    using enum Element;
    using Charge = std::int8_t;

    // Atom is defined by an element and charge
    // [Element] is a 1-byte enum with its value equal to the proton number
    // [Charge] is a 1-byte signed integer as a multiple of the elementary charge
    // Fractional charges are not allowed
    // The purpose of the charge is mainly to correctly display the radius of ions
    // and to distinguish differently charged ions in a simulation
    //
    // Atomic data originate from resources/codegen/chemistry.xlsx.
    //
    struct Atom
    {
        Element element{ Element::none };
        Charge charge{ 0 };

        constexpr std::optional<Radius> ionic_radius() const
        {
            switch (charge)
            {
                case -3: {
                    switch (element)
                    {
                        case N: return 132_pm;
                    }
                }
                break;

                case -2: {
                    switch (element)
                    {
                        case O: return 126_pm;
                        case S: return 170_pm;
                        case Se: return 184_pm;
                        case Te: return 207_pm;
                    }
                }
                break;

                case -1: {
                    switch (element)
                    {
                        case H: return 208_pm;
                        case F: return 119_pm;
                        case Cl: return 181_pm;
                        case Br: return 182_pm;
                        case I: return 206_pm;
                    }
                }
                break;

                case 1: {
                    switch (element)
                    {
                        case H: return 4_pm;
                        case Li: return 90_pm;
                        case Na: return 116_pm;
                        case K: return 152_pm;
                        case Cu: return 91_pm;
                        case Rb: return 166_pm;
                        case Pd: return 73_pm;
                        case Ag: return 129_pm;
                        case Cs: return 167_pm;
                        case Au: return 151_pm;
                        case Hg: return 133_pm;
                        case Tl: return 164_pm;
                        case Fr: return 194_pm;
                    }
                }
                break;

                case 2: {
                    switch (element)
                    {
                        case Be: return 59_pm;
                        case Mg: return 86_pm;
                        case Ca: return 114_pm;
                        case Ti: return 100_pm;
                        case V: return 93_pm;
                        case Cr: return 87_pm;
                        case Mn: return 81_pm;
                        case Fe: return 75_pm;
                        case Co: return 79_pm;
                        case Ni: return 83_pm;
                        case Cu: return 87_pm;
                        case Zn: return 88_pm;
                        case Ge: return 87_pm;
                        case Sr: return 132_pm;
                        case Pd: return 100_pm;
                        case Ag: return 108_pm;
                        case Cd: return 109_pm;
                        case Ba: return 149_pm;
                        case Nd: return 143_pm;
                        case Sm: return 136_pm;
                        case Eu: return 131_pm;
                        case Dy: return 121_pm;
                        case Tm: return 117_pm;
                        case Yb: return 116_pm;
                        case Pt: return 94_pm;
                        case Hg: return 116_pm;
                        case Pb: return 133_pm;
                        case Ra: return 162_pm;
                        case Np: return 124_pm;
                        case Am: return 140_pm;
                    }
                }
                break;

                case 3: {
                    switch (element)
                    {
                        case B: return 41_pm;
                        case N: return 30_pm;
                        case Al: return 67.5_pm;
                        case P: return 58_pm;
                        case Sc: return 88.5_pm;
                        case Ti: return 81_pm;
                        case V: return 78_pm;
                        case Cr: return 75.5_pm;
                        case Mn: return 72_pm;
                        case Fe: return 69_pm;
                        case Co: return 68.5_pm;
                        case Ni: return 70_pm;
                        case Cu: return 68_pm;
                        case Ga: return 76_pm;
                        case As: return 72_pm;
                        case Br: return 73_pm;
                        case Y: return 104_pm;
                        case Nb: return 86_pm;
                        case Mo: return 83_pm;
                        case Ru: return 82_pm;
                        case Rh: return 80.5_pm;
                        case Pd: return 90_pm;
                        case Ag: return 89_pm;
                        case In: return 94_pm;
                        case Sb: return 90_pm;
                        case La: return 117.2_pm;
                        case Ce: return 115_pm;
                        case Pr: return 113_pm;
                        case Nd: return 112.3_pm;
                        case Pm: return 111_pm;
                        case Sm: return 109.8_pm;
                        case Eu: return 108.7_pm;
                        case Gd: return 107.8_pm;
                        case Tb: return 106.3_pm;
                        case Dy: return 105.2_pm;
                        case Ho: return 104.1_pm;
                        case Er: return 103_pm;
                        case Tm: return 102_pm;
                        case Yb: return 100.8_pm;
                        case Lu: return 100.1_pm;
                        case Ta: return 86_pm;
                        case Ir: return 82_pm;
                        case Au: return 99_pm;
                        case Tl: return 102.5_pm;
                        case Bi: return 117_pm;
                        case Ac: return 126_pm;
                        case Pa: return 116_pm;
                        case U: return 116.5_pm;
                        case Np: return 115_pm;
                        case Pu: return 114_pm;
                        case Am: return 111.5_pm;
                        case Cm: return 111_pm;
                        case Bk: return 110_pm;
                        case Cf: return 109_pm;
                        case Es: return 92.8_pm;
                    }
                }
                break;

                case 4: {
                    switch (element)
                    {
                        case C: return 30_pm;
                        case Si: return 54_pm;
                        case S: return 51_pm;
                        case Ti: return 74.5_pm;
                        case V: return 72_pm;
                        case Cr: return 69_pm;
                        case Mn: return 67_pm;
                        case Fe: return 72.5_pm;
                        case Ni: return 62_pm;
                        case Ge: return 67_pm;
                        case Se: return 64_pm;
                        case Zr: return 86_pm;
                        case Nb: return 82_pm;
                        case Mo: return 79_pm;
                        case Tc: return 78.5_pm;
                        case Ru: return 76_pm;
                        case Rh: return 74_pm;
                        case Pd: return 75.5_pm;
                        case Sn: return 83_pm;
                        case Te: return 111_pm;
                        case Ce: return 101_pm;
                        case Pr: return 99_pm;
                        case Tb: return 90_pm;
                        case Hf: return 85_pm;
                        case Ta: return 82_pm;
                        case W: return 80_pm;
                        case Re: return 77_pm;
                        case Os: return 77_pm;
                        case Ir: return 76.5_pm;
                        case Pt: return 76.5_pm;
                        case Pb: return 91.5_pm;
                        case Po: return 108_pm;
                        case Th: return 108_pm;
                        case Pa: return 104_pm;
                        case U: return 103_pm;
                        case Np: return 101_pm;
                        case Pu: return 100_pm;
                        case Am: return 99_pm;
                        case Cm: return 99_pm;
                        case Bk: return 97_pm;
                        case Cf: return 96.1_pm;
                    }
                }
                break;

                case 5: {
                    switch (element)
                    {
                        case N: return 27_pm;
                        case P: return 52_pm;
                        case Cl: return 26_pm;
                        case V: return 68_pm;
                        case Cr: return 63_pm;
                        case Mn: return 47_pm;
                        case As: return 60_pm;
                        case Br: return 45_pm;
                        case Nb: return 78_pm;
                        case Mo: return 75_pm;
                        case Tc: return 74_pm;
                        case Ru: return 70.5_pm;
                        case Rh: return 69_pm;
                        case Sb: return 74_pm;
                        case I: return 109_pm;
                        case Ta: return 78_pm;
                        case W: return 76_pm;
                        case Re: return 72_pm;
                        case Os: return 71.5_pm;
                        case Ir: return 71_pm;
                        case Pt: return 71_pm;
                        case Au: return 71_pm;
                        case Bi: return 90_pm;
                        case Pa: return 92_pm;
                        case U: return 90_pm;
                        case Np: return 89_pm;
                        case Pu: return 88_pm;
                    }
                }
                break;

                case 6: {
                    switch (element)
                    {
                        case S: return 43_pm;
                        case Cr: return 58_pm;
                        case Mn: return 39.5_pm;
                        case Fe: return 39_pm;
                        case Se: return 56_pm;
                        case Mo: return 73_pm;
                        case Te: return 70_pm;
                        case W: return 74_pm;
                        case Re: return 69_pm;
                        case Os: return 68.5_pm;
                        case Po: return 81_pm;
                        case U: return 87_pm;
                        case Np: return 86_pm;
                        case Pu: return 85_pm;
                    }
                }
                break;

                case 7: {
                    switch (element)
                    {
                        case F: return 22_pm;
                        case Cl: return 41_pm;
                        case Mn: return 60_pm;
                        case Br: return 53_pm;
                        case Tc: return 70_pm;
                        case Ru: return 52_pm;
                        case I: return 67_pm;
                        case Re: return 67_pm;
                        case Os: return 66.5_pm;
                        case At: return 76_pm;
                        case Np: return 85_pm;
                    }
                }
                break;

                case 8: {
                    switch (element)
                    {
                        case Ru: return 50_pm;
                        case Xe: return 62_pm;
                        case Os: return 53_pm;
                    }
                }
                break;
            }
            return {};
        }

        constexpr std::optional<Radius> metallic_radius() const
        {
            switch (element)
            {
                case Li: return 152_pm;
                case Be: return 112_pm;

                case Na: return 186_pm;
                case Mg: return 160_pm;
                case Al: return 143_pm;

                case K: return 227_pm;
                case Ca: return 197_pm;
                case Sc: return 162_pm;
                case Ti: return 147_pm;
                case V: return 134_pm;
                case Cr: return 128_pm;
                case Mn: return 127_pm;
                case Fe: return 126_pm;
                case Co: return 125_pm;
                case Ni: return 124_pm;
                case Cu: return 128_pm;
                case Zn: return 134_pm;
                case Ga: return 135_pm;

                case Rb: return 248_pm;
                case Sr: return 215_pm;
                case Y: return 180_pm;
                case Zr: return 160_pm;
                case Nb: return 146_pm;
                case Mo: return 139_pm;
                case Tc: return 136_pm;
                case Ru: return 134_pm;
                case Rh: return 134_pm;
                case Pd: return 137_pm;
                case Ag: return 144_pm;
                case Cd: return 151_pm;
                case In: return 167_pm;

                case Cs: return 265_pm;
                case Ba: return 222_pm;
                case La: return 187_pm;
                case Ce: return 181.8_pm;
                case Pr: return 182.4_pm;
                case Nd: return 181.4_pm;
                case Pm: return 183.4_pm;
                case Sm: return 180.4_pm;
                case Eu: return 180.4_pm;
                case Gd: return 180.4_pm;
                case Tb: return 177.3_pm;
                case Dy: return 178.1_pm;
                case Ho: return 176.2_pm;
                case Er: return 176.1_pm;
                case Tm: return 175.9_pm;
                case Yb: return 176_pm;
                case Lu: return 173.8_pm;
                case Hf: return 159_pm;
                case Ta: return 146_pm;
                case W: return 139_pm;
                case Re: return 137_pm;
                case Os: return 135_pm;
                case Ir: return 135.5_pm;
                case Pt: return 138.5_pm;
                case Au: return 144_pm;
                case Hg: return 151_pm;
                case Tl: return 170_pm;
                case Pb: return 175_pm;
                case Bi: return 156_pm;
                case Po: return 168_pm;

                case Th: return 179_pm;
                case Pa: return 163_pm;
                case U: return 156_pm;
                case Np: return 155_pm;
                case Pu: return 159_pm;
                case Am: return 173_pm;
                case Cm: return 174_pm;
                case Bk: return 170_pm;
                case Cf: return 186_pm;
                case Es: return 186_pm;
            }
            return {};
        }

        constexpr std::optional<Radius> van_der_waals_radius() const
        {
            switch (element)
            {
                case H: return 120_pm;
                case He: return 140_pm;
                case Li: return 182_pm;
                case Be: return 153_pm;
                case B: return 192_pm;
                case C: return 170_pm;
                case N: return 155_pm;
                case O: return 152_pm;
                case F: return 147_pm;
                case Ne: return 154_pm;
                case Na: return 227_pm;
                case Mg: return 173_pm;
                case Al: return 184_pm;
                case Si: return 210_pm;
                case P: return 180_pm;
                case S: return 180_pm;
                case Cl: return 175_pm;
                case Ar: return 188_pm;
                case K: return 275_pm;
                case Ca: return 231_pm;
                case Sc: return 211_pm;

                case Ni: return 163_pm;
                case Cu: return 140_pm;
                case Zn: return 139_pm;
                case Ga: return 187_pm;
                case Ge: return 211_pm;
                case As: return 185_pm;
                case Se: return 190_pm;
                case Br: return 185_pm;
                case Kr: return 202_pm;
                case Rb: return 303_pm;
                case Sr: return 249_pm;

                case Pd: return 163_pm;
                case Ag: return 172_pm;
                case Cd: return 158_pm;
                case In: return 193_pm;
                case Sn: return 217_pm;
                case Sb: return 206_pm;
                case Te: return 206_pm;
                case I: return 198_pm;
                case Xe: return 216_pm;
                case Cs: return 343_pm;
                case Ba: return 268_pm;

                case Pt: return 175_pm;
                case Au: return 166_pm;
                case Hg: return 155_pm;
                case Tl: return 196_pm;
                case Pb: return 202_pm;
                case Bi: return 207_pm;
                case Po: return 197_pm;
                case At: return 202_pm;
                case Rn: return 220_pm;
                case Fr: return 348_pm;
                case Ra: return 283_pm;

                case U: return 186_pm;
            }
            return {};
        }

        constexpr std::optional<Radius> neutral_radius() const
        {
            if (element == Element::none)
                return std::nullopt;
            if (is_metal(element))
                return metallic_radius();
            return van_der_waals_radius();
        }

        static constexpr Radius default_display_radius{ 100_pm };

        constexpr Radius display_radius() const
        {
            if (element == Element::none)
                return Radius{};

            if (charge != 0)
                if (auto radius{ ionic_radius() })
                    return *radius;

            if (auto radius{ neutral_radius() })
                return *radius;

            return default_display_radius;
        }

        constexpr Volume display_volume() const
        {
            return physics::Ratio{ 4. / 3. } * physics::constant::pi * math::cube(display_radius());
        }

        constexpr auto operator<=>(Atom const&) const = default;
    };
}

namespace chemistry { using atom::Atom; }

template <>
struct std::formatter<chemistry::Atom> : public std::formatter<chemistry::Element>
{
    template <class FormatContext_>
    auto format(chemistry::Atom atom, FormatContext_& context) const
    {
        switch (format_)
        {
            default:
            case Format::symbol:
                return std::format_to(
                    context.out(),
                    "{}{}{}",
                    symbol(atom.element),
                    abs(atom.charge) > 1 ? std::to_string(abs(atom.charge)) : "",
                    symbol(math::Sign{ math::sign(atom.charge) }));

            case Format::name:
                return std::format_to(
                    context.out(),
                    "{} (charge {})",
                    name(atom.element),
                    atom.charge);
        }
    }
};
