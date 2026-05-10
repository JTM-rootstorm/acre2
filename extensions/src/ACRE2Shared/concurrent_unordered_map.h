#pragma once

#include <unordered_map>

namespace concurrency {
    template <typename Key, typename Value>
    class concurrent_unordered_map : public std::unordered_map<Key, Value> {
    public:
        using base_type = std::unordered_map<Key, Value>;
        using iterator = typename base_type::iterator;

        void unsafe_erase(iterator it) {
            base_type::erase(it);
        }
    };
}
