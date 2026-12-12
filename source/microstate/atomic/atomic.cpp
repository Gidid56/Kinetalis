#include "atomic.h"

#include <concepts>
#include <iterator>
#include <limits>
#include <memory>

namespace microstate
{
    template <class Environment_>
    Atomic<Environment_>::Atomic(lattice::SharedGeometry geometry)
        : geometry_{ std::move(geometry) }
    {
        if (not geometry_)
            throw std::invalid_argument{ "Atomic microstate requires a geometry." };

        for (auto const& site : geometry_->sites())
            if (geometry_->neighbor_count(site.index()) > std::numeric_limits<Count>::max())
                throw std::overflow_error{ "Increase atomic::Count size." };

        states_.resize(geometry_->size());
    }

    template <class Environment_>
    Atomic<Environment_>::Atomic(lattice::Specification specification)
        : Atomic{ std::make_shared<lattice::Geometry const>(std::move(specification)) } {}

    template <class Environment_>
    void Atomic<Environment_>::fill(Element element)
    {
        for (auto site : sites())
            set_element(site.index(), element);
    }

    template <class Environment_>
    void Atomic<Environment_>::fill(simulation::RNG& rng, Composition const& composition)
    {
        for (auto site : sites())
            set_element(site.index(), rng.element(composition));
    }

    template <class Environment_>
    void Atomic<Environment_>::fill(Element element, lattice::Shape const& shape, bool place_inside)
    {
        for (auto site : sites())
        {
            if (place_inside == shape.contains(site.position()))
            {
                set_element(site.index(), element);
            }
        }
    }

    template <class Environment_>
    void Atomic<Environment_>::fill(
        simulation::RNG& rng,
        Composition const& composition,
        lattice::Shape const& shape,
        bool place_inside)
    {
        for (auto site : sites())
        {
            if (place_inside == shape.contains(site.position()))
            {
                set_element(site.index(), rng.element(composition));
            }
        }
    }

    template <class Environment_>
    void Atomic<Environment_>::fill_exact(
        simulation::RNG& rng,
        std::map<Element, std::size_t> const& counts,
        lattice::Shape const& shape,
        bool place_inside)
    {
        const auto selected{ static_cast<std::size_t>(std::ranges::count_if(sites(), [&](auto const& site) {
            return place_inside == shape.contains(site.position());
        })) };
        auto remaining{ counts };
        std::size_t unassigned{ selected };
        for (auto const& [element, count] : counts)
        {
            if (count > unassigned)
                throw std::invalid_argument{ "Exact inventory exceeds the number of selected sites." };
            unassigned -= count;
        }
        remaining[Element::none] += unassigned;
        auto total{ selected };

        for (auto site : sites())
        {
            if (place_inside != shape.contains(site.position()))
                continue;
            auto draw{ rng.integer(total - 1) };
            for (auto& [element, count] : remaining)
            {
                if (draw < count)
                {
                    set_element(site.index(), element);
                    --count;
                    --total;
                    break;
                }
                draw -= count;
            }
        }
    }

    template <class Environment_>
    void Atomic<Environment_>::gradient_fill(
        simulation::RNG& rng,
        Composition const& bottom,
        lattice::Displacement bottom_pos,
        Composition const& top,
        lattice::Displacement top_pos,
        std::function<double(double)> function,
        math::Axis axis)
    {
        auto direction{ geometry().shape().vectors()[axis].normalized() };
        if (not (bottom_pos < top_pos))
            throw std::invalid_argument{ "Gradient requires increasing bounds." };

        for (auto site : sites())
        {
            auto distance{ direction.dot(site.position()).template as<lattice::Displacement>() };

            if (distance < bottom_pos or distance >= top_pos)
                continue;

            const physics::Fraction fraction{ function(((distance - bottom_pos) / (top_pos - bottom_pos)).value()) };
            fraction.validate();
            set_element(site.index(), rng.element(Composition::interpolate(bottom, top, fraction)));
        }
    }

    template <class Environment_>
    void Atomic<Environment_>::fill_basis(std::span<Element const> basis)
    {
        if (basis.size() != geometry().unit_cell().size())
            throw std::invalid_argument{ "Atomic basis size does not match geometry." };

        for (auto site : sites())
            set_element(site.index(), basis[site.basis_index()]);
    }

    template <class Environment_>
    std::size_t Atomic<Environment_>::number_atoms() const
    {
        return std::ranges::count_if(sites(), &Site::is_occupied);
    }

    template <class Environment_>
    physics::Fraction Atomic<Environment_>::solid_fraction() const
    {
        if (size() == 0)
            return 0.;
        return number_atoms() / static_cast<double>(size());
    }

