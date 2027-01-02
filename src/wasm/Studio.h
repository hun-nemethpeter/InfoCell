#pragma once
#include "Program.h"
#include "cells/Compiler.h"
#include <utf8.h>

namespace infocell::web {

// A draft contains only syntax. Materialize it in the current World so that
// compiled operands and hand-built operations can share literal identities.
class Studio
{
    World& w;
    ID& k;
    struct Field {
        CellI* parameter;
        CellI* member;
    };
    struct Primitive {
        CellI* type;
        std::vector<Field> fields;
    };
    std::map<std::string, Primitive> primitives;
    std::map<std::string, std::unique_ptr<Index>> objects;
    std::map<std::string, std::unique_ptr<Object>> unknowns;
    std::map<std::string, Ast::Base*> sources;
    std::map<std::string, Json> results;
    std::unique_ptr<Compiler> compiler;
    std::vector<std::unique_ptr<Ast::Scope>> roots;
    std::set<Id> functions;
    std::set<Id> references;

    Id id(CellI& cell) const { return w.registry.id(&cell); }

    struct Syntax {
        size_t count = 0;
        bool control = false;
        bool unknown = false;
        std::set<std::string> parameters;
    };

    // Invalid combinations must never reach the compiler's internal assertions.
    void check(const Json& node, Syntax& syntax, unsigned depth, bool direct) const
    {
        // One parameter can expand to four Gets, four keys and a function reference.
        if (depth > (direct ? 40 : 32) || ++syntax.count > (direct ? 9 * 256 : 256))
            throw std::invalid_argument("Tree too large");
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        if (!args.is_array()) throw std::invalid_argument("Expected arguments");
        const auto n = args.size();
        bool valid = false;
        if (primitives.contains(kind)) {
            valid = n == primitives.at(kind).fields.size();
        } else if (kind == "Block" || kind == "If" || kind == "Return" || kind == "While") {
            syntax.control = true;
            valid = (kind == "Block" && n) || (kind == "If" && (n == 2 || n == 3))
                || (kind == "Return" && n <= 1) || (kind == "While" && n == 2);
        } else if (!n) {
            const auto& value = node.at("value");
            if (kind == "Number") {
                valid = value.is_number_integer() && value >= std::numeric_limits<int>::min()
                    && value <= std::numeric_limits<int>::max();
            } else if (kind == "Bool") {
                valid = value.is_boolean();
            } else if (kind == "FunctionRef" || kind == "Reference") {
                valid = value.is_number_unsigned() && value.get<uint64_t>() <= std::numeric_limits<Id>::max()
                    && w.registry.find(value.get<Id>());
                if (kind == "FunctionRef") {
                    valid = valid && direct && functions.contains(value.get<Id>());
                    syntax.control = true;
                } else {
                    valid = valid && references.contains(value.get<Id>());
                }
            } else if (kind == "Key" || kind == "Object" || kind == "UnknownVar" || (kind == "Parameter" && !direct)) {
                const auto name = value.get<std::string>();
                valid = !name.empty() && name.size() <= 128 && name.find('\0') == std::string::npos;
                // Interning an unreadable string would break every subsequent
                // graph snapshot, even after the rejected draft was corrected.
                if (valid && (kind == "Key" || kind == "Parameter")) {
                    for (auto it = name.begin(); it != name.end();) w.pools.chars.get(utf8::next(it, name.end()));
                }
                if (kind == "UnknownVar") syntax.unknown = true;
                if (kind == "Parameter") {
                    valid = valid && name != "__type__" && name != "self";
                    syntax.parameters.insert(name);
                }
            }
        }
        if (!valid) throw std::invalid_argument("Invalid cell or operands: " + kind);
        for (const auto& child : args) check(child, syntax, depth + 1, direct);
    }

    CellI& literal(const std::string& kind, const Json& value)
    {
        if (kind == "Number") return w.pools.numbers.get(value.get<int>());
        if (kind == "Bool") return w.toCellBool(value.get<bool>());
        if (kind == "FunctionRef" || kind == "Reference") return *w.registry.find(value.get<Id>());
        const auto name = value.get<std::string>();
        if (kind == "Key") return w.name(name);
        if (kind == "UnknownVar") {
            if (name == "X") return x;
            auto& cell = unknowns[name];
            if (!cell) cell = std::make_unique<Object>(w, w.std.Number, name);
            return *cell;
        }
        if (name == "pixel") return pixel;
        auto& cell = objects[name];
        if (!cell) cell = std::make_unique<Index>(w, name);
        return *cell;
    }

    Ast::Base& ast(const Json& node)
    {
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        if (kind == "Block") {
            auto& list = *new List(w, w.std.ast.Base);
            for (const auto& arg : args) list.add(ast(arg));
            return *new Ast::Block(w, list);
        }
        if (kind == "If") {
            auto& branch = w.ast.if_(ast(args[0])).then_(ast(args[1]));
            if (args.size() == 3) branch.else_(ast(args[2]));
            return branch;
        }
        if (kind == "While") return w.ast.while_(ast(args[0])).do_(ast(args[1]));
        if (kind == "Return") return args.empty() ? w.ast.return_() : w.ast.return_(ast(args[0]));
        if (kind == "Parameter") return w.ast.parameter(w.name(node.at("value").get<std::string>()));
        if (args.empty()) {
            auto& value = literal(kind, node.at("value"));
            if (kind == "UnknownVar") return w.ast.unknown_(value);
            return w.ast._(value);
        }
        const auto& primitive = primitives.at(kind);
        auto& call = w.ast.call(w.ast.primitiveToolName(*primitive.type));
        for (size_t i = 0; i < args.size(); ++i) call(*primitive.fields[i].parameter, ast(args[i]));
        return call;
    }

