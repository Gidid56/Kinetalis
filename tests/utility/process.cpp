#include "utility/process.h"
#include <boost/ut.hpp>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    ut::suite<"utility.process"> tests = [] {
        "reports host hardware"_test = [] {
            const auto hardware{ utility::process::hardware() };
#if defined(_WIN32) || defined(__linux__)
            ut::expect(not hardware.host.empty());
            ut::expect(hardware.memory_bytes > 0u);
            if (hardware.physical_cores != 0 and hardware.logical_processors != 0)
                ut::expect(hardware.physical_cores <= hardware.logical_processors);
            if (hardware.sockets != 0 and hardware.physical_cores != 0)
                ut::expect(hardware.sockets <= hardware.physical_cores);
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
            ut::expect(not hardware.processor.empty());
#endif
#endif
        };

        "reports current process resident memory"_test = [] {
#if defined(_WIN32) || defined(__linux__)
            auto const first{ utility::process::memory() };
            auto const second{ utility::process::memory() };
            ut::expect(first.resident_bytes > 0u);
            ut::expect(first.peak_resident_bytes > 0u);
            ut::expect(second.peak_resident_bytes >= first.peak_resident_bytes);
#else
            ut::expect(ut::throws<std::runtime_error>([] { utility::process::memory(); }));
#endif
        };
    };
}
