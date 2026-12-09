#pragma once
#include <memory>
#include <mutex>
#include <vector>

namespace utility
{
    // Share immutable objects by key without extending their lifetime.
    // Construction and lookup are serialized; expired entries retain their keys.
    template <class T, class Key>
    class SharedCache
    {
    public:
        using Pointer = std::shared_ptr<T const>;

        Pointer get(Key const& key)
        {
            std::scoped_lock lock{ mutex_ };
            for (auto& entry : entries_)
                if (entry.key == key)
                {
                    if (auto object{ entry.object.lock() })
                        return object;

                    auto object{ std::make_shared<T const>(key) };
                    entry.object = object;
                    return object;
                }

            auto object{ std::make_shared<T const>(key) };
            entries_.push_back({ key, object });
            return object;
        }

    private:
        struct Entry
        {
            Key key;
            std::weak_ptr<T const> object;
        };

        std::mutex mutex_;
        std::vector<Entry> entries_;
    };
}
