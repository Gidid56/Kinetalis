#include "pch.h"

#include "site.h"

#include "lattice/lattice.h"

using namespace lattice;
using chemistry::Element;

void Site::set_element(Lattice& lattice, Element element)
{
    if (element_ == element)
        return;

    set_pristine(false);

    if (element_ != Element::none)
        update_neighbors(lattice, -1);

    element_ = element;

    if (element_ != Element::none)
        update_neighbors(lattice, 1);
}

void Site::insert(Site* neighbor, Index neighbor_index)
{
    if constexpr (element_specific_neighbors)
        if (neighbor->element() != Element::none)
            ++element_neighbors_[element_key(neighbor->element())];

    if (neighbor->is_occupied())
        ++coordination_;

    if (max_neighbors_ == 0)
        neighbor_index_ = neighbor_index;

    ++max_neighbors_;
}

void Site::update_neighbors(Lattice& lattice, std::int_fast8_t delta)
{
    for (auto neighbor : lattice.neighbors(*this))
    {
        neighbor->coordination_ += delta;
        if constexpr (element_specific_neighbors)
            if (element_ != Element::none)
                neighbor->element_neighbors_[element_key(element_)] += delta;
    }
}

Coordination Site::coordination(Element element) const
{
    return element_neighbors_[element_key(element)];
}
