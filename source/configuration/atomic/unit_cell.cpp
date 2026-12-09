#include "pch.h"
#include "unit_cell.h"

std::format_context::iterator
std::formatter<configuration::atomic::UnitCell>::format(configuration::atomic::UnitCell const& unitcell, std::format_context& context) const
{
    auto out{ context.out() };
    out = std::format_to(out, "lattice vectors\n");

    context.advance_to(out);
    out = std::formatter<lattice::Basis>::format(unitcell.vectors(), context);

    out = std::format_to(out, "\n\tbasis sites\n");

    for (auto const& [site, atom] : unitcell.sites())
        out = std::format_to(out, "{:>4} {:5.3g}\n", std::format("{}", atom), site);

    out =
        std::format_to(out, "\nNearest neighbor distance {:nm}\n", unitcell.nearest_neighbor_distance());

    return out;
}
