#pragma once
#include <memory>
#include <mutex>
#include <vector>

namespace utility
{
    // Share immutable objects by key without extending their lifetime.
    // Construction and lookup are serialized; expired entries retain their keys.
    template <class Value_, class Key_>
    class SharedCache
    {
    public:
        using Pointer = std::shared_ptr<Value_ const>;

        Pointer get(Key_ const& key)
        {
            std::scoped_lock lock{ mutex_ };
            for (auto& entry : entries_)
                if (entry.key == key)
                {
                    if (auto object{ entry.object.lock() })
                        return object;

                    auto object{ std::make_shared<Value_ const>(key) };
                    entry.object = object;
                    return object;
                }

            auto object{ std::make_shared<Value_ const>(key) };
            entries_.push_back({ key, object });
            return object;
        }

    private:
        struct Entry
        {
            Key_ key;
            std::weak_ptr<Value_ const> object;
        };

        std::mutex mutex_;
        std::vector<Entry> entries_;
    };
}