    template <class Environment_>
    physics::Fraction Atomic<Environment_>::fraction(Element element) const
    {
        if (size() == 0)
            return 0.;
        return std::ranges::count(sites(), element, &Site::element) / static_cast<double>(size());
    }

    template <class Environment_>
    std::size_t Atomic<Environment_>::broken_bonds() const
    {
        return std::ranges::fold_left(
            sites() | std::views::filter(&Site::is_occupied) |
            std::views::transform(&Site::vacant_neighbors),
            std::size_t{}, std::plus{});
    }

    template <class Environment_>
    std::size_t Atomic<Environment_>::surface_atoms(std::size_t vacancies) const
    {
        auto is_surface{ [vacancies](
                             Site const& site) { return site.vacant_neighbors() >= vacancies; } };
        return std::ranges::distance(
            sites() | std::views::filter(&Site::is_occupied) | std::views::filter(is_surface));
    }

    template <class Environment_>
    std::string Atomic<Environment_>::to_xyz_file(bool const bulk, std::size_t const precision) const
    {
        if (precision < 1 or precision > std::numeric_limits<double>::max_digits10)
            throw std::invalid_argument{ "Invalid XYZ precision." };

        using namespace physics::unit::literals;
        constexpr auto unit{ 0.1_nm };

        auto const& vectors{ geometry().shape().vectors() };
        auto const origin{ geometry().shape().center() - vectors.sum_columns() / 2 };

        auto const include = [bulk](Site const& site) {
            return site.is_occupied() and (bulk or site.is_surface());
        };
        auto const periodic = [this](math::Axis const axis) {
            return magic_enum::enum_flags_test(geometry().periodic_boundaries(), axis) ? 'T' : 'F';
        };

        auto const site_count{ std::ranges::count_if(sites(), include) };

        std::string text;
        text.reserve(256 + 80 * site_count);

        auto output{ std::back_inserter(text) };
        auto append_number = [&](std::floating_point auto const value) {
            std::format_to(output, "{:.{}g} ", value, precision);
        };

        std::format_to(output, "{}\nLattice=\"", site_count);

        for (auto const& vector : (vectors / unit).values())
            for (const double coordinate : vector)
                append_number(coordinate);

        std::format_to(output, "\" Origin=\"");

        for (const double coordinate : (origin / unit).values())
            append_number(coordinate);

        std::format_to(
            output,
            "\" Properties=species:S:1:pos:R:3:id:I:1:n_neighb:I:1 pbc=\"{} {} {}\"",
            periodic(math::Axis::x),
            periodic(math::Axis::y),
            periodic(math::Axis::z));

        if (not label_.empty())
        {
            text += " Label=\"";
            for (char character : label_)
            {
                if (character == '\\' or character == '"') text += '\\';
                if (character == '\n') text += "\\n";
                else if (character == '\r') text += "\\r";
                else text += character;
            }
            text += '"';
        }

        text += '\n';

        for (auto site : sites())
        {
            if (not include(site))
                continue;

            std::format_to(output, "{}\t", symbol(site.element()));

            for (const double coordinate : (site.position() / unit).values())
                append_number(coordinate);

            std::format_to(output, "{} {}\n", site.index(), static_cast<unsigned>(site.coordination()));
        }

        return text;
    }
}

template <class Environment_>
std::format_context::iterator std::formatter<microstate::Atomic<Environment_>>::format(
    microstate::Atomic<Environment_> const& crystal, std::format_context& context) const
{
    std::map<chemistry::Element, std::size_t> populations;
    for (auto site : crystal.sites())
        ++populations[site.element()];
    const auto vacancies{ populations.contains(chemistry::Element::none)
        ? populations.at(chemistry::Element::none) : std::size_t{} };
    const auto atoms{ crystal.size() - vacancies };
    const physics::Fraction solid_fraction{ crystal.size() == 0
        ? 0. : atoms / static_cast<double>(crystal.size()) };

    auto out{ std::format_to(context.out(),
        "[Atomic microstate]\n"
        "Label = {}\n"
        "Atom count = {}\n"
        "Vacancy count = {}\n"
        "Solid fraction = {:%;.6}\n\n"
        "[Site composition]\n",
        crystal.label(), atoms, vacancies, solid_fraction) };


    for (auto const& [element, count] : populations)
        out = std::format_to(out, "{} {:%;.6} ({} sites)\n", element,
            physics::Fraction{ count / static_cast<double>(crystal.size()) }, count);

    return out;

}

template class microstate::Atomic<>;
template class microstate::Atomic<microstate::atomic::ElementCoordination<chemistry::Element::Ag, chemistry::Element::Au>>;

template struct std::formatter<microstate::Atomic<>>;
template struct std::formatter<microstate::Atomic<microstate::atomic::ElementCoordination<chemistry::Element::Ag, chemistry::Element::Au>>>;
