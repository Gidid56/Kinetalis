# Batch application

Select the campaign in main.cpp and rebuild. The current entry point selects the mechanism pore-growth campaign. Include the desired project's campaigns.h and pass its factory to run_campaign; the model type is deduced from the factory. It does not accept a campaign name at runtime.

~~~text
kinetalis_batch --concurrency 8
~~~

The default concurrency is 16; the default results directory is results/ relative to the working directory. Explicit --results-dir paths are resolved relative to HOME if not absolute (HOME must currently be set even for absolute arguments). Choose concurrency according to available memory as well as CPU count, since each worker owns a simulation.

See [campaign implementation and data layout](../../source/batch/README.md) and [mechanism campaigns](../../studies/dealloying/projects/mechanism/README.md).

`kinetalis_batch --version` prints the executable's embedded build provenance without starting simulations.
