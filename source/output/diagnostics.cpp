#include "pch.h"

#include "diagnostics.h"

#include "kmc/simulation.h"
#include "utility/file.h"
#include "utility/build_info.h"

using namespace utility;
using enum file::Type;

using namespace output;

void output::Time::write_init(kmc::Simulation const&)
{
    file::write<csv>(writer_path(), std::format("{}\n", default_header));
}

void output::Time::write_snapshot(kmc::Simulation const& kmc)
{
    file::append<csv>(writer_path(), std::format("{},{:v:}\n", kmc.step(), kmc.time()));
}

void output::Performance::write_init(kmc::Simulation const&)
{
    file::write<csv>(writer_path(), "key:step,runtime/s,per_step/ns\n");
}

void output::Performance::write_snapshot(kmc::Simulation const& kmc)
{
    if (not kmc.step())
        return;

    file::append<csv>(
        writer_path(),
        std::format(
            "{},{:v:},{:v:ns}\n",
            kmc.step(),
            kmc.run_duration(),
            kmc.run_duration() / kmc.step()));
}

