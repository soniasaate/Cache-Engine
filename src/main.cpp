#include "workload.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>

namespace {

void printHelp() {
    std::cout
        << "CREATE capacity\n"
        << "PUT key value | GET key | REMOVE key\n"
        << "DISPLAY | STATS | CLEAR\n"
        << "MODE FIFO|LRU|LFU|ADAPTIVE\n"
        << "WINDOW W E\n"
        << "SEED number\n"
        << "GENERATE HOT|SCAN|CHANGING|RANDOM request-count\n"
        << "GENERATE ZIPF key-count request-count s\n"
        << "SAVEWORKLOAD path\n"
        << "REPLAY LAST | REPLAY FILE path | REPLAY type request-count [hot-size]\n"
        << "REPLAY ZIPF key-count request-count s\n"
        << "COMPARE LAST | COMPARE type request-count [hot-size]\n"
        << "COMPARE ZIPF key-count request-count s\n"
        << "EXPORT path.csv\n"
        << "HELP | EXIT\n";
}

std::vector<Result> compareWorkload(
    const std::vector<Request>& requests,
    std::size_t capacity,
    const std::string& workloadName,
    std::size_t window,
    std::size_t interval) {
    return {
        runWorkload(requests, capacity, Policy::FIFO, {}, false, workloadName),
        runWorkload(requests, capacity, Policy::LRU, {}, false, workloadName),
        runWorkload(requests, capacity, Policy::LFU, {}, false, workloadName),
        runWorkload(requests, capacity, Policy::LRU, {}, true, workloadName, window, interval),
    };
}

bool generateNamedWorkload(
    const std::string& name,
    std::istringstream& input,
    std::mt19937& random,
    std::vector<Request>& workload,
    std::string& workloadName) {
    std::string firstNumber;
    if (!(input >> firstNumber)) {
        std::cout << "Missing workload parameters.\n";
        return false;
    }

    std::size_t count = 0;
    std::size_t keyCount = 4;
    double exponent = 1.0;
    if (upper(name) == "ZIPF") {
        std::string countText;
        if (!parsePositive(firstNumber, keyCount)
            || !(input >> countText)
            || !parsePositive(countText, count)
            || !(input >> exponent)
            || !std::isfinite(exponent)
            || exponent < 0.0) {
            std::cout << "Usage: GENERATE ZIPF key-count request-count s (s >= 0)\n";
            return false;
        }
    } else {
        if (!parsePositive(firstNumber, count)) {
            std::cout << "Request count must be a positive integer.\n";
            return false;
        }
        std::string hotText;
        if (input >> hotText && !parsePositive(hotText, keyCount)) {
            std::cout << "Hot-set size must be a positive integer.\n";
            return false;
        }
    }

    workload = makeWorkload(name, count, random, keyCount, exponent);
    if (workload.empty()) {
        std::cout << "Unknown workload or invalid parameters.\n";
        return false;
    }
    workloadName = upper(name);
    std::cout << "Generated " << workload.size() << " GET requests.\n";
    return true;
}

bool generateFromInput(
    std::istringstream& input,
    std::mt19937& random,
    std::vector<Request>& workload,
    std::string& workloadName) {
    std::string name;
    if (!(input >> name)) {
        std::cout << "Usage: GENERATE type count | GENERATE ZIPF key-count request-count s\n";
        return false;
    }
    return generateNamedWorkload(name, input, random, workload, workloadName);
}

} // namespace

