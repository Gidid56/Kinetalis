#include "schematics.h"
#include <memory>
#include <vector>

namespace studies::catalysis::schematics
{
    microstate::Molecules species()
    {
        using namespace physics::unit::literals;
        using namespace lattice;
        using namespace microstate;
        namespace library = chemistry::species;

        auto definitions = std::make_shared<molecule::SpeciesTable const>(
            std::vector{library::CO(), library::O(), library::H(), library::H2(),
                library::O2(), library::N2(), library::CO2(), library::OH(),
                library::H2O(), library::CH4()});
        Molecules state{Specification{
            .unit_cell = UnitCell::conventional<Bravais::cP>(600_pm),
            .scale = Parameters{3600_pm, 3600_pm, 600_pm}
        }, definitions};
        state.set_label("Molecular species schematic");
        std::size_t index{};
        for (auto site : state.sites())
            state.set_species(site.index(), static_cast<molecule::SpeciesId>(index++ % (definitions->size() + 1)));
        return state;
    }
}
