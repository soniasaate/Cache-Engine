#include "cache.hpp"

#include <stdexcept>

void Cache::initialize(Link& root) {
    root.prev = &root;
    root.next = &root;
}

void Cache::insertBefore(Link& position, Link& link) {
    link.prev = position.prev;
    link.next = &position;
    position.prev->next = &link;
    position.prev = &link;
}

void Cache::unlink(Link& link) {
    link.prev->next = link.next;
    link.next->prev = link.prev;
    link.prev = nullptr;
    link.next = nullptr;
}

Cache::Cache(std::size_t capacity) : capacity_(capacity) {
    if (capacity == 0) {
        throw std::invalid_argument("Cache capacity must be positive");
    }
    initialize(fifoRoot_);
    initialize(lruRoot_);
}

Cache::~Cache() {
    clear();
}

std::size_t Cache::capacity() const { return capacity_; }
std::size_t Cache::size() const { return data_.size(); }
const Stats& Cache::stats() const { return stats_; }
Policy Cache::policy() const { return policy_; }

void Cache::setMode(Policy policy) {
    policy_ = policy;
}

void Cache::touchRecency(Node& node) {
    unlink(node.lruLink);
    insertBefore(lruRoot_, node.lruLink);
}

void Cache::removeNode(Node& node) {
    unlink(node.fifoLink);
    unlink(node.lruLink);
    data_.erase(node.key);
    delete &node;
}

std::string Cache::put(const std::string& key, const std::string& value) {
    const auto existing = data_.find(key);
    if (existing != data_.end()) {
        existing->second->value = value;
        if (policy_ == Policy::LRU) {
            touchRecency(*existing->second);
        }
        return {};
    }

    std::string evictedKey;
    if (data_.size() == capacity_) {
        Node* victim = nullptr;
        if (policy_ == Policy::FIFO) {
            victim = fifoRoot_.next->owner;
        } else {
            victim = lruRoot_.next->owner;
        }

        if (victim != nullptr) {
            evictedKey = victim->key;
            removeNode(*victim);
            ++stats_.evictions;
        }
    }

    auto* node = new Node;
    node->key = key;
    node->value = value;
    node->fifoLink.owner = node;
    node->lruLink.owner = node;

    insertBefore(fifoRoot_, node->fifoLink);
    insertBefore(lruRoot_, node->lruLink);
    data_[key] = node;
    return evictedKey;
}

bool Cache::get(const std::string& key, std::string& value) {
    const auto item = data_.find(key);
    if (item == data_.end()) {
        ++stats_.misses;
        return false;
    }
    ++stats_.hits;
    value = item->second->value;
    if (policy_ == Policy::LRU) {
        touchRecency(*item->second);
    }
    return true;
}

bool Cache::remove(const std::string& key) {
    const auto item = data_.find(key);
    if (item == data_.end()) {
        return false;
    }
    removeNode(*item->second);
    return true;
}

void Cache::clear() {
    for (auto& item : data_) {
        delete item.second;
    }
    data_.clear();
    frequencyBuckets_.clear();
    initialize(fifoRoot_);
    initialize(lruRoot_);
    stats_ = {};
    windowHead_ = 0;
    windowCount_ = 0;
    sinceEvaluation_ = 0;
    switches_ = 0;
    minFrequency_ = 0;
    minBucket_ = nullptr;
}

std::vector<std::pair<std::string, std::string>> Cache::entries() const {
    std::vector<std::pair<std::string, std::string>> result;
    for (Link* link = fifoRoot_.next; link != &fifoRoot_; link = link->next) {
        const auto* node = link->owner;
        result.emplace_back(node->key, node->value);
    }
    return result;
}

std::vector<std::pair<std::string, std::string>> Cache::displayOrder() const {
    std::vector<std::pair<std::string, std::string>> result;
    if (policy_ == Policy::LFU) {
        for (const auto& [frequency, bucket] : frequencyBuckets_) {
            (void)frequency;
            for (Link* link = bucket.root.next; link != &bucket.root; link = link->next) {
                result.emplace_back(link->owner->key, link->owner->value);
            }
        }
        return result;
    }

    if (policy_ == Policy::FIFO) {
        for (Link* link = fifoRoot_.next; link != &fifoRoot_; link = link->next) {
            result.emplace_back(link->owner->key, link->owner->value);
        }
    } else {
        for (Link* link = lruRoot_.prev; link != &lruRoot_; link = link->prev) {
            result.emplace_back(link->owner->key, link->owner->value);
        }
    }
    return result;
}

