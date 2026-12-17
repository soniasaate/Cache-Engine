#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

enum class Policy { FIFO, LRU, LFU };

struct Stats {
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
};

class Cache {
    struct Node;
    struct Link {
        Node* owner = nullptr;
        Link* prev = nullptr;
        Link* next = nullptr;
    };
    struct Node : Link {
        std::string key;
        std::string value;
        std::uint64_t frequency = 1;
        Link fifoLink;
        Link lruLink;
        Link freqLink;
    };
    struct FrequencyBucket {
        Link root;
        std::size_t size = 0;
    };

    std::size_t capacity_;
    Policy policy_ = Policy::LRU;
    bool adaptive_ = false;
    std::unordered_map<std::string, Node*> data_;
    Link fifoRoot_;
    Link lruRoot_;
    std::map<std::uint64_t, FrequencyBucket> frequencyBuckets_;
    std::uint64_t minFrequency_ = 0;
    FrequencyBucket* minBucket_ = nullptr;
    Stats stats_;
    std::vector<std::string> windowBuffer_;
    std::size_t windowHead_ = 0;
    std::size_t windowCount_ = 0;
    std::size_t windowSize_ = 100;
    std::size_t evaluateEvery_ = 25;
    std::size_t sinceEvaluation_ = 0;
    std::uint64_t switches_ = 0;

    static void initialize(Link&);
    static void insertBefore(Link&, Link&);
    static void unlink(Link&);
    void touchRecency(Node&);
    void touch(Node&);
    void removeNode(Node&);
    std::vector<std::string> recentWindow() const;
    void observe(const std::string&);

public:
    explicit Cache(std::size_t capacity);
    ~Cache();
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;

    std::size_t capacity() const;
    std::size_t size() const;
    const Stats& stats() const;
    Policy policy() const;
    bool adaptive() const;
    std::uint64_t switches() const;
    std::size_t windowSize() const;
    std::size_t evaluationInterval() const;
    std::uint64_t frequency(const std::string&) const;

    void setMode(Policy, bool adaptive = false);
    bool setAdaptiveParameters(std::size_t window, std::size_t interval);
    std::string put(const std::string& key, const std::string& value);
    bool get(const std::string& key, std::string& value);
    bool remove(const std::string& key);
    void clear();

    std::vector<std::pair<std::string, std::string>> entries() const;
    std::vector<std::pair<std::string, std::string>> displayOrder() const;
    void printStats() const;
    static double hitRate(const Stats&);
};