int main() {
    std::unique_ptr<Cache> cache;
    std::vector<Request> workload;
    std::string workloadName;
    std::vector<Result> results;
    std::mt19937 random(4051);

    std::cout << "Adaptive Cache Engine. Type HELP for commands.\n";
    std::string line;
    while (std::cout << "> " && std::getline(std::cin, line)) {
        std::istringstream input(line);
        std::string command;
        std::string first;
        std::string second;
        if (!(input >> command)) {
            continue;
        }
        command = upper(command);

        if (command == "EXIT" || command == "QUIT") {
            break;
        }
        if (command == "HELP") {
            printHelp();
            continue;
        }
        if (command == "CREATE") {
            std::size_t capacity = 0;
            if (!(input >> first) || !parsePositive(first, capacity)) {
                std::cout << "Capacity must be a positive integer.\n";
                continue;
            }
            cache = std::make_unique<Cache>(capacity);
            results.clear();
            std::cout << "Created a new cache with capacity " << capacity << ".\n";
            continue;
        }
        if (command == "SEED") {
            std::uint32_t seed = 0;
            if (!(input >> seed)) {
                std::cout << "Usage: SEED unsigned-integer\n";
                continue;
            }
            random.seed(seed);
            std::cout << "Seed set to " << seed << ".\n";
            continue;
        }
        if (command == "GENERATE") {
            generateFromInput(input, random, workload, workloadName);
            continue;
        }
        if (command == "SAVEWORKLOAD") {
            if (!(input >> first) || workload.empty() || !saveWorkload(first, workload)) {
                std::cout << "Usage: generate a workload, then SAVEWORKLOAD path\n";
            } else {
                std::cout << "Workload saved.\n";
            }
            continue;
        }
        if (command == "REPLAY" || command == "COMPARE") {
            if (!cache) {
                std::cout << "Create a cache first.\n";
                continue;
            }

            std::string source;
            if (!(input >> source)) {
                source = "LAST";
            }
            source = upper(source);
            if (source == "FILE") {
                if (!(input >> first)) {
                    std::cout << "Usage: REPLAY FILE path\n";
                    continue;
                }
                std::string error;
                workload = readWorkload(first, error);
                if (!error.empty()) {
                    std::cout << error << '\n';
                    continue;
                }
                workloadName = "FILE";
            } else if (source != "LAST") {
                if (!generateNamedWorkload(source, input, random, workload, workloadName)) {
                    continue;
                }
            }

            if (workload.empty()) {
                std::cout << "No workload available. Generate one first.\n";
                continue;
            }

            if (command == "REPLAY") {
                for (const auto& request : workload) {
                    std::string value;
                    if (request.op == "GET") {
                        if (!cache->get(request.key, value)) {
                            const std::string evicted = cache->put(request.key, request.key);
                            if (!evicted.empty()) {
                                std::cout << "GET miss filled " << request.key << "; evicted " << evicted << ".\n";
                            }
                        }
                    } else if (request.op == "PUT") {
                        cache->put(request.key, request.value);
                    } else if (request.op == "REMOVE") {
                        cache->remove(request.key);
                    }
                }
                cache->printStats();
            } else {
                results = compareWorkload(workload, cache->capacity(), workloadName,
                                          cache->windowSize(), cache->evaluationInterval());
                for (const auto& result : results) {
                    showResult(result);
                }
            }
            continue;
        }
        if (command == "EXPORT") {
            if (!(input >> first) || results.empty() || !saveCsv(first, results)) {
                std::cout << "Run COMPARE first and provide a writable CSV path.\n";
            } else {
                std::cout << "Comparison results appended to CSV.\n";
            }
            continue;
        }

        if (command == "MODE") {
            if (!cache || !(input >> first)) {
                std::cout << "Create a cache, then use MODE FIFO|LRU|LFU|ADAPTIVE.\n";
                continue;
            }
            first = upper(first);
            if (first == "FIFO") {
                cache->setMode(Policy::FIFO);
            } else if (first == "LRU") {
                cache->setMode(Policy::LRU);
            } else if (first == "LFU") {
                cache->setMode(Policy::LFU);
            } else if (first == "ADAPTIVE") {
                cache->setMode(Policy::LRU, true);
            } else {
                std::cout << "Unknown replacement policy.\n";
                continue;
            }
            std::cout << "Mode changed to " << first << ".\n";
            continue;
        }
        if (command == "WINDOW") {
            std::size_t window = 0;
            std::size_t interval = 0;
            if (!cache || !(input >> window >> interval)
                || !cache->setAdaptiveParameters(window, interval)) {
                std::cout << "Usage: create a cache, then WINDOW positive-W positive-E\n";
            } else {
                std::cout << "Adaptive parameters set: W=" << window << ", E=" << interval << ".\n";
            }
            continue;
        }
        if (command == "CLEAR") {
            if (cache) {
                cache->clear();
                std::cout << "Cache and statistics cleared.\n";
            } else {
                std::cout << "Create a cache first.\n";
            }
            continue;
        }
        if (command == "STATS") {
            if (cache) cache->printStats();
            else std::cout << "Create a cache first.\n";
            continue;
        }
        if (command == "DISPLAY") {
            if (!cache) {
                std::cout << "Create a cache first.\n";
                continue;
            }
            if (cache->policy() == Policy::FIFO) {
                std::cout << "FIFO order: oldest (HEAD) to newest (TAIL).\n";
            } else if (cache->policy() == Policy::LFU) {
                std::cout << "LFU order: least frequent first; ties use LRU.\n";
            } else {
                std::cout << "LRU order: most recent (MRU / HEAD) to least recent (LRU / TAIL).\n";
            }
            std::cout << "Size: " << cache->size() << '/' << cache->capacity() << '\n';
            for (const auto& [key, value] : cache->displayOrder()) {
                std::cout << key << " = " << value;
                if (cache->policy() == Policy::LFU) {
                    std::cout << " [frequency=" << cache->frequency(key) << ']';
                }
                std::cout << '\n';
            }
            continue;
        }

        if (command == "PUT" || command == "GET" || command == "REMOVE") {
            if (!cache) {
                std::cout << "Create a cache first.\n";
                continue;
            }
            if (!(input >> first)) {
                std::cout << "A key is required.\n";
                continue;
            }
            if (command == "PUT") {
                if (!(input >> second)) {
                    std::cout << "Usage: PUT key value\n";
                    continue;
                }
                const std::string evicted = cache->put(first, second);
                std::cout << "Stored " << first << ".\n";
                if (!evicted.empty()) {
                    std::cout << "Evicted " << evicted << ".\n";
                }
            } else if (command == "GET") {
                std::string value;
                if (cache->get(first, value)) std::cout << "HIT " << value << '\n';
                else std::cout << "MISS\n";
            } else {
                std::cout << (cache->remove(first) ? "Removed " : "Key not found: ") << first << '\n';
            }
            continue;
        }

        std::cout << "Unknown command. Type HELP.\n";
    }
    return 0;
}
