#include "viewer/microstate/spin_state.h"
#include "viewer/synchronization/state_buffer.h"
#include <boost/ut.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    namespace spin = microstate::spin;
    using viewer::rendering::Orientation;
    using viewer::rendering::pack_orientation;
    using viewer::rendering::unpack_orientation;

    ut::suite<"viewer.spins"> tests = [] {
        "packed directions preserve axial endpoints and zero components"_test = [] {
            static_assert(sizeof(Orientation) == 4);
            for (auto axis : {math::Vector<3>::unit_x(), math::Vector<3>::unit_y(), math::Vector<3>::unit_z()})
                for (auto sign : {-1., 1.})
                {
                    const auto direction{axis * sign};
                    const auto word{pack_orientation(direction)};
                    ut::expect((word >> 30) == 0u);
                    ut::expect(unpack_orientation(word) == direction);
                }
            ut::expect(unpack_orientation(viewer::spin::pack(spin::Ising{-1})) == -math::Vector<3>::unit_z());
            ut::expect(unpack_orientation(viewer::spin::pack(spin::Ising{1})) == math::Vector<3>::unit_z());
            ut::expect(unpack_orientation(viewer::spin::pack(spin::XY::unit_x())) == math::Vector<3>::unit_x());
            ut::expect(unpack_orientation(viewer::spin::pack(spin::Heisenberg::unit_z())) == math::Vector<3>::unit_z());
        };

        "packed spin orientations retain unit length and small angular error"_test = [] {
            simulation::RNG rng{simulation::Seed{1,2,3,4,5,6,7,8}};
            for (std::size_t i{}; i < 10'000; ++i)
            {
                const auto exact{rng.direction().values()};
                const auto word{pack_orientation(exact)};
                const auto displayed{unpack_orientation(word)};
                ut::expect((word >> 30) == 0u);
                ut::expect(std::abs(displayed.norm() - 1.) < 1.e-12);
                // Cartesian quantization error <= sqrt(3)/(2*511)
                // before normalization; 0.002 rad is a conservative bound.
                ut::expect(exact.dot(displayed) > std::cos(.002));

                const spin::XY planar{rng.direction<2>().template to<float>()};
                const auto shown{unpack_orientation(viewer::spin::pack(planar))};
                ut::expect(shown.z() == 0.);
                ut::expect(std::abs(shown.norm() - 1.) < 1.e-12);
            }
        };

        "packed spin updates coalesce and preserve the last orientation"_test = [] {
            viewer::StateBuffer<Orientation> buffer{130};
            const auto first{viewer::spin::pack(spin::Ising{1})};
            const auto last{viewer::spin::pack(spin::Ising{-1})};
            buffer.publish(0, first);
            buffer.publish(64, first);
            buffer.publish(129, first);
            buffer.publish(64, last);
            std::vector<std::pair<std::size_t, Orientation>> changes;
            auto consume = [&](std::size_t index, Orientation value) {
                changes.emplace_back(index, value);
            };
            ut::expect(buffer.consume(consume));
            ut::expect(changes.size() == std::size_t{3});
            ut::expect(changes[0].first == std::size_t{0} and changes[0].second == first);
            ut::expect(changes[1].first == std::size_t{64} and changes[1].second == last);
            ut::expect(changes[2].first == std::size_t{129} and changes[2].second == first);
            ut::expect(not buffer.consume(consume));
            ut::expect(buffer.state(64) == last);
        };
    };
}
