#pragma once

namespace configuration
{
    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill(Element element)
    {
        master_alloy_ = Composition{ element };

        for (auto site : sites())
            set_element(site.index(), element);
    }

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill(simulation::RandomEngine& rng, Composition const& composition)
    {
        master_alloy_ = composition;

        for (auto site : sites())
            set_element(site.index(), rng.element(composition));
    }

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill(Element element, lattice::Shape const& shape, bool place_inside)
    {
        for (auto site : sites())
        {
            if (place_inside == shape.contains(site.position()))
            {
                set_element(site.index(), element);
            }
        }
    }

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill(
        simulation::RandomEngine& rng,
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

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill_exact(
        simulation::RandomEngine& rng,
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

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::gradient_fill(
        simulation::RandomEngine& rng,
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

    template <class EnvironmentT>
    void Atomic<EnvironmentT>::fill_basis(atomic::UnitCell const& cell)
    {
        auto const& basis{ geometry().unit_cell().sites() };
        if (basis.size() != cell.size())
            throw std::invalid_argument{ "Atomic basis size does not match geometry." };

        for (std::size_t i{}; i < basis.size(); ++i)
            if (basis[i].coordinate != cell.sites()[i].coordinate)
                throw std::invalid_argument{ "Atomic basis coordinates do not match geometry." };

        for (auto site : sites())
            set_element(site.index(), cell.sites()[site.basis_index()].atom.element);
    }

    template <class EnvironmentT>
    std::size_t Atomic<EnvironmentT>::number_atoms() const
    {
        return std::ranges::count_if(sites(), &Site::is_occupied);
    }

    template <class EnvironmentT>
    physics::Fraction Atomic<EnvironmentT>::solid_fraction() const
    {
        if (size() == 0)
            return 0.;
        return number_atoms() / static_cast<double>(size());
    }

    template <class EnvironmentT>
    physics::Fraction Atomic<EnvironmentT>::fraction(Element element) const
    {
        if (size() == 0)
            return 0.;
        return std::ranges::count(sites(), element, &Site::element) / static_cast<double>(size());
    }

    template <class EnvironmentT>
    std::size_t Atomic<EnvironmentT>::broken_bonds() const
    {
        return utility::sum(
            sites() | std::views::filter(&Site::is_occupied) |
            std::views::transform(&Site::vacant_neighbors));
    }

    template <class EnvironmentT>
    std::size_t Atomic<EnvironmentT>::surface_atoms(std::size_t vacancies) const
    {
        auto is_surface{ [vacancies](
                             Site const& site) { return site.vacant_neighbors() >= vacancies; } };
        return std::ranges::distance(
            sites() | std::views::filter(&Site::is_occupied) | std::views::filter(is_surface));
    }

    template <class EnvironmentT>
    std::string Atomic<EnvironmentT>::to_xyz_file(bool const bulk, std::size_t const precision) const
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
        text.reserve(256 + 64 * site_count);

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
            "\" Properties=species:S:1:pos:R:3 pbc=\"{} {} {}\"",
            periodic(math::Axis::x),
            periodic(math::Axis::y),
            periodic(math::Axis::z));

        if (not label_.empty())
            std::format_to(output, " Label={}", label_);

        text += '\n';

        for (auto site : sites())
        {
            if (not include(site))
                continue;

            std::format_to(output, "{}\t", symbol(site.element()));

            for (const double coordinate : (site.position() / unit).values())
                append_number(coordinate);

            text += '\n';
        }

        return text;
    }
}

template <class EnvironmentT>
struct std::formatter<configuration::Atomic<EnvironmentT>> : std::formatter<std::string_view>
{
    auto format(configuration::Atomic<EnvironmentT> const& crystal, std::format_context& context) const
    {
        auto const& geometry{ crystal.geometry() };
        auto out{ std::format_to(context.out(),
            "\tUnit cell\n\t{:nm}\n\tshape {:nm}\n\n"
            "{} sites, {} atoms.\nTop surface miller indices {}.\n"
            "Periodic boundaries for {}-axes.\nMax path length {:nm}.\n\nSite composition\n",
            geometry.unit_cell(), geometry.shape(), crystal.size(), crystal.number_atoms(),
            geometry.miller_indices(), magic_enum::enum_flags_name(geometry.periodic_boundaries()),
            geometry.neighbor_cutoff()) };

        std::map<chemistry::Element, std::size_t> populations;
        std::map<std::size_t, std::size_t> degrees;
        for (auto site : crystal.sites())
        {
            ++populations[site.element()];
            ++degrees[site.max_neighbors()];
        }
        for (auto const& [element, count] : populations)
            out = std::format_to(out, "{} {:%;.3}\n", element,
                physics::Fraction{ count / static_cast<double>(crystal.size()) });
        for (auto const& [degree, count] : degrees)
            out = std::format_to(out, "{} neighbors/site ({}x).\n", degree, count);

        return out;
    }
};
