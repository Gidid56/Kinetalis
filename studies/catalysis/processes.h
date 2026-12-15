#pragma once
#include "kmc/processes.h"
#include "kmc/transition.h"
#include "microstate/molecule/molecules.h"

#include <string>
#include <string_view>

namespace study::catalysis
{
    using Microstate = microstate::Molecules;
    using SpeciesId = Microstate::SpeciesId;
    using microstate::molecule::vacant;
    inline constexpr SpeciesId co{ 1 }, oxygen{ 2 };

    namespace process
    {
        enum class Category { none, co_adsorption, oxygen_adsorption, oxidation, co_desorption,
            oxygen_desorption, co_diffusion, oxygen_diffusion, co2_adsorption };

        namespace transition = kmc::transition;

        // One slot per nearest neighbor on the square adsorption lattice.
        struct NeighborProcess
        {
            static constexpr std::size_t slot_count{ 4 };
        };

        template <class Source_, class Target_>
        struct PairTransition : transition::Pair<Source_, Target_>
        {
            static constexpr std::size_t slot_count{ NeighborProcess::slot_count };
        };

        struct COAdsorption : transition::Site<vacant, co>
        {
            static constexpr std::string_view name{"CO adsorption"};
            static constexpr auto category{ Category::co_adsorption };
            std::string settings() const { return "CO + * -> CO*"; }
        };

        struct CODesorption : transition::Site<co, vacant>
        {
            static constexpr std::string_view name{"CO desorption"};
            static constexpr auto category{ Category::co_desorption };
            std::string settings() const { return "CO* -> CO + *"; }
        };

        struct OxygenAdsorption : PairTransition<transition::Site<vacant, oxygen>, transition::Site<vacant, oxygen>>
        {
            static constexpr std::string_view name{"O2 adsorption"};
            static constexpr auto category{ Category::oxygen_adsorption };
            std::string settings() const { return "O2 + 2* -> 2O*"; }
        };

        struct OxygenDesorption : PairTransition<transition::Site<oxygen, vacant>, transition::Site<oxygen, vacant>>
        {
            static constexpr std::string_view name{"O2 desorption"};
            static constexpr auto category{ Category::oxygen_desorption };
            std::string settings() const { return "2O* -> O2 + 2*"; }
        };

        template <SpeciesId species>
        requires (species == co or species == oxygen)
        struct Diffusion : PairTransition<transition::Site<species, vacant>, transition::Site<vacant, species>>
        {
            static constexpr std::string_view name{species == co ? "CO diffusion" : "O diffusion"};
            static constexpr auto category{ species == co ? Category::co_diffusion : Category::oxygen_diffusion };
            std::string settings() const { return species == co ? "CO* + * -> * + CO*" : "O* + * -> * + O*"; }
        };

        struct Oxidation : PairTransition<transition::Site<co, vacant>, transition::Site<oxygen, vacant>>
        {
            static constexpr std::string_view name{"CO oxidation"};
            static constexpr std::string_view activity_name{"CO2 production"};
            static constexpr auto category{ Category::oxidation };
            std::string settings() const { return "CO* + O* -> CO2 + 2*"; }
        };

        struct CO2Adsorption : PairTransition<transition::Site<vacant, co>, transition::Site<vacant, oxygen>>
        {
            static constexpr std::string_view name{"CO2 dissociation"};
            static constexpr auto category{ Category::co2_adsorption };
            std::string settings() const { return "CO2 + 2* -> CO* + O*"; }
        };
    }
}
