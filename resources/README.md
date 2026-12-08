# Resources

**Supporting data, scientific references and viewer assets.**

| Directory | Contents and purpose |
| --- | --- |
| [codegen/](codegen/) | Chemistry, color and physics spreadsheets documenting source tables used to maintain the scientific catalogues. |
| [references/](references/) | SI Brochure extracts, CODATA 2022 reference material and the reference xoshiro256+ implementation. |
| [fonts/](fonts/) | Inter font used by the graphical viewer. |
| [shaders/](shaders/) | Vertex and fragment shaders used for atomic rendering. |

The spreadsheets and reference documents support maintenance and provenance; ordinary CMake builds and simulations do not load them. The physics literal generator uses the C++ unit definitions, not the spreadsheets directly.

Font and shader assets are copied to the viewer executable's runtime resource directory during its build. They are not required for headless simulations.

**Related documentation:** [physics](../source/physics/README.md) · [chemistry](../source/chemistry/README.md) · [random engine](../source/simulation/README.md) · [viewer](../source/viewer/README.md) · [development tools](../tools/README.md).
