#include "utility/compact_indices.h"

#include <boost/ut.hpp>
#include <array>
#include <limits>
#include <utility>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    ut::suite<"utility.compact_indices"> compact_indices_tests = [] {
        "index width follows the inclusive maximum"_test = [] {
            using U = std::uint64_t;
            constexpr std::array cases{
                std::pair{U{0}, 1u}, std::pair{U{255}, 1u}, std::pair{U{256}, 2u},
                std::pair{U{65535}, 2u}, std::pair{U{65536}, 4u},
                std::pair{U{0xffffffff}, 4u}, std::pair{U{0x100000000}, 8u},
                std::pair{std::numeric_limits<U>::max(), 8u}
            };
            for (auto [maximum, width] : cases)
            {
                utility::CompactIndices indices{maximum};
                ut::expect(indices.size() == 0u);
                ut::expect(indices.index_bytes() == width);
                indices.reserve(2);
                indices.push_back(0);
                indices.push_back(maximum);
                ut::expect(indices.size() == 2u);
                ut::expect(indices.storage_bytes() == 2 * width);
                ut::expect(indices[0] == U{0});
                ut::expect(indices[1] == maximum);
                ut::expect(indices.at(1) == maximum);
                ut::expect(ut::throws<std::out_of_range>([&] { (void)indices.at(2); }));
            }
        };

        "insertion rejects narrowing without modifying the container"_test = [] {
            utility::CompactIndices indices{255};
            indices.push_back(255);
            ut::expect(ut::throws<std::overflow_error>([&] { indices.push_back(256); }));
            ut::expect(indices.size() == 1u);
            ut::expect(indices[0] == 255u);
        };
    };
}
