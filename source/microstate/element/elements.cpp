#include "elements.h"
#include "microstate/xyz.h"
#include <iterator>

std::string microstate::element::to_xyz(lattice::Geometry const& geometry,
    std::string_view label, bool bulk, std::size_t precision, ReadSite const& read)
{
    using namespace physics::unit::literals;
    constexpr auto unit{ 0.1_nm };
    auto include = [&](lattice::Index index, chemistry::Element element, Count coordination) {
        return element != chemistry::Element::none and
            (bulk or coordination != geometry.neighbor_count(index));
    };
    std::size_t count{};
    for (auto index : lattice::site_indices(geometry.size()))
    {
        const auto [element, coordination]{ read(index) };
        if (include(index, element, coordination))
            ++count;
    }

    std::string text;
    text.reserve(256 + 80 * count);
    xyz::append_header(text, geometry, count,
        "species:S:1:pos:R:3:id:I:1:n_neighb:I:1", label, precision);
    auto output{ std::back_inserter(text) };
    for (auto index : lattice::site_indices(geometry.size()))
    {
        const auto [element, coordination]{ read(index) };
        if (not include(index, element, coordination))
            continue;
        std::format_to(output, "{}\t", chemistry::element::symbol(element));
        for (double coordinate : (geometry.position(index) / unit).values())
            std::format_to(output, "{:.{}g} ", coordinate, precision);
        std::format_to(output, "{} {}\n", index, static_cast<unsigned>(coordination));
    }
    return text;
}

std::format_context::iterator microstate::element::format_state(
    std::map<chemistry::Element, std::size_t> const& populations,
    std::size_t size, std::string_view label, std::format_context& context)
{
    const auto vacancies{ populations.contains(chemistry::Element::none)
        ? populations.at(chemistry::Element::none) : std::size_t{} };
    const auto atoms{ size - vacancies };
    const physics::Fraction solid_fraction{ size == 0
        ? 0. : atoms / static_cast<double>(size) };

    auto out{ std::format_to(context.out(),
        "[Element microstate]\n"
        "Label = {}\n"
        "Atom count = {}\n"
        "Vacancy count = {}\n"
        "Solid fraction = {:%;.6}\n\n"
        "[Site composition]\n",
        label, atoms, vacancies, solid_fraction) };


    for (auto const& [element, count] : populations)
        out = std::format_to(out, "{} {:%;.6} ({} sites)\n", element,
            physics::Fraction{ count / static_cast<double>(size) }, count);

    return out;

}
