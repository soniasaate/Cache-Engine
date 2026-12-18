#include "cache.hpp"
#include "workload.hpp"

#include <cassert>
#include <cstdio>
#include <fstream>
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
        const auto order = cache.displayOrder();
        assert(order.size() == 2 && order[0].first == "B" && order[1].first == "A");
        cache.put("C", "c");
        assert(cache.frequency("A") == 2);
        assert(cache.frequency("B") == 0);
    }
    {
        Cache cache(1);
        cache.put("x", "old");
        cache.put("x", "new");
        std::string value;
        assert(cache.size() == 1 && cache.get("x", value) && value == "new");
        assert(cache.remove("x") && cache.size() == 0);
        cache.clear();
        assert(cache.stats().hits == 0 && cache.stats().misses == 0);
        const auto size = cache.size();
        assert(!cache.remove("missing") && cache.size() == size);
    }
    {
        bool rejected = false;
        try { Cache invalid(0); } catch (const std::invalid_argument&) { rejected = true; }
        assert(rejected);
    }
    {
        const std::vector<Request> requests = {
            {"GET", "A", {}}, {"GET", "A", {}}, {"GET", "B", {}}
        };
        const auto result = runWorkload(requests, 1, Policy::LRU);
        assert(result.stats.misses == 2);
        assert(result.stats.hits == 1);
        assert(result.stats.evictions == 1);
    }
    {
        Cache cache(3);
        assert(cache.setAdaptiveParameters(6, 1));
        assert(cache.windowSize() == 6 && cache.evaluationInterval() == 1);
        cache.setMode(Policy::LRU, true);
        std::string value;
        for (const auto& key : {"A", "B", "C", "A", "D", "B"}) {
            cache.get(key, value);
        }
        assert(cache.stats().misses == 6 && cache.stats().hits == 0);
        assert(cache.stats().evictions == 0);
        assert(cache.switches() > 0);
        assert(cache.policy() == Policy::FIFO);
        cache.setMode(Policy::LRU);
        assert(cache.switches() == 0);
    }
    {
        std::mt19937 random(9);
        const auto scan = makeWorkload("SCAN", 12, random);
        assert(scan.size() == 12 && scan.front().key == "K0" && scan.back().key == "K11");
        const auto changing = makeWorkload("CHANGING", 16, random, 2);
        assert(changing.size() == 16);
        assert(changing[0].key != changing[8].key);
    }
    {
        const std::string path = "cache_test_results.csv";
        std::remove(path.c_str());
        const Result result{"LFU", "HOT, \"popular\"", Stats{3, 2, 1}, 4, 8, 5};
        assert(saveCsv(path, {result}));
        std::ifstream input(path);
        std::string header;
        std::string row;
        std::getline(input, header);
        std::getline(input, row);
        assert(header == "workload,mode,capacity,requests,hits,misses,hit_rate_percent,miss_rate_percent,evictions,switches");
        assert(row == "\"HOT, \"\"popular\"\"\",LFU,8,5,3,2,60,40,1,4");
        std::remove(path.c_str());
    }
    {
        const std::string path = "cache_test_workload.txt";
        const std::vector<Request> requests = {
            {"PUT", "greeting", "hello with spaces"},
            {"GET", "greeting", {}},
            {"REMOVE", "greeting", {}}
        };
        assert(saveWorkload(path, requests));
        std::string error;
        const auto loaded = readWorkload(path, error);
        assert(error.empty() && loaded.size() == requests.size());
        assert(loaded[0].op == "PUT" && loaded[0].key == "greeting");
        assert(loaded[0].value == "hello with spaces");
        assert(loaded[1].op == "GET" && loaded[2].op == "REMOVE");
        std::remove(path.c_str());
    }
}
