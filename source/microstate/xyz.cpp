#include "xyz.h"
#include "lattice/geometry.h"
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace microstate::xyz
{
    void append_header(std::string& text, lattice::Geometry const& geometry,
        std::size_t count, std::string_view properties, std::string_view label,
        std::size_t precision)
    {
        if (precision < 1 or precision > std::numeric_limits<double>::max_digits10)
            throw std::invalid_argument{"Invalid XYZ precision."};

        using namespace physics::unit::literals;
        constexpr auto unit{0.1_nm};
        auto const& vectors{geometry.shape().vectors()};
        auto const origin{geometry.shape().center() - vectors.sum_columns() / 2};
        auto const periodic = [&](math::Axis axis) {
            return magic_enum::enum_flags_test(geometry.periodic_boundaries(), axis) ? 'T' : 'F';
        };
        auto output{std::back_inserter(text)};
        auto append_number = [&](double value) {
            std::format_to(output, "{:.{}g} ", value, precision);
        };

        std::format_to(output, "{}\nLattice=\"", count);

        for (auto const& vector : (vectors / unit).values())
            for (const double coordinate : vector)
                append_number(coordinate);

        std::format_to(output, "\" Origin=\"");

        for (const double coordinate : (origin / unit).values())
            append_number(coordinate);

        std::format_to(
            output,
            "\" Properties={} pbc=\"{} {} {}\"",
            properties,
            periodic(math::Axis::x),
            periodic(math::Axis::y),
            periodic(math::Axis::z));

        if (not label.empty())
        {
            text += " Label=\"";
            for (char character : label)
            {
                if (character == '\\' or character == '"') text += '\\';
                if (character == '\n') text += "\\n";
                else if (character == '\r') text += "\\r";
                else text += character;
            }
            text += '"';
        }

        text += '\n';
    }
}