double Cache::hitRate(const Stats& stats) {
    const auto total = stats.hits + stats.misses;
    return total == 0 ? 0.0 : 100.0 * static_cast<double>(stats.hits) / total;
}

void Cache::printStats() const {
    const std::string mode = adaptive_
        ? "ADAPTIVE (" + std::string(policy_ == Policy::FIFO ? "FIFO" : "LRU") + ")"
        : (policy_ == Policy::FIFO ? "FIFO" : policy_ == Policy::LRU ? "LRU" : "LFU");

    std::cout << "Mode: " << mode << "\n"
              << "Capacity: " << capacity_ << "\n"
              << "Entries: " << size() << "\n"
              << "Hits: " << stats_.hits << "\n"
              << "Misses: " << stats_.misses << "\n"
              << "Hit rate: ";
    if (stats_.hits + stats_.misses == 0) {
        std::cout << "N/A\n";
    } else {
        std::cout << std::fixed << std::setprecision(2) << hitRate(stats_) << "%\n";
    }
    std::cout << "Evictions: " << stats_.evictions << "\n"
              << "Policy switches: " << switches_ << "\n"
              << "Adaptive W/E: " << windowSize_ << '/' << evaluateEvery_ << '\n';
}

std::vector<std::string> Cache::recentWindow() const {
    std::vector<std::string> result;
    result.reserve(windowCount_);
    for (std::size_t i = 0; i < windowCount_; ++i) {
        result.push_back(windowBuffer_[(windowHead_ + i) % windowSize_]);
    }
    return result;
}

std::vector<std::string> Cache::recentWindow() const {
    std::vector<std::string> result;
    result.reserve(windowCount_);
    for (std::size_t i = 0; i < windowCount_; ++i) {
        result.push_back(windowBuffer_[(windowHead_ + i) % windowSize_]);
    }
    return result;
}

bool Cache::setAdaptiveParameters(std::size_t window, std::size_t interval) {
    constexpr std::size_t maxParameter = 1'000'000;
    if (window == 0  interval == 0  window > maxParameter || interval > maxParameter) {
        return false;
    }

    windowSize_ = window;
    evaluateEvery_ = interval;
    windowBuffer_.assign(window, std::string{});
    windowHead_ = 0;
    windowCount_ = 0;
    sinceEvaluation_ = 0;
    return true;
}

void Cache::observe(const std::string& key) {
    if (!adaptive_) {
        return;
    }
    if (windowBuffer_.size() != windowSize_) {
        windowBuffer_.assign(windowSize_, std::string{});
    }

    const std::size_t writeIndex = (windowHead_ + windowCount_) % windowSize_;
    windowBuffer_[writeIndex] = key;
    if (windowCount_ < windowSize_) {
        ++windowCount_;
    } else {
        windowHead_ = (windowHead_ + 1) % windowSize_;
    }

    if (windowCount_ < windowSize_ || ++sinceEvaluation_ < evaluateEvery_) {
        return;
    }
    sinceEvaluation_ = 0;

    const auto requests = recentWindow();
    const auto simulate = [this, &requests](Policy policy) {
        Cache shadow(capacity_);
        shadow.setMode(policy);
        for (const auto& request : requests) {
            std::string ignored;
            if (!shadow.get(request, ignored)) {
                shadow.put(request, request);
            }
        }
        return shadow.stats();
    };

    const Stats fifoStats = simulate(Policy::FIFO);
    const Stats lruStats = simulate(Policy::LRU);
    Policy selected = policy_;
    if (fifoStats.hits > lruStats.hits) {
        selected = Policy::FIFO;
    } else if (lruStats.hits > fifoStats.hits) {
        selected = Policy::LRU;
    }

    if (selected != policy_) {
        policy_ = selected;
        ++switches_;
    }
}