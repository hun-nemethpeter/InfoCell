#pragma once
#include "FinderLessons.h"
#include "cells/ToolFinder.h"
#include <algorithm>

namespace infocell::web {
// Inputs and outputs are live cells. Only their World-local IDs cross the bridge.
class FinderLab
{
    using Kind = ToolFinder::DescriptionKind;
    World& w;
    ID& k;
    std::vector<std::unique_ptr<Object>> examples;
    std::unique_ptr<List> output;
    std::unique_ptr<List> solutions;
    FinderLessons lessons;
    std::map<Id, int> exploredToolCounts;
    Json samples = Json::array();

    template<class T, class... Args>
    T& make(Args&... args)
    {
        auto cell = std::make_unique<T>(w, args...);
        auto& ref = *cell;
        examples.push_back(std::move(cell));
        return ref;
    }

    // Only offer bounded, complete expression trees from the hand-drawn program.
    // The editor also permits unfinished, cyclic and control-flow graphs.
    bool expression(CellI& cell, unsigned& remaining) const
    {
        if (!remaining) return false;
        --remaining;
        auto& type = cell.__type__();
        if (&type == &w.std.op.ConstVar) return cell.has(k.value);
        if (!type.has(k.primitiveTool)) return false;
        bool hasInput = false;
        for (auto& pair : cell.membersList()) {
            auto& field = pair[k.value];
            if (!field.has(k.role) || &field[k.role] != &w.std.op.Member.Role.input) continue;
            auto& key = pair[k.key];
            if (!cell.has(key) || !expression(cell[key], remaining)) return false;
            hasInput = true;
        }
        return hasInput;
    }

    static bool contains(CellI& list, CellI& value)
    {
        for (auto& item : list) {
            if (&item == &value) return true;
        }
        return false;
    }

public:
    FinderLab(World& world, Studio& studio)
        : w(world), k(w.id), lessons(w, studio)
    {
        auto& object = make<Op::ConstVar>(studio.pixel);
        auto& green = make<Op::ConstVar>(k.green);
        auto& get = make<Op::Get>(object, green);
        auto& five = make<Op::ConstVar>(w._5_);
        auto& seven = make<Op::ConstVar>(w._7_);
        auto& two = make<Op::ConstVar>(w._2_);
        auto& unknown = make<Op::UnknownVar>(studio.x);
        auto sample = [&](CellI& cell, const char* name, bool equation = false) {
            cell.label(name);
            samples.push_back({{"id", w.registry.id(&cell)}, {"source", "sample"}, {"equation", equation}});
        };
        sample(make<Op::Equal>(get, five), "pixel.green = 5");
        sample(make<Op::Equal>(get, seven), "pixel.green = 7");
        sample(make<Op::Equal>(get, unknown), "pixel.green = X");
        sample(get, "pixel.green");
        auto& sum = make<Op::Add>(unknown, two);
        sample(sum, "X + 2");
        sample(make<Op::Equal>(sum, five), "X + 2 = 5", true);
        sample(make<Op::Equal>(make<Op::Add>(two, unknown), five), "2 + X = 5", true);
    }

    Json loadLesson(int number) { return lessons.load(number); }

    Json inputs(const Program* program, const std::vector<ToolFinder*>& libraries) const
    {
        auto result = samples;
        lessons.appendInputs(result);
        if (program) {
            for (const auto& [name, id] : program->aliases) {
                auto* cell = w.registry.find(id);
                unsigned remaining = 128;
                if (cell && &cell->__type__() != &w.std.op.ConstVar && expression(*cell, remaining))
                    result.push_back({{"id", id}, {"source", "editor"}});
            }
        }
        std::set<std::pair<Id, Id>> seen;
        for (auto* finder : libraries) {
            for (auto* key : { &k.consequences, &k.selfBuilders }) {
                for (auto& pair : (*finder)[*key]) {
                    auto& entry = pair[k.value];
                    Id id = w.registry.id(&entry[k.effect]);
                    if (entry.has(k.tool) && seen.emplace(w.registry.id(key), id).second)
                        result.push_back({{"id", id}, {"source", key->label()}, {"tool", w.registry.id(&entry[k.tool])}});
                }
            }
        }
        return result;
    }

    Json run(const Json& request, const Json& catalog)
    {
        const auto action = request.at("action").get<std::string>();
        const auto index = request.at("index").get<std::string>();
        const auto id = request.at("input").get<Id>();
        auto* finder = dynamic_cast<ToolFinder*>(w.registry.find(request.at("finder").get<Id>()));
        if (!finder) throw std::invalid_argument("Invalid ToolFinder");

        const std::map<std::string, Kind> kinds = {{"consequences", Kind::consequence},
            {"selfBuilders", Kind::selfBuilder}, {"knowledge", Kind::knowledge}, {"solvers", Kind::solver}};
        if (!kinds.contains(index)) throw std::invalid_argument("Invalid ToolFinder index");
        const auto kind = kinds.at(index);
        auto input = std::find_if(catalog.begin(), catalog.end(), [&](const Json& item) {
            return item.at("id") == id && (!item.contains("tool") || item.at("source") == index);
        });
        if (input == catalog.end() || (kind == Kind::solver && !input->value("equation", false)))
            throw std::invalid_argument("Invalid ToolFinder input");
        if (input->contains("finder") && input->at("finder") != w.registry.id(finder))
            throw std::invalid_argument("Input belongs to another lesson");
        if (input->value("knowledgeOnly", false) && kind != Kind::knowledge)
            throw std::invalid_argument("Select Knowledge for this prompt");
        if (input->value("queryOnly", false) && (action != "match" || kind != Kind::knowledge))
            throw std::invalid_argument("Select Match in Knowledge");
        if (action == "register" && lessons.owns(finder))
            throw std::invalid_argument("Lesson facts are read-only");
        auto& effect = *w.registry.find(id);
        Json result = {{"action", action}, {"input", id}, {"index", index}};
        if (action == "serialize") {
            output.reset(&finder->serializeEffect(effect, kind));
        } else if (action == "match") {
            auto matches = finder->match(effect, kind);
            output = std::move(matches.entries);
            solutions = std::move(matches.results);
            result["results"] = w.registry.id(solutions.get());
        } else if (action == "register") {
            if (kind == Kind::knowledge) {
                finder->addPrompt(effect);
            } else if (kind == Kind::solver) {
                // Discovery is deterministic for the same set of tools. Avoid
                // rebuilding the solver chains on repeated Register clicks.
                auto& explored = exploredToolCounts[w.registry.id(finder)];
                const int count = static_cast<List&>((*finder)[k.tools]).size();
                if (explored != count) {
                    finder->exploreSlotManipulations();
                    explored = count;
                }
            } else {
                if (!input->contains("tool")) throw std::invalid_argument("Select a tool description");
                auto& tool = *w.registry.find(input->at("tool").get<Id>());
                if (!contains((*finder)[k.tools], tool)) finder->add(tool);
                result["tool"] = w.registry.id(&tool);
            }
            output.reset();
        } else {
            throw std::invalid_argument("Invalid ToolFinder action");
        }
        if (action != "match") solutions.reset();
        if (output) result["list"] = w.registry.id(output.get());
        return result;
    }
};
}
