#include "workload.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace {

std::string trimLeft(std::string value) {
    if (!value.empty() && value.back() == '\r') {
        value.pop_back();
    }
    const auto first = value.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        return {};
    }
    value.erase(0, first);
    return value;
}

std::string csvField(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) {
        return value;
    }

    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (const char character : value) {
        if (character == '"') {
            escaped.push_back('"');
        }
        escaped.push_back(character);
    }
    escaped.push_back('"');
    return escaped;
}

} // namespace

std::string upper(std::string value) {
    for (char& character : value) {
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    }
    return value;
}

std::string policyName(Policy policy) {
    switch (policy) {
    case Policy::FIFO: return "FIFO";
    case Policy::LRU: return "LRU";
    case Policy::LFU: return "LFU";
    }
    return "UNKNOWN";
}

std::vector<Request> makeWorkload(
    std::string name,
    std::size_t count,
    std::mt19937& random,
    std::size_t hotSetSize) {
    name = upper(std::move(name));
    hotSetSize = std::max<std::size_t>(1, hotSetSize);

    std::vector<Request> requests;
    requests.reserve(count);
    std::uniform_int_distribution<std::size_t> hotKey(0, hotSetSize - 1);

    if (name == "HOT") {
        for (std::size_t i = 0; i < count; ++i) {
            requests.push_back({"GET", "K" + std::to_string(i % hotSetSize), {}});
        }
    } else if (name == "SCAN") {
        for (std::size_t i = 0; i < count; ++i) {
            requests.push_back({"GET", "K" + std::to_string(i), {}});
        }
    } else if (name == "CHANGING") {
        const std::size_t phaseLength = std::max<std::size_t>(1, count / 4);
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t phase = i / phaseLength;
            const std::size_t key = phase * hotSetSize + hotKey(random);
            requests.push_back({"GET", "K" + std::to_string(key), {}});
        }
    } else if (name == "RANDOM") {
        const std::size_t domainSize = std::max<std::size_t>(1, count / 2);
        std::uniform_int_distribution<std::size_t> key(0, domainSize - 1);
        for (std::size_t i = 0; i < count; ++i) {
            requests.push_back({"GET", "K" + std::to_string(key(random)), {}});
        }
    }

    return requests;
}

std::vector<Request> readWorkload(const std::string& path, std::string& error) {
    std::ifstream input(path);
    if (!input) {
        error = "Cannot open workload file: " + path;
        return {};
    }

    std::vector<Request> requests;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream parser(line);
        std::string operation, key;
        if (!(parser >> operation)) {
            continue;
        }
        operation = upper(operation);
        if (operation == "GET" || operation == "REMOVE") {
            if (!(parser >> key)) {
                error = "Missing key at line " + std::to_string(lineNumber);
                return {};
            }
            requests.push_back({operation, key, {}});
        } else if (operation == "PUT") {
            if (!(parser >> key)) {
                error = "PUT requires a key and value at line " + std::to_string(lineNumber);
                return {};
            }
            std::string value;
            std::getline(parser, value);
            value = trimLeft(std::move(value));
            if (value.empty()) {
                error = "PUT requires a key and value at line " + std::to_string(lineNumber);
                return {};
            }
            requests.push_back({operation, key, value});
        } else {
            error = "Unknown operation at line " + std::to_string(lineNumber) + ": " + operation;
            return {};
        }
    }
    return requests;
}

bool saveWorkload(const std::string& path, const std::vector<Request>& requests) {
    std::ofstream output(path);
    if (!output) {
        return false;
    }
    for (const auto& request : requests) {
        output << request.op << ' ' << request.key;
        if (request.op == "PUT") {
            output << ' ' << request.value;
        }
        output << '\n';
    }
    return static_cast<bool>(output);
}

Result runWorkload(
    const std::vector<Request>& requests,
    std::size_t capacity,
    Policy policy,
    const std::vector<std::pair<std::string, std::string>>& initial,
    bool adaptive,
    const std::string& workloadName,
    std::size_t window,
    std::size_t interval) {
    Cache cache(capacity);
    cache.setMode(policy, adaptive);
    if (adaptive) {
        cache.setAdaptiveParameters(window, interval);
    }
    for (const auto& [key, value] : initial) {
        cache.put(key, value);
    }

    for (const auto& request : requests) {
        std::string value;
        if (request.op == "GET") {
            if (!cache.get(request.key, value)) {
                // Benchmark replay models a cache fill after the backing store serves a miss.
                cache.put(request.key, request.key);
            }
        } else if (request.op == "PUT") {
            cache.put(request.key, request.value);
        } else if (request.op == "REMOVE") {
            cache.remove(request.key);
        }
    }

    return {adaptive ? "ADAPTIVE" : policyName(policy), workloadName,
            cache.stats(), cache.switches(), capacity, requests.size()};
}

void showResult(const Result& result) {
    std::cout << result.mode
              << " hits=" << result.stats.hits
              << " misses=" << result.stats.misses
              << " hit-rate=";
    if (result.stats.hits + result.stats.misses == 0) {
        std::cout << "N/A";
    } else {
        std::cout << std::fixed << std::setprecision(2) << Cache::hitRate(result.stats) << '%';
    }
    std::cout << " evictions=" << result.stats.evictions
              << " switches=" << result.switches << '\n';
}

bool saveCsv(const std::string& path, const std::vector<Result>& results) {
    std::ifstream existingFile(path);
    const bool hasContent = existingFile.good() && existingFile.peek() != std::ifstream::traits_type::eof();
    existingFile.close();

    std::ofstream output(path, std::ios::app);
    if (!output) {
        return false;
    }
    if (!hasContent) {
        output << "workload,mode,capacity,requests,hits,misses,hit_rate_percent,miss_rate_percent,evictions,switches\n";
    }

    for (const auto& result : results) {
        const double total = static_cast<double>(result.stats.hits + result.stats.misses);
        const double missRate = total == 0.0 ? 0.0 : 100.0 * result.stats.misses / total;
        output << csvField(result.workloadName) << ',' << csvField(result.mode) << ','
               << result.capacity << ',' << result.requests << ','
               << result.stats.hits << ',' << result.stats.misses << ','
               << Cache::hitRate(result.stats) << ',' << missRate << ','
               << result.stats.evictions << ',' << result.switches << '\n';
    }
    return static_cast<bool>(output);
}

bool parsePositive(const std::string& value, std::size_t& parsed) {
    try {
        if (value.empty() || value.front() == '-') {
            return false;
        }
        std::size_t consumed = 0;
        const auto number = std::stoull(value, &consumed);
        if (consumed != value.size() || number == 0 || number > 100'000'000ULL) {
            return false;
        }
        parsed = static_cast<std::size_t>(number);
        return true;
    } catch (...) {
        return false;
    }
}
