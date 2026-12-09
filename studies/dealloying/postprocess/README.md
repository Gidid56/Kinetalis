# Dealloying postprocessing

**Reusable campaign-level reductions for dealloying outcomes.**

The outcome helpers merge setup-level condition tables and summarize contributing sample counts using the [batch statistics library](../../../source/batch/README.md).

~~~cpp
#include "dealloying/postprocess/outcomes.h"

using namespace studies::dealloying::postprocess;
summarize_regimes("results/my-campaign");
~~~

The available functions are `summarize_regimes`, `summarize_surface` and `summarize_surface_excess`. Their corresponding input datasets must already exist in the expected campaign format; these are condition-count summaries, not general trajectory averaging functions.

Research-specific reductions such as directional first-passage growth and amplitude profiles remain in the [mechanism project](../projects/mechanism/postprocess/README.md).

**Explore:** [interface](outcomes.h) · [implementation](outcomes.cpp) · [batch reduction semantics](../../../source/batch/README.md#5-statistical-aggregation-of-replicates).
