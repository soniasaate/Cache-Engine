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