#include "utility/shared_cache.h"
#include <boost/ut.hpp>
#include <array>
#include <atomic>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

namespace ut = boost::ut;
using namespace boost::ut::literals;

namespace
{
    struct Key
    {
        int const value;
        bool operator==(Key const&) const = default;
    };

    struct Object
    {
        explicit Object(Key const& key) : value{ key.value }
        {
            if (value < 0)
                throw std::invalid_argument{ "Negative key." };
            ++constructions;
        }

        Object(Object const&) = delete;
        Object(Object&&) = delete;

        int const value;
        static inline std::atomic<unsigned> constructions{};
    };

    using Cache = utility::SharedCache<Object, Key>;
    static_assert(std::is_same_v<Cache::Pointer, std::shared_ptr<Object const>>);
    static_assert(not std::is_copy_assignable_v<Key>);

    ut::suite<"utility.shared_cache"> tests = [] {
        "equal keys share one immutable object and distinct keys do not"_test = [] {
            Cache cache;
            auto first{ cache.get({ 1 }) };
            auto same{ cache.get({ 1 }) };
            auto distinct{ cache.get({ 2 }) };
            ut::expect(first == same);
            ut::expect(first != distinct);
            ut::expect(first->value == 1);
            ut::expect(distinct->value == 2);
        };

        "concurrent requests construct only one object"_test = [] {
            Cache cache;
            auto const before{ Object::constructions.load() };
            std::array<Cache::Pointer, 8> objects;
            {
                std::vector<std::jthread> workers;
                for (auto& object : objects)
                    workers.emplace_back([&cache, &object] { object = cache.get({ 3 }); });
            }
            for (auto const& object : objects)
                ut::expect(object == objects.front());
            ut::expect(Object::constructions.load() == before + 1);
        };

        "unused objects are released and reconstructed on demand"_test = [] {
            Cache cache;
            auto const before{ Object::constructions.load() };
            std::weak_ptr<Object const> previous;
            {
                auto object{ cache.get({ 4 }) };
                previous = object;
                ut::expect(not previous.expired());
            }
            ut::expect(previous.expired());
            auto next{ cache.get({ 4 }) };
            ut::expect(next->value == 4);
            ut::expect(previous.expired());
            ut::expect(Object::constructions.load() == before + 2);
        };

        "failed construction does not prevent subsequent requests"_test = [] {
            Cache cache;
            ut::expect(ut::throws<std::invalid_argument>([&] { cache.get({ -1 }); }));
            auto object{ cache.get({ 5 }) };
            ut::expect(object->value == 5);
        };
    };
}
