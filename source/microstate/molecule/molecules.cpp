#include "molecules.h"
#include "microstate/xyz.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <memory>

namespace microstate
{
    Molecules::Molecules(lattice::SharedGeometry geometry, SharedSpecies species)
        : geometry_{ std::move(geometry) }, species_{ std::move(species) }
    {
        if (not geometry_ or not species_)
            throw std::invalid_argument{ "Molecular microstate requires geometry and species definitions." };
        occupations_.resize(geometry_->size(), molecule::vacant);
    }

    Molecules::Molecules(lattice::Specification specification, SharedSpecies species)
        : Molecules{ std::make_shared<lattice::Geometry const>(std::move(specification)), std::move(species) }
    { }

    void Molecules::validate_species(SpeciesId id) const
    {
        if (id != molecule::vacant and not species_->contains(id))
            throw std::out_of_range{ "Invalid molecular species ID." };
    }

    void Molecules::set_species(Index index, SpeciesId id)
    {
        validate_species(id);
        occupations_.at(index) = id;
    }

    void Molecules::exchange(Index first, Index second)
    {
        auto& a{ occupations_.at(first) };
        auto& b{ occupations_.at(second) };
        std::swap(a, b);
    }

    void Molecules::fill(SpeciesId id)
    {
        validate_species(id);
        std::ranges::fill(occupations_, id);
    }

    std::size_t Molecules::count(SpeciesId id) const
    {
        validate_species(id);
        return static_cast<std::size_t>(std::ranges::count(occupations_, id));
    }

    physics::Fraction Molecules::fraction(SpeciesId id) const
    {
        const auto population{ count(id) };
        return size() == 0 ? physics::Fraction{} :
            physics::Fraction{ static_cast<double>(population) / static_cast<double>(size()) };
    }

    physics::Fraction Molecules::occupied_fraction() const
    {
        return size() == 0 ? physics::Fraction{} : physics::complement(fraction(molecule::vacant));
    }

    lattice::Position const& molecule::Site::position() const { return state_->geometry().position(index_); }
    lattice::Index molecule::Site::basis_index() const { return state_->geometry().basis_index(index_); }
    std::size_t molecule::Site::max_neighbors() const { return state_->geometry().neighbor_count(index_); }
    molecule::SpeciesId molecule::Site::species() const noexcept { return state_->occupations_[index_]; }

    std::string Molecules::to_xyz_file(std::size_t precision) const
    {
        using namespace physics::unit::literals;
        constexpr auto unit{ 0.1_nm };
        auto const& positions{ geometry().positions() };

        std::size_t atom_count{};
        for (auto id : occupations_)
        {
            if (id == molecule::vacant) continue;
            const auto count{ species_->definition(id).sites().size() };
            if (count > std::numeric_limits<std::size_t>::max() - atom_count)
                throw std::length_error{ "Molecular XYZ atom count overflow." };
            atom_count += count;
        }

        std::string text;
        xyz::append_header(text, geometry(), atom_count,
            "species:S:1:pos:R:3:site_id:I:1:species_id:I:1:atom_index:I:1:charge:I:1",
            label_, precision);
        auto output{ std::back_inserter(text) };
        for (std::size_t i{}; i < size(); ++i)
        {
            const auto id{ occupations_[i] };
            if (id == molecule::vacant) continue;
            auto const atoms{ species_->definition(id).sites() };
            for (std::size_t j{}; j < atoms.size(); ++j)
            {
                auto const& atom{ atoms[j] };
                std::format_to(output, "{}\t", chemistry::element::symbol(atom.atom.element));
                for (double coordinate : ((positions[i] + atom.position) / unit).values())
                    std::format_to(output, "{:.{}g} ", coordinate, precision);
                std::format_to(output, "{} {} {} {}\n", i, id, j, static_cast<int>(atom.atom.charge));
            }
        }
        return text;
    }
}

std::format_context::iterator std::formatter<microstate::Molecules>::format(
    microstate::Molecules const& state, std::format_context& context) const
{
    auto output{ context.out() };
    output = std::format_to(output, "[Molecular microstate]\nLabel = {}\nSite count = {}\nSpecies count = {}\n",
        state.label(), state.size(), state.species_table().size());
    std::size_t id{};
    for (auto const& species : state.species_table().definitions())
        output = std::format_to(output, "{} = {} ({})\n", ++id, species.name(), species.formula());
    return output;
}
