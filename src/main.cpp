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