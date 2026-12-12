#include "pch.h"
#include "geometry.h"


using namespace lattice;

double studies::dealloying::kinetics::gtc::distance_weight(Distance separation, Distance d_nn, double width)
{
    physics::validate<physics::Domain::positive>(width);
    d_nn.validate<physics::Domain::positive>();
    const double scaled{ ((separation - d_nn) / (width * d_nn)).value() };
    return std::exp(-scaled * scaled);
}

double studies::dealloying::kinetics::gtc::effective_coordination(Position const& position,
    std::span<Position const> supports, Distance d_nn, double width)
{
    double result{};
    for (auto const& support : supports)
        result += distance_weight((position - support).norm(), d_nn, width);
    return result;
}

