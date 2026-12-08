#include "pch.h"

#include "shape.h"

#include "bravais.h"

using namespace lattice;
using namespace lattice::shape;

std::format_context::iterator
std::formatter<Shape>::format(Shape const& shape, std::format_context& context) const
{
    auto out{ context.out() };
    out = std::format_to(out, "\tvectors\n");
    context.advance_to(out);
    return std::formatter<lattice::Basis>::format(shape.vectors(), context);
}
