#pragma once
#include "dealloying/types.h"
#include "chemistry/element.h"
#include <span>
#include <string>

namespace study::dealloying::kinetics::power_law_binding
{
    // Positive binding energy C_M n^a; shared by both diffusion-saddle models.
    Energy energy(chemistry::Element, double coordination);
    Energy barrier(chemistry::Element, double initial, double saddle);
    std::string settings(std::span<const chemistry::Element>);
}
