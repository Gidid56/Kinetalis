#pragma once
#include "config.h"

#include <array>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace physics
{
    enum class Prefix : Exponent
    {
        quetta = 30,
        ronna = 27,
        yotta = 24,
        zetta = 21,
        exa = 18,
        peta = 15,
        tera = 12,
        giga = 9,
        mega = 6,
        kilo = 3,
        hecto = 2,
        deca = 1,
        none = 0,
        deci = -1,
        centi = -2,
        milli = -3,
        micro = -6,
        nano = -9,
        pico = -12,
        femto = -15,
        atto = -18,
        zepto = -21,
        yocto = -24,
        ronto = -27,
        quecto = -30,
    };

    namespace prefix
    {
        constexpr long double factor(Prefix prefix)
        {
            switch (prefix)
            {
                using enum Prefix;
                case quetta: return 1E30L;
                case ronna: return 1E27L;
                case yotta: return 1E24L;
                case zetta: return 1E21L;
                case exa: return 1E18L;
                case peta: return 1E15L;
                case tera: return 1E12L;
                case giga: return 1E9L;
                case mega: return 1E6L;
                case kilo: return 1E3L;
                case hecto: return 1E2L;
                case deca: return 1E1L;
                case none: return 1E0L;
                case deci: return 1E-1L;
                case centi: return 1E-2L;
                case milli: return 1E-3L;
                case micro: return 1E-6L;
                case nano: return 1E-9L;
                case pico: return 1E-12L;
                case femto: return 1E-15L;
                case atto: return 1E-18L;
                case zepto: return 1E-21L;
                case yocto: return 1E-24L;
                case ronto: return 1E-27L;
                case quecto: return 1E-30L;
            }
            throw std::invalid_argument{ "Invalid SI prefix." };
        }

        using enum Prefix;

        constexpr std::string_view symbol(Prefix prefix)
        {
            switch (prefix)
            {
                case quetta: return "Q";
                case ronna: return "R";
                case yotta: return "Y";
                case zetta: return "Z";
                case exa: return "E";
                case peta: return "P";
                case tera: return "T";
                case giga: return "G";
                case mega: return "M";
                case kilo: return "k";
                case hecto: return "h";
                case deca: return "da";

                case deci: return "d";
                case centi: return "c";
                case milli: return "m";
                case micro: return "\u00B5"; // micro sign
                case nano: return "n";
                case pico: return "p";
                case femto: return "f";
                case atto: return "a";
                case zepto: return "z";
                case yocto: return "y";
                case ronto: return "r";
                case quecto: return "q";

                default: return {};
            }
        }

        constexpr std::string_view ascii_symbol(Prefix prefix)
        {
            switch (prefix)
            {
                case micro: return "u";
                default: return {};
            }
        }

        inline constexpr std::array values = {
            quetta,
            ronna,
            yotta,
            zetta,
            exa,
            peta,
            tera,
            giga,
            mega,
            kilo,
            hecto,
            deca,
            deci,
            centi,
            milli,
            micro,
            nano,
            pico,
            femto,
            atto,
            zepto,
            yocto,
            ronto,
            quecto,
        };
    }
}
