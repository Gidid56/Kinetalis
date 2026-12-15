#include "pch.h"
#include "parameters.h"
#include "lateral.h"
#include "zgb.h"

namespace study::catalysis
{
    Kinetics::Kinetics() : Kinetics{rate_law::oxidation} {}

    AdsorptionKinetics::AdsorptionKinetics() : AdsorptionKinetics{rate_law::adsorption} {}

    LateralKinetics::LateralKinetics()
        : LateralKinetics{rate_law::lateral} {}

    template <bool pdo>
    OxideKinetics<pdo>::OxideKinetics() : OxideKinetics{rate_law::oxide_reference<pdo>} {}

    template OxideKinetics<false>::OxideKinetics();
    template OxideKinetics<true>::OxideKinetics();

    ZGBKinetics::ZGBKinetics(physics::Fraction y) : Kinetics{rate_law::zgb(y)} {}
}
