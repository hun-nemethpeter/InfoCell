#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <unordered_set>

namespace infocell::cells {
class CellI;

// IDs are unique for one World, independent of allocator address reuse.
// Entry zero is reserved for an absent target.
class CellRegistry {
public:
    using Id = std::uint32_t;
    void add(CellI* cell) {
        ids.emplace(cell, static_cast<Id>(cells.size()));
        cells.push_back(cell);
    }
    void remove(CellI* cell);
    void cacheGet(CellI& op, CellI& value);
    Id id(const CellI* cell) const {
        auto it = ids.find(cell);
        return it == ids.end() ? 0 : it->second;
    }
    CellI* find(Id id) const { return id < cells.size() ? cells[id] : nullptr; }
    size_t limit() const { return cells.size(); }
    size_t size() const { return ids.size(); }
private:
    // An op::Get may outlive the stack frame it just read.
    std::unordered_map<CellI*, CellI*> cached;
    std::unordered_map<CellI*, std::unordered_set<CellI*>> readers;
    void detach(CellI* op);
    std::vector<CellI*> cells{nullptr};
    std::unordered_map<const CellI*, Id> ids;
};
}
