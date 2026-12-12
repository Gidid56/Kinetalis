#include "microstate/molecule/species_table.h"
#include "viewer/synchronization/state_buffer.h"
#include <boost/ut.hpp>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    using microstate::molecule::SpeciesId;
    using microstate::molecule::vacant;

    ut::suite<"viewer.molecules"> tests = [] {
        "molecular changes publish exact species IDs including vacancy"_test = [] {
            viewer::StateBuffer<SpeciesId> buffer{130};
            constexpr SpeciesId co{1}, oxygen{2};
            constexpr auto large_id{std::numeric_limits<SpeciesId>::max()};
            buffer.publish(0, co);
            buffer.publish(64, oxygen);
            buffer.publish(129, large_id);
            buffer.publish(0, vacant);
            buffer.publish(64, vacant);
            std::vector<std::pair<std::size_t, SpeciesId>> changes;
            auto consume = [&](std::size_t index, SpeciesId id) { changes.emplace_back(index, id); };
            ut::expect(buffer.consume(consume));
            ut::expect(changes.size() == std::size_t{3});
            ut::expect(changes[0].first == std::size_t{0} and changes[0].second == vacant);
            ut::expect(changes[1].first == std::size_t{64} and changes[1].second == vacant);
            ut::expect(changes[2].first == std::size_t{129} and changes[2].second == large_id);
            ut::expect(not buffer.consume(consume));
            buffer.publish(64, oxygen);
            changes.clear();
            ut::expect(buffer.consume(consume));
            ut::expect(changes.size() == std::size_t{1});
            ut::expect(changes[0].first == std::size_t{64} and changes[0].second == oxygen);
        };
    };
}
