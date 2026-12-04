#ifndef ROBIX_SESSION_RESOURCES_H
#define ROBIX_SESSION_RESOURCES_H

#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

class SessionResources {
    std::map<std::string, std::unique_ptr<int32_t>> cells;

public:
    bool contains(const std::string& name) const { return cells.count(name) != 0; }
    void bind(const std::string& name, int32_t value) {
        if (!cells.emplace(name, std::make_unique<int32_t>(value)).second)
            throw std::runtime_error("duplicate session binding '" + name + "'");
    }
    void update(const std::string& name, int32_t value) {
        const auto cell = cells.find(name);
        if (cell == cells.end()) throw std::runtime_error("expected an existing session-owned cell");
        *cell->second = value;
    }
    bool release(const std::string& name) { return cells.erase(name) != 0; }
    void clear() { cells.clear(); }
    size_t size() const { return cells.size(); }
    size_t payloadBytes() const { return size() * sizeof(int32_t); }
    auto begin() const { return cells.begin(); }
    auto end() const { return cells.end(); }
};

#endif
