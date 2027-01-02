#pragma once
#include "Program.h"
#include "cells/Compiler.h"
#include "cells/ToolFinder.h"

namespace infocell::web {

// One lazily compiled set of facts per lesson and World. Lessons use the same
// compiler, knowledge trie and Match operation as user-created finders.
class FinderLessons
{
    World& w;
    CellI& pixel;
    CellI& x;
    Object y, z, otherX, any;
    Set s, t;
    std::unique_ptr<Compiler> compiler;

    struct Lesson
    {
        ToolFinder finder;
        Json inputs = Json::array();
        Id query = 0;

        Lesson(World& w, int number) : finder(w)
        {
            finder.label("Match " + std::to_string(number));
        }
    };
    std::map<int, std::unique_ptr<Lesson>> loaded;

    void build(Lesson& lesson, int number)
    {
        if (!compiler) compiler = std::make_unique<Compiler>(w);
        auto& a = w.ast;
        auto& k = w.id;
        using Expr = Ast::Base;
        auto add = [&](Expr& source, const std::string& text, bool query = false) {
            auto& cell = compiler->compileAsPrompt(source);
            cell.label(text);
            Id id = w.registry.id(&cell);
            if (query) lesson.query = id;
            else lesson.finder.addPrompt(cell);
            lesson.inputs.push_back({{"id", id}, {"source", "lesson"}, {"lesson", number},
                {"finder", w.registry.id(&lesson.finder)}, {"query", query},
                {"queryOnly", query && (&cell.__type__() == &w.std.ast.Block || &cell.__type__() == &w.std.ast.For)}});
        };
        auto& X = a.unknown_(x);
        auto& Y = a.unknown_(y);
        auto& Z = a.unknown_(z);
        auto n = [&](int v) -> Expr& { return a._(w.pools.numbers.get(v)); };
        auto color = [&](CellI& key, Expr& value) -> Expr& {
            return a.equal(a.get(a._(pixel), a._(key)), value);
        };
        auto channel = [&](CellI& key, int value) {
            add(color(key, n(value)), "pixel." + key.label() + " = " + std::to_string(value));
        };
        auto at = [&](CellI& table, Expr& key, Expr& value) -> Expr& {
            return a.equal(a.get(a._(table), key), value);
        };
        auto fact = [&](CellI& table, int key, int value) {
            add(at(table, n(key), n(value)), table.label() + "[" + std::to_string(key) + "] = " + std::to_string(value));
        };
        auto header = [&](Set& table, List& values, const char* text) {
            add(a.for_("i", values).in(a._(table)), text);
        };
        auto& i = a.var_("i");
        switch (number) {
        case 1:
        case 2:
        case 3:
        case 4:
            channel(k.green, 5);
            if (number == 2) channel(k.green, 7);
            if (number == 3) add(color(k.green, n(5)), "pixel.green = 5", true);
            else if (number == 4) add(color(k.blue, X), "pixel.blue = X", true);
            else add(color(k.green, X), "pixel.green = X", true);
            break;
        case 5:
        case 6:
        case 16:
            channel(k.green, 5);
            channel(k.blue, 7);
            if (number == 5) channel(k.green, 7);
            if (number == 16) {
                add(a.block(color(k.green, X), color(k.blue, a.unknown_(otherX))),
                    "pixel.green = X₁ ∧ pixel.blue = X₂", true);
            } else {
                add(a.block(color(k.green, X), color(k.blue, X)), "pixel.green = X ∧ pixel.blue = X", true);
            }
            break;
        case 7:
            fact(s, 1, 7);
            fact(s, 2, 5);
            add(at(s, X, Y), "A[X] = Y", true);
            break;
        case 8:
            fact(s, 1, 1);
            fact(s, 2, 3);
            fact(s, 3, 3);
            add(at(s, X, X), "A[X] = X", true);
            break;
        case 9:
        case 10:
            fact(s, 1, 5);
            fact(s, 2, 7);
            fact(t, 5, 3);
            fact(t, 7, 4);
            fact(t, 8, 9);
            if (number == 9) add(a.block(at(s, X, Y), at(t, Y, Z)), "A[X] = Y ∧ B[Y] = Z", true);
            else add(a.block(at(s, X, Y), at(t, Y, n(4))), "A[X] = Y ∧ B[Y] = 4", true);
            break;
        case 11:
            channel(k.green, 5);
            add(color(k.green, a.unknown_(any)), "pixel.green = *");
            add(color(k.green, X), "pixel.green = X", true);
            break;
        case 12:
            channel(k.green, 2);
            channel(k.green, 3);
            fact(s, 2, 7);
            fact(s, 3, 8);
            add(a.block(color(k.green, X), a.let_("i", X), at(s, i, n(7))),
                "pixel.green = X ∧ let i = X ∧ A[i] = 7", true);
            break;
        case 13:
        case 14:
        case 15:
            if (number == 14) header(s, w.list(n(1)), "A · [1]");
            header(s, w.list(n(1), n(2)), "A · [1, 2]");
            fact(s, 1, 3);
            fact(s, 1, 5);
            fact(s, 2, 5);
            if (number == 15) {
                header(t, w.list(n(3)), "B · [3]");
                fact(t, 3, 5);
                auto& inner = a.for_(i).in(a._(t))(at(t, i, X));
                add(a.for_(i).in(a._(s))(a.block(inner, at(s, i, X))),
                    "for i in A { for i in B { B[i] = X } ∧ A[i] = X }", true);
            } else {
                add(a.for_(i).in(a._(s))(at(s, i, X)), "for i in A { A[i] = X }", true);
            }
            break;
        }
    }

public:
    FinderLessons(World& w, CellI& pixel, CellI& x) :
        w(w), pixel(pixel), x(x), y(w, w.std.Number, "Y"), z(w, w.std.Number, "Z"),
        otherX(w, w.std.Number, "X"), any(w, w.std.Number, "*"),
        s(w, w.std.Number, "A"), t(w, w.std.Number, "B") {}

    Json load(int number)
    {
        if (number < 1 || number > 16) throw std::invalid_argument("Invalid Match lesson");
        auto& lesson = loaded[number];
        if (!lesson) {
            auto next = std::make_unique<Lesson>(w, number);
            build(*next, number);
            lesson = std::move(next);
        }
        return {{"number", number}, {"finder", w.registry.id(&lesson->finder)}, {"input", lesson->query}};
    }

    bool owns(ToolFinder* finder) const
    {
        for (auto& [number, lesson] : loaded) {
            if (lesson && &lesson->finder == finder) return true;
        }
        return false;
    }

    void appendInputs(Json& inputs) const
    {
        for (auto& [number, lesson] : loaded) {
            if (lesson) for (auto& item : lesson->inputs) inputs.push_back(item);
        }
    }
};
}
