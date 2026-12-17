#pragma once

#include "cache.hpp"

#include <random>
#include <string>
#include <vector>

struct Request {
    std::string op;
    std::string key;
    std::string value;
};

struct Result {
    std::string mode;
    std::string workloadName;
    Stats stats;
    std::uint64_t switches = 0;
    std::size_t capacity = 0;
    std::size_t requests = 0;
};

std::string upper(std::string);
std::string policyName(Policy);

std::vector<Request> makeWorkload(
    std::string name,
    std::size_t count,
    std::mt19937& random,
    std::size_t hotSetSize = 4,
    double zipfExponent = 1.0);

std::vector<Request> readWorkload(const std::string& path, std::string& error);
bool saveWorkload(const std::string& path, const std::vector<Request>& requests);

Result runWorkload(
    const std::vector<Request>& requests,
    std::size_t capacity,
    Policy policy,
    const std::vector<std::pair<std::string, std::string>>& initial = {},
    bool adaptive = false,
    const std::string& workloadName = {},
    std::size_t window = 100,
    std::size_t interval = 25);

void showResult(const Result&);
bool saveCsv(const std::string& path, const std::vector<Result>& results);
bool parsePositive(const std::string&, std::size_t&);
