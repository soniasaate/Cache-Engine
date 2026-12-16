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