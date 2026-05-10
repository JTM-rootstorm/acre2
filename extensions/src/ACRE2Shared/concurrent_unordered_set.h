#pragma once

#include <unordered_set>

namespace concurrency {
    template <typename Value>
    class concurrent_unordered_set : public std::unordered_set<Value> {
    public:
        using base_type = std::unordered_set<Value>;
        using iterator = typename base_type::iterator;

        void unsafe_erase(iterator it) {
            base_type::erase(it);
        }

        void unsafe_erase(const Value &value) {
            base_type::erase(value);
        }
    };
}
