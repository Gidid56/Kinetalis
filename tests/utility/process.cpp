#include "utility/process.h"
#include <boost/ut.hpp>
#include <stdexcept>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    ut::suite<"utility.process"> tests = [] {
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
