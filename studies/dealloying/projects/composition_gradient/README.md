# Composition-gradient thin films

Independent historical investigation. The three recovered composition profiles
are in `profiles.h/.cpp`: linear and exponential from 50 at.% Au at the
lower bound towards an explicit target composition at the upper bound, and
five equal sheets with 30, 35, 40, 45, 50 at.% Au from top to bottom.

Pass a profile into the final argument of `configurations::thin_film`.
It is applied after filling the reference alloy and before setting the Au
substrate and vacuum. The caller supplies the spatial bounds; the archive
does not establish all original layer dimensions or the target composition.
The master alloy metadata remains the reference alloy passed to thin_film,
not the mean of the graded film. Do not interpret it as the local composition.

The archived exponential interpolation is deliberately not normalized:
`1 - exp(-4*x)`. No potentials, temperatures, seeds or batch sweeps are
inferred from the archive.
