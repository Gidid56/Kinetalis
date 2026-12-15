#include "pch.h"
#include "rate_law.h"
#include "lateral.h"
#include "zgb.h"

namespace study::catalysis
{
    Kinetics::Kinetics() : Kinetics{rate_law::oxidation} {}

    AdsorptionKinetics::AdsorptionKinetics() : AdsorptionKinetics{rate_law::adsorption} {}

    LateralKinetics::LateralKinetics()
        : LateralKinetics{AdsorptionKinetics{}, rate_law::lateral_interaction} {}

    template <bool pdo>
    OxideKinetics<pdo>::OxideKinetics() : OxideKinetics{rate_law::oxide_reference<pdo>} {}

    template OxideKinetics<false>::OxideKinetics();
    template OxideKinetics<true>::OxideKinetics();

    Kinetics zgb_kinetics(physics::Fraction y)
    {
        return Kinetics{rate_law::zgb(y)};
    }
}
