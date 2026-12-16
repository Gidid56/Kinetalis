# Resources

**Supporting data, scientific references and viewer assets.**

| Directory | Contents and purpose |
| --- | --- |
| [codegen/](codegen/) | Chemistry, color and physics spreadsheets documenting source tables used to maintain the scientific catalogues. |
| [references/](references/) | SI Brochure extracts, CODATA 2022 reference material and the reference xoshiro256+ implementation. |
| [fonts/](fonts/) | Inter font used by the graphical viewer. |
| [shaders/](shaders/) | Vertex and fragment shaders used for atomic rendering. |
| [screenshots/](screenshots/) | Viewer examples for the dealloying, catalysis and magnetism studies. |

The spreadsheets and reference documents provide data provenance and maintenance resources. The physics literal generator reads the C++ unit definitions.

Font and shader assets are copied to the viewer executable's runtime resource directory during its build. Headless applications use the core libraries.

**Related documentation:** [physics](../source/physics/README.md) · [chemistry](../source/chemistry/README.md) · [RNG](../source/simulation/README.md) · [viewer](../source/viewer/README.md) · [development tools](../tools/README.md).
