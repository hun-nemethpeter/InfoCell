#pragma once
#include "Snapshot.h"
#include <nlohmann/json.hpp>
#include <set>
#include <vector>

namespace infocell::web {

// Only roots produced by the studio can be attached. A body with frame
// references has to be entered through its original enclosing function.
struct StudioEntry {
    Id op;
    Id root;
    std::set<std::string> parameters;
    std::string indexParameter;
};

// An attachment borrows the program cells and owns the root invocation.
// Undo records graph writes, never the interpreter's control flow or frames.
class LiveOp {
    World& w;
    ID& k;
    Id body = 0;
    Id entry = 0;
    Id stack = 0;
    struct Change {
        Id cell;
        Id key;
        Id previous;
    };
    std::vector<Change> changes;
    std::set<std::pair<Id, Id>> recorded;
    std::set<Id> visited;

    // Use the ordinary frame teardown for an interrupted nested call too.
    struct FrameAccess : Object {
        using Object::releaseStackNode;
    };

    Id id(CellI& cell) const { return w.registry.id(&cell); }

    void save(CellI& cell, CellI& key)
    {
        auto slot = std::make_pair(id(cell), id(key));
        if (recorded.insert(slot).second)
            changes.push_back({slot.first, slot.second, cell.has(key) ? id(cell[key]) : 0});
    }

    void forget()
    {
        changes.clear();
        recorded.clear();
        visited.clear();
    }

public:
    explicit LiveOp(World& world)
        : w(world), k(w.id) {}

    bool attached() const { return entry != 0; }

    CellI& root(Id op) const
    {
        auto* cell = w.registry.find(entry);
        if (!cell || !op || op != body) throw std::invalid_argument("No matching live OP");
        return *cell;
    }

    nlohmann::json open(const StudioEntry& source, CellI* key, bool present)
    {
        auto* cell = w.registry.find(source.root);
        if (!cell || !w.registry.find(source.op)) throw std::invalid_argument("Expired studio cell");
        close();
        entry = source.root;
        body = source.op;
        nlohmann::json result = {{"root", entry}, {"op", body}};
        try {
            if (&cell->__type__() != &w.std.op.Function) return result;
            auto& fn = static_cast<Object&>(*cell);
            fn.createSelfStack();
            auto& node = fn[k.stack];
            stack = id(node);
            auto& input = node[k.value][k.input];
            for (const auto& name : source.parameters)
                if (name != source.indexParameter) input.set(w.name(name), w.pools.numbers.get(0));
            if (key) {
                // A real StdLib Index, with the same key cell in the frame and
                // the receiver. Its dynamic type is maintained by Index.insert.
                auto& receiver = *new Object(w, w.std.Index, w.name("constructor"), "self");
                auto& other = w.name("other");
                receiver.method(w.name("insert"), {k.key, other}, {k.value, w._7_});
                if (present) receiver.method(w.name("insert"), {k.key, *key}, {k.value, w._5_});
                input.set(k.self, receiver);
                auto& param = w.name(source.indexParameter);
                input.set(param, *key);
                result["index"] = {{"receiver", id(receiver)}, {"key", id(*key)}, {"other", id(other)},
                    {"parameter", id(param)}, {"initial", present}};
            }
            return result;
        } catch (...) {
            close();
            throw;
        }
    }

    void begin() { forget(); }

    void beforeStep(CellI& op, CellI* state)
    {
        if (!attached()) return;
        auto& type = op.__type__();
        const auto& ops = w.std.op;
        if (visited.insert(id(op)).second && &type != &ops.ConstVar) {
            for (auto* key : {&k.state, &k.previous, &k.status, &k.lastOp, &k.currentParam, &k.value})
                save(op, *key);
        }
        if ((&type == &ops.Set && state == &ops.Set.State.activateValue)
            || (&type == &ops.Erase && state == &ops.Erase.State.activateKey)) {
            save(op[k.cell][k.value], op[k.key][k.value]);
        }
    }

    void rewind()
    {
        // Retain the root frame and its input IDs. Children and their locals
        // may already have been freed by normal returns, so resolve by ID.
        if (auto* node = w.registry.find(stack)) {
            while (node->has(k.next)) node = &(*node)[k.next];
            while (id(*node) != stack) {
                auto& parent = (*node)[k.previous];
                FrameAccess::releaseStackNode(*node);
                node = &parent;
            }
        }
        for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
            auto* cell = w.registry.find(it->cell);
            auto* key = w.registry.find(it->key);
            if (!cell || !key) continue;
            auto* previous = w.registry.find(it->previous);
            if (cell->has(*key) && &(*cell)[*key] == previous) continue;
            if (previous) {
                cell->set(*key, *previous);
                if (key == &k.value && &cell->__type__() == &w.std.op.Get)
                    w.registry.cacheGet(*cell, *previous);
            } else if (cell->has(*key)) {
                cell->erase(*key);
            }
        }
        forget();
    }

    void close()
    {
        if (stack) {
            auto& fn = root(body);
            // The result itself may be a borrowed frame or local variable.
            const Id result = fn.has(k.value) ? id(fn[k.value]) : 0;
            Object::clearStack(fn);
            if (auto* value = w.registry.find(result)) fn.set(k.value, *value);
        }
        body = entry = stack = 0;
        forget();
    }
};
}