    Object& op(const Json& node)
    {
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        auto create = [&](CellI& type) -> Object& {
            auto& cell = *new Object(w, type);
            cell.set(k.state, w.std.op.State.ready);
            return cell;
        };
        if (kind == "Block") {
            auto& block = create(w.std.op.Block);
            Object* previous = nullptr;
            for (const auto& arg : args) {
                auto& link = create(w.std.op.Activate);
                link.set(k.input, op(arg));
                link.set(k.parent, block);
                if (previous) previous->set(k.next, link);
                else block.set(k.input, link);
                previous = &link;
            }
            return block;
        }
        if (kind == "If" || kind == "While") {
            auto& branch = kind == "If" ? create(w.std.op.If) : create(w.std.op.While);
            branch.set(k.condition, op(args[0]));
            branch.set(kind == "If" ? k.then : k.statement, op(args[1]));
            if (args.size() == 3) branch.set(k.else_, op(args[2]));
            return branch;
        }
        if (kind == "Return") {
            auto& ret = create(w.std.op.Return);
            if (!args.empty()) ret.set(k.result, op(args[0]));
            return ret;
        }
        if (args.empty()) {
            auto& value = literal(kind, node.at("value"));
            if (kind != "UnknownVar") return w.op.const_(value);
            auto& unknown = w.op.unknown_(value);
            unknown.set(k.state, w.std.op.State.missingInput);
            unknown.set(k.type, value.__type__());
            return unknown;
        }
        const auto& primitive = primitives.at(kind);
        auto& result = create(*primitive.type);
        for (size_t i = 0; i < args.size(); ++i) {
            auto& child = op(args[i]);
            result.set(*primitive.fields[i].member, child);
            if (&child[k.state] == &w.std.op.State.missingInput) result.set(k.state, w.std.op.State.missingInput);
        }
        return result;
    }

    Object& compile(Ast::Base& body, const Syntax& syntax)
    {
        // Compile just this definition, retaining earlier functions and their
        // scopes for references in existing graphs and registered descriptions.
        if (!library) library = std::make_unique<Library>(w, "studio");
        auto& root = *roots.emplace_back(std::make_unique<Ast::Scope>(w, "root"));
        library->set(k.scope, root);
        const auto name = "run" + std::to_string(roots.size());
        auto& function = root.add<Ast::Scope>("studio").add<Ast::Function>(name);
        for (const auto& key : syntax.parameters)
            function.addParameter(w.ast.parameterDeclaration(key, w.ast._(w.std.Cell)));
        function.instructions(body);
        compiler->compile(*library);
        return library->getFunction("studio::" + name);
    }

public:
    // Share named literals with the built-in ToolFinder examples.
    Object pixel;
    Object x;
    std::unique_ptr<Library> library;
    Json inputs = Json::array();

    explicit Studio(World& world)
        : w(world), k(w.id), pixel(w, w.arc.Color, "pixel"), x(w, w.std.Number, "X")
    {
    }

    Json schema(const Program& program)
    {
        // Preserve the identity of constants imported from the program canvas.
        references.clear();
        for (const auto& [alias, ref] : program.aliases) {
            if (!program.cell(ref).has(k.state)) references.insert(ref);
        }
        Json fields = Json::object();
        for (const auto& [kind, type] : program.types) {
            if (!type->has(k.primitiveTool) || !type->has(k.ast) || !(*type)[k.ast].has(k.memberMapping)) continue;
            Primitive primitive{ type, {} };
            for (auto& pair : (*type)[k.ast][k.memberMapping]) {
                primitive.fields.push_back({ &pair[k.key], &pair[k.value] });
                fields[kind].push_back({{"ast", pair[k.key].label()}, {"op", pair[k.value].label()}});
            }
            if (!primitive.fields.empty()) primitives[kind] = std::move(primitive);
        }
        return fields;
    }

    const std::set<Id>& programReferences() const { return references; }

    Json run(const Json& request)
    {
        const auto action = request.at("action").get<std::string>();
        const bool direct = action == "op";
        const auto& tree = request.at("tree");
        Syntax syntax;
        check(tree, syntax, 1, direct);
        if (!direct && action != "ast" && action != "compile" && action != "compileAsPrompt")
            throw std::invalid_argument("Unknown studio action");
        if (action == "compile" && syntax.unknown) throw std::invalid_argument("UnknownVar requires compileAsPrompt");
        if (action == "compileAsPrompt" && (syntax.control || !syntax.parameters.empty()))
            throw std::invalid_argument("Control flow and parameters require compile");
        const auto serialized = tree.dump();
        const auto key = action + serialized;
        if (results.contains(key)) return results.at(key);

        Json result = {{"action", action}};
        CellI* output = nullptr;
        if (direct) {
            output = &op(tree);
        } else {
            // Both compiler entry points consume the same materialized AST.
            auto& source = sources[serialized];
            if (!source) source = &ast(tree);
            result["ast"] = id(*source);
            if (!compiler && action != "ast") compiler = std::make_unique<Compiler>(w);
            if (action == "compileAsPrompt") output = &compiler->compileAsPrompt(*source);
            if (action == "compile") {
                auto& fn = compile(*source, syntax);
                result["function"] = id(fn);
                functions.insert(id(fn));
                output = &fn[k.op];
            }
        }
        if (output) {
            result["op"] = id(*output);
            if (!syntax.control && syntax.parameters.empty() && primitives.contains(tree.at("kind").get<std::string>())) {
                result["finder"] = true;
                const bool equation = syntax.unknown && &output->__type__() == &w.std.op.Equal;
                inputs.push_back({{"id", id(*output)}, {"source", "studio"}, {"equation", equation}});
            }
        }
        return results.emplace(key, result).first->second;
    }
};
}
