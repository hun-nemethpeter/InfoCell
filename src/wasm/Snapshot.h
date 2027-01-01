#pragma once
#include "cells/World.h"
#include <unordered_set>
#include <chrono>

namespace infocell::web {
using namespace cells;
using Id = CellRegistry::Id;

// Full, address-independent graph. The directory is indexed by session ID.
// Each nonzero entry points to [address, typeId, nameId, edgeCount, (keyId,targetId)...].
// The type edge is stored once in the fixed header.
class Snapshot {
    World& w;
    CellRegistry& registry;
    std::unordered_map<std::string, Id> names;
    using Keys = std::vector<std::pair<Id,CellI*>>;
    std::unordered_map<CellI*, Keys> schemas;
    Keys& keys(CellI& cell, CellI& type) {
        auto [it, fresh] = schemas.try_emplace(&type);
        auto& keys = it->second;
        if (fresh && type.has(w.id.members)) {
            for (auto& pair : cell.membersList()) {
                auto& key = pair[w.id.key];
                Id id = registry.id(&key);
                if (id && &key != &w.id.__type__) keys.emplace_back(id, &key);
            }
        }
        return keys;
    }
    Id intern(const std::string& name) {
        if (name.empty()) return 0;
        auto [it, fresh] = names.try_emplace(name, labels.size());
        if (fresh) labels.push_back(name);
        return it->second;
    }
public:
    std::vector<std::string> labels{""};
    std::vector<Id> data;
    double millis = 0;
    size_t lazyCreated = 0;
    size_t errors = 0, dangling = 0, edges = 0;
    std::vector<std::string> diagnostics;
    explicit Snapshot(World& world) : w(world), registry(world.registry) {}
    void read() {
        auto started=std::chrono::steady_clock::now();
        auto initial=registry.limit();
        // Resolving a lazy String or Number can create additional cells. Restart
        // once they have been interned so both ends belong to this same snapshot.
        for(int pass = 0; pass < 12; ++pass) {
            const size_t limit = registry.limit();
            errors = dangling = edges = 0;
            diagnostics.clear();
            schemas.clear();
            data.clear();
            data.reserve(limit + 11 * registry.size());
            data.resize(limit, 0);
            data[0] = limit;
            for (Id i=1; i<limit; ++i) {
                CellI* c = registry.find(i);
                if (!c) continue;
                const auto row = data.size();
                data[i] = row;
                data.push_back(static_cast<Id>(reinterpret_cast<uintptr_t>(c)));
                data.push_back(0);
                data.push_back(intern(c->label()));
                data.push_back(0);
                try {
                    auto& type = c->__type__();
                    Id tid = registry.id(&type);
                    data[row+1] = tid;
                    if (!tid) { ++dangling; if (diagnostics.size()<8) diagnostics.push_back(std::string(typeid(*c).name())+" "+std::to_string(i)+" type "+std::to_string(reinterpret_cast<uintptr_t>(&type))); continue; }
                    ++edges;
                    if (c == &w.ap) continue; // experimental ActivationPointer
                    for (auto [kid,key] : keys(*c,type)) {
                        if (!c->has(*key)) continue;
                        Id dest = registry.id(&c->get(*key));
                        if (!dest) {
                            if (diagnostics.size()<8)
                                diagnostics.push_back(std::to_string(i)+" "+c->label()+" "+type.label()+"."+key->label());
                            ++dangling; continue;
                        }
                        data.push_back(kid);
                        data.push_back(dest);
                        ++data[row+3]; ++edges;
                    }
                } catch (const char* e) {
                    ++errors;
                    if (diagnostics.size()<8)
                        diagnostics.push_back(std::to_string(i)+" "+c->label()+" "+e);
                }
            }
            if (limit == registry.limit()) {
                millis=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
                lazyCreated=limit-initial;
                return;
            }
        }
        throw std::runtime_error("Graph did not stabilize after resolving lazy cells");
    }
};
}
