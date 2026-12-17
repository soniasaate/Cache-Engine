#include "workload.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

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
    std::size_t hotSetSize,
    double zipfExponent) {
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
    } else if (name == "ZIPF") {
        if (!std::isfinite(zipfExponent) || zipfExponent < 0.0) {
            return {};
        }

        std::vector<double> probabilities(hotSetSize);
        double probabilitySum = 0.0;
        for (std::size_t rank = 1; rank <= hotSetSize; ++rank) {
            const double weight = 1.0 / std::pow(static_cast<double>(rank), zipfExponent);
            probabilities[rank - 1] = weight;
            probabilitySum += weight;
        }
        for (double& probability : probabilities) {
            probability /= probabilitySum;
        }

        std::discrete_distribution<std::size_t> key(probabilities.begin(), probabilities.end());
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
        std::string operation, key, value;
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
            if (!(parser >> key >> value)) {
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
