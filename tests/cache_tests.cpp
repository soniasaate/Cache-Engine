#include "cache.hpp"
#include "workload.hpp"

#include <cassert>
#include <random>
#include <stdexcept>
#include <string>

int main() {
    {
        Cache cache(2);
        cache.setMode(Policy::FIFO);
        cache.put("A", "1");
        cache.put("B", "2");
        std::string value;
        cache.get("A", value);
        cache.put("C", "3");
        assert(!cache.get("A", value));
        assert(cache.get("B", value) && value == "2");
        assert(cache.stats().evictions == 1);
    }
    {
        Cache cache(2);
        cache.setMode(Policy::LRU);
        cache.put("A", "1");
        cache.put("B", "2");
        std::string value;
        cache.get("A", value);
        cache.put("C", "3");
        assert(!cache.get("B", value));
        assert(cache.get("A", value));
    }
    {
        Cache cache(2);
        cache.setMode(Policy::LRU);
        cache.put("A", "1");
        cache.put("B", "2");
        cache.put("A", "updated");
        cache.put("C", "3");
        std::string value;
        assert(cache.get("A", value) && value == "updated");
        assert(!cache.get("B", value));
    }
    {
        Cache cache(3);
        cache.setMode(Policy::LFU);
        cache.put("A", "a");
        cache.put("B", "b");
        cache.put("C", "c");
        std::string value;
        cache.get("A", value);
        cache.put("D", "d");
        assert(!cache.get("B", value));
        assert(cache.get("A", value));
    }
    {
        Cache cache(2);
        cache.setMode(Policy::LFU);
        cache.put("A", "1");
        std::string value;
        cache.get("A", value);
        const auto frequency = cache.frequency("A");
        cache.put("A", "updated");
        assert(cache.frequency("A") == frequency);
    }
    {
        Cache cache(2);
        cache.setMode(Policy::LFU);
        cache.put("A", "a");
        cache.put("B", "b");
        std::string value;
        cache.get("A", value);
        cache.get("B", value);
        cache.put("A", "updated");
        assert(cache.frequency("A") == 2);
        cache.put("C", "c");
        assert(cache.frequency("A") == 2);
        assert(cache.frequency("B") == 0);
    }
}