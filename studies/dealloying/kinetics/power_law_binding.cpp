#include "pch.h"
#include "power_law_binding.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <stdexcept>

using namespace physics::unit::literals;
using chemistry::Element;
using physics::quantity::Energy;
using namespace study::dealloying::kinetics;

namespace study::dealloying::kinetics::power_law_binding
{
    using enum chemistry::Element;

    Energy dimer_bond_energy(Element element)
    {
        switch (element)
        {
            case Al: return 1.609_eV;
            case Ca: return 0.873_eV;
            case Ni: return 2.107_eV;
            case Cu: return 1.656_eV;
            case Sr: return 0.816_eV;
            case Rh: return 2.728_eV;
            case Pd: return 1.846_eV;
            case Ag: return 1.400_eV;
            case Yb: return 0.759_eV;
            case Ir: return 3.293_eV;
            case Pt: return 2.771_eV;
            case Au: return 1.808_eV;
            case Pb: return 0.963_eV;
            default:
                throw std::logic_error{
                    std::format("dimer bond energy not defined for {}", symbol(element))
                };
        }
    }

    double coordination_exponent(Element element)
    {
        switch (element)
        {
            case Ag: return 0.32;
            case Cu: return 0.27;
            case Au: return 0.25;
            default:
                throw std::logic_error{
                    std::format("coordination exponent not defined for {}", symbol(element))
                };
        }
    }

}

physics::quantity::Energy power_law_binding::energy(Element element, double coordination)
{
    return power_law_binding::dimer_bond_energy(element) *
           std::pow(coordination, power_law_binding::coordination_exponent(element));
}

Energy power_law_binding::barrier(Element element, double initial, double saddle)
{
    return std::max<Energy>(Energy{}, energy(element, initial) - energy(element, saddle));
}

std::string power_law_binding::settings(std::span<const Element> elements)
{
    std::string text;
    for (auto const element : elements)
        std::format_to(std::back_inserter(text), "{}: coefficient = {:meV}; exponent = {}\n",
            element, power_law_binding::dimer_bond_energy(element),
            power_law_binding::coordination_exponent(element));
    return text;
}
