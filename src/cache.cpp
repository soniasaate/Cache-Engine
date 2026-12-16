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