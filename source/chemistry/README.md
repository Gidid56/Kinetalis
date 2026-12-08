# Chemistry

Element identifies an atomic species; Element::none represents an unoccupied lattice site. Atom provides tabulated atomic radii, including metallic and ionic radii where available. A display radius is a visualization choice, not necessarily a measured metallic radius.

Composition stores immutable physical site fractions (`physics::Fraction`) in [0, 1]. Their sum cannot exceed unity except for a small rounding tolerance; unassigned occupancy is vacant. `Composition{{Ag, 0.75}, {Au, 0.25}}` specifies a fully occupied alloy, `Composition{{Au, 0.25}}` specifies 25% Au coverage, and `Composition{}` is vacuum. Vacancies are not stored explicitly; `fraction(Element::none)` returns the remainder.

Exact inventories are represented separately as integer element counts for lattice filling.

The availability of atomic data does not imply support for that species in a kinetic model. Species-specific energetic parameters belong to the study.
