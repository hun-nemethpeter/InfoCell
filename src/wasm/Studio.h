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
    std::map<std::pair<std::string, int>, std::unique_ptr<Object>> unknowns;
    std::map<std::string, Ast::Base*> sources;
    std::map<std::string, Json> results;
    std::map<Id, StudioEntry> entries;
    // Use the existing method compilation stages on a private declaration.
    // Recompiling the built-in Index would replace the methods of every user.
    struct MethodCompiler final : Compiler {
        using Compiler::Compiler;

        Object& method(Ast::Struct& owner, Ast::Function& source)
        {
            m_currentStruct = &owner;
            auto& resolved = resolveTypesInFunction(source, &owner);
            return static_cast<Object&>(compileInstructionsInFunction(resolved));
        }
    };
    std::map<Ast::Base*, Ast::Struct*> owners;
    std::unique_ptr<MethodCompiler> compiler;
    std::vector<std::unique_ptr<Ast::Scope>> roots;
    std::set<Id> functions;
    std::set<Id> references;

    Id id(CellI& cell) const { return w.registry.id(&cell); }

    struct Syntax {
        size_t count = 0;
        bool control = false;
        bool promptBlock = true;
        bool promptOnly = false;
        bool method = false;
        std::string parameter;
        bool unknown = false;
        std::set<std::string> parameters;
    };

    bool validName(const std::string& name) const
    {
        if (name.empty() || name.size() > 128 || name.find_first_not_of(' ') == std::string::npos) return false;
        // Reject unsupported characters before interning a string in this World.
        for (auto it = name.begin(); it != name.end();) w.pools.chars.get(utf8::next(it, name.end()));
        return true;
    }

    static bool constant(const Json& node)
    {
        const auto& kind = node.at("kind");
        return kind == "Number" || kind == "Bool" || kind == "Object" || kind == "Table"
            || kind == "Key" || kind == "Reference";
    }

    // Invalid combinations must never reach the compiler's internal assertions.
    void check(const Json& node, Syntax& syntax, unsigned depth, bool direct, bool statement = true) const
    {
        // One parameter can expand to four Gets, four keys and a function reference.
        if (depth > (direct ? 40 : 32) || ++syntax.count > (direct ? 9 * 256 : 256))
            throw std::invalid_argument("Tree too large");
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        if (!args.is_array()) throw std::invalid_argument("Expected arguments");
        const auto n = args.size();
        bool valid = false;
        if (!direct && (kind == "For" || kind == "VarDecl")) {
            syntax.control = syntax.promptOnly = true;
            if (!statement || !n || args[0].at("kind") != "Var")
                throw std::invalid_argument("Expected a local variable declaration");
            if (kind == "VarDecl") {
                if (n > 2) throw std::invalid_argument("Invalid let initializer");
            } else {
                // For(variable, container, [Values(...)], [statement]).
                // An absent list searches all headers. An empty list matches [].
                if (n < 3 || n > 4) throw std::invalid_argument("Expected a loop body or defaults");
                const bool defaults = args[2].at("kind") == "Values";
                if (defaults) {
                    const auto& items = args[2].at("args");
                    if (!items.is_array() || ++syntax.count > 256)
                        throw std::invalid_argument("Invalid loop defaults");
                    const bool header = n == 3;
                    if (header && !constant(args[1])) throw std::invalid_argument("Expected a constant container");
                    for (const auto& item : items) {
                        if (header && !constant(item)) throw std::invalid_argument("Expected constant defaults");
                        check(item, syntax, depth + 2, false, false);
                    }
                } else if (n != 3) throw std::invalid_argument("Invalid loop body");
                check(args[0], syntax, depth + 1, false, false);
                check(args[1], syntax, depth + 1, false, false);
                if (!defaults || n == 4) check(args.back(), syntax, depth + 1, false);
                return;
            }
            valid = true;
        } else if (kind == "Function") {
            syntax.control = syntax.method = true;
            syntax.promptBlock = false;
            syntax.parameter = node.at("parameter").get<std::string>();
            valid = depth == 1 && n == 1 && node.at("owner") == "Index"
                && validName(node.at("name")) && validName(syntax.parameter)
                && syntax.parameter != "self" && syntax.parameter != "__type__";
        } else if (kind == "Self" || kind == "Member") {
            valid = !direct && syntax.method && !n && (kind == "Self" || node.at("value") == "__type__");
        } else if (kind == "Call") {
            const auto& method = node.at("method");
            valid = syntax.method && n == 2 && (method == "hasMember" || method == "removeMember")
                && (direct || args[0].at("kind") == "Member");
        } else if (primitives.contains(kind)) {
            valid = n == primitives.at(kind).fields.size();
        } else if (kind == "Block" || kind == "If" || kind == "Return" || kind == "While") {
            syntax.control = true;
            if (kind != "Block" || !statement) syntax.promptBlock = false;
            valid = (kind == "Block" && n) || (kind == "If" && (n == 2 || n == 3))
                || (kind == "Return" && n <= 1) || (kind == "While" && n == 2);
        } else if (!n) {
            const auto& value = node.at("value");
            if (!direct && (kind == "Table" || kind == "Var")) {
                syntax.promptOnly = true;
                valid = kind == "Table" ? (value == "A" || value == "B") : validName(value.get<std::string>());
            } else if (kind == "Number") {
                valid = value.is_number_integer() && value >= std::numeric_limits<int>::min()
                    && value <= std::numeric_limits<int>::max();
            } else if (kind == "Bool") {
                valid = value.is_boolean();
            } else if (kind == "FunctionRef" || kind == "Reference") {
                valid = value.is_number_unsigned() && value.get<uint64_t>() <= std::numeric_limits<Id>::max()
                    && w.registry.find(value.get<Id>());
                if (kind == "FunctionRef") {
                    valid = direct && ((syntax.method && value == 0) || (valid && functions.contains(value.get<Id>())));
                    syntax.control = true;
                } else {
                    valid = valid && references.contains(value.get<Id>());
                }
            } else if (kind == "Key" || kind == "Object" || kind == "UnknownVar" || (kind == "Parameter" && !direct)) {
                const auto name = value.get<std::string>();
                valid = !name.empty() && name.size() <= 128 && name.find('\0') == std::string::npos;
                if (kind == "Key" || kind == "Parameter") valid = valid && validName(name);
                if (kind == "UnknownVar") {
                    syntax.unknown = true;
                    if (node.contains("slot"))
                        valid = valid && node.at("slot").is_number_integer() && (node.at("slot") == 1 || node.at("slot") == 2);
                }
                if (kind == "Parameter") {
                    valid = valid && name != "__type__" && name != "self"
                        && (!syntax.method || name == syntax.parameter);
                    syntax.parameters.insert(name);
                }
            }
        }
        if (!valid) throw std::invalid_argument("Invalid cell or operands: " + kind);
        for (const auto& child : args) check(child, syntax, depth + 1, direct, kind == "Block");
    }

    CellI& literal(const std::string& kind, const Json& node)
    {
        const auto& value = node.at("value");
        if (kind == "Number") return w.pools.numbers.get(value.get<int>());
        if (kind == "Bool") return w.toCellBool(value.get<bool>());
        if (kind == "FunctionRef" || kind == "Reference") return *w.registry.find(value.get<Id>());
        const auto name = value.get<std::string>();
        if (kind == "Key") return w.name(name);
        if (kind == "UnknownVar") return unknown(name, node.value("slot", 1));
        if (kind == "Table") return name == "A" ? tableA : tableB;
        if (name == "pixel") return pixel;
        auto& cell = objects[name];
        if (!cell) cell = std::make_unique<Index>(w, name);
        return *cell;
    }

    Ast::Base& ast(const Json& node)
    {
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        if (kind == "Function") {
            auto& owner = *new Ast::Struct(w, "Index");
            owner.set(k.compiledStruct, w.std.Index);
            auto& fn = owner.addMethod(node.at("name").get<std::string>());
            fn.addParameter(w.ast.parameterDeclaration(node.at("parameter").get<std::string>(), w.ast._(w.std.Cell)));
            fn.set(k.instructions, ast(args[0]));
            owners.emplace(&fn, &owner);
            return fn;
        }
        if (kind == "Var") return w.ast.var_(node.at("value").get<std::string>());
        if (kind == "VarDecl") {
            auto& variable = w.ast.var_(args[0].at("value").get<std::string>());
            return args.size() == 1 ? w.ast.let_(variable) : w.ast.let_(variable, ast(args[1]));
        }
        if (kind == "For") {
            auto& loop = w.ast.for_(ast(args[0])).in(ast(args[1]));
            size_t body = 2;
            if (args[2].at("kind") == "Values") {
                auto& defaults = *new List(w, w.std.ast.Base);
                for (const auto& item : args[2].at("args")) defaults.add(ast(item));
                loop.values(defaults);
                ++body;
            }
            if (body < args.size()) loop(ast(args[body]));
            return loop;
        }
        if (kind == "Self") return w.ast.self();
        if (kind == "Member") return w.ast.member(k.__type__);
        if (kind == "Call") return w.ast.call(ast(args[0]), node.at("method").get<std::string>())(k.key, ast(args[1]));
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
            auto& value = literal(kind, node);
            if (kind == "UnknownVar") return w.ast.unknown_(value);
            return w.ast._(value);
        }
        const auto& primitive = primitives.at(kind);
        auto& call = w.ast.call(w.ast.primitiveToolName(*primitive.type));
        for (size_t i = 0; i < args.size(); ++i) call(*primitive.fields[i].parameter, ast(args[i]));
        return call;
    }

    Object& op(const Json& node, Object* function = nullptr)
    {
        const auto kind = node.at("kind").get<std::string>();
        const auto& args = node.at("args");
        auto create = [&](CellI& type) -> Object& {
            auto& cell = *new Object(w, type);
            cell.set(k.state, w.std.op.State.ready);
            return cell;
        };
        if (kind == "Function") {
            auto& fn = create(w.std.op.Function);
            auto& name = w.name(node.at("name").get<std::string>());
            fn.label("fn Index::" + name.label());
            fn.set(k.name, name);
            fn.set(k.op, op(args[0], &fn));
            return fn;
        }
        if (kind == "Call") {
            // The interpreter activates the OPs stored directly in this map.
            // Op::call wraps its inputs in AST parameter initializers.
            auto& call = create(w.std.op.Call);
            auto& parameters = *new Map(w, w.std.Cell, w.std.Cell);
            parameters.add(k.self, op(args[0], function));
            parameters.add(k.key, op(args[1], function));
            call.set(k.method, w.op.const_(w.name(node.at("method").get<std::string>())));
            call.set(k.parameters, parameters);
            call.set(k.parentFunction, *function);
            return call;
        }
        if (kind == "FunctionRef" && function) return w.op.const_(*function);
        if (kind == "Block") {
            auto& block = create(w.std.op.Block);
            Object* previous = nullptr;
            for (const auto& arg : args) {
                auto& link = create(w.std.op.Activate);
                link.set(k.input, op(arg, function));
                link.set(k.parent, block);
                if (previous) previous->set(k.next, link);
                else block.set(k.input, link);
                previous = &link;
            }
            return block;
        }
        if (kind == "If" || kind == "While") {
            auto& branch = kind == "If" ? create(w.std.op.If) : create(w.std.op.While);
            branch.set(k.condition, op(args[0], function));
            branch.set(kind == "If" ? k.then : k.statement, op(args[1], function));
            if (args.size() == 3) branch.set(k.else_, op(args[2], function));
            return branch;
        }
        if (kind == "Return") {
            auto& ret = create(w.std.op.Return);
            if (!args.empty()) ret.set(k.result, op(args[0], function));
            return ret;
        }
        if (args.empty()) {
            auto& value = literal(kind, node);
            if (kind != "UnknownVar") return w.op.const_(value);
            auto& unknown = w.op.unknown_(value);
            unknown.set(k.state, w.std.op.State.missingInput);
            unknown.set(k.type, value.__type__());
            return unknown;
        }
        const auto& primitive = primitives.at(kind);
        auto& result = create(*primitive.type);
        for (size_t i = 0; i < args.size(); ++i) {
            auto& child = op(args[i], function);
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
    Set tableA, tableB;

    // Slots distinguish same-labelled captures. The lessons and the editor
    // must use the exact same cells, including when a draft is recompiled.
    Object& unknown(const std::string& name, int slot = 1)
    {
        if (name == "X" && slot == 1) return x;
        auto& cell = unknowns[{name, slot}];
        if (!cell) cell = std::make_unique<Object>(w, w.std.Number, name);
        return *cell;
    }

    Json alternateUnknowns() const
    {
        Json ids = Json::array();
        for (const auto& [key, cell] : unknowns) if (key.second == 2) ids.push_back(id(*cell));
        return ids;
    }

    std::unique_ptr<Library> library;
    Json inputs = Json::array();

    explicit Studio(World& world)
        : w(world), k(w.id), pixel(w, w.arc.Color, "pixel"), x(w, w.std.Number, "X"),
          tableA(w, w.std.Number, "A"), tableB(w, w.std.Number, "B")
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

    Json open(Program& program, const Json& request)
    {
        const auto& op = request.at("op");
        if (!op.is_number_unsigned() || op.get<uint64_t>() > std::numeric_limits<Id>::max()
            || !entries.contains(op.get<Id>())) throw std::invalid_argument("Expected a concrete studio OP");
        const auto& entry = entries.at(op.get<Id>());
        CellI* key = nullptr;
        if (!entry.indexParameter.empty()) {
            const auto name = request.value("key", "green");
            if (!validName(name) || name == "other" || name == "__type__")
                throw std::invalid_argument("Invalid Index key");
            key = &w.name(name);
        }
        return program.live.open(entry, key, request.value("present", true));
    }

    Json run(Program& program, const Json& request)
    {
        const auto action = request.at("action").get<std::string>();
        const bool direct = action == "op";
        const auto& tree = request.at("tree");
        Syntax syntax;
        check(tree, syntax, 1, direct);
        if (!direct && action != "ast" && action != "compile" && action != "compileAsPrompt")
            throw std::invalid_argument("Unknown studio action");
        if (syntax.promptOnly && (action == "compile" || !syntax.promptBlock || !syntax.parameters.empty()))
            throw std::invalid_argument("Local variables, tables and loops require prompt syntax");
        if (action == "compile" && syntax.unknown) throw std::invalid_argument("UnknownVar requires compileAsPrompt");
        if (action == "compileAsPrompt" && (!syntax.promptBlock || !syntax.parameters.empty()))
            throw std::invalid_argument("Control flow and parameters require compile");
        const auto serialized = tree.dump();
        const auto key = action + serialized;
        if (results.contains(key)) return results.at(key);

        Json result = {{"action", action}};
        CellI* output = nullptr;
        if (direct) {
            if (syntax.control && !syntax.method) {
                auto& fn = *new Object(w, w.std.op.Function, "run");
                fn.set(k.state, w.std.op.State.ready);
                fn.set(k.op, op(tree, &fn));
                output = &fn;
            } else {
                output = &op(tree);
            }
            if (syntax.control) {
                std::set<Id> seen;
                program.prepareBody((*output)[k.op], *output, seen);
                result["function"] = id(*output);
                functions.insert(id(*output));
                output = &(*output)[k.op];
            }
        } else {
            // Both compiler entry points consume the same materialized AST.
            auto& source = sources[serialized];
            if (!source) source = &ast(tree);
            result["ast"] = id(*source);
            if (syntax.method) result["owner"] = id(*owners.at(source));
            if (!compiler && action != "ast") compiler = std::make_unique<MethodCompiler>(w);
            if (action == "compileAsPrompt") output = &compiler->compileAsPrompt(*source);
            if (action == "compile") {
                auto& fn = syntax.method ? compiler->method(*owners.at(source), static_cast<Ast::Function&>(*source))
                                         : compile(*source, syntax);
                result["function"] = id(fn);
                functions.insert(id(fn));
                output = &fn[k.op];
            }
        }
        if (output) {
            result["op"] = id(*output);
            const bool prompt = action == "compileAsPrompt" && (syntax.control || syntax.promptOnly);
            if (prompt) {
                result["promptBlock"] = true;
                auto& type = output->__type__();
                const bool loop = &type == &w.std.ast.For;
                if (loop || &type == &w.std.ast.Block || type.has(k.primitiveTool)) {
                    const bool header = loop && output->missing(k.statement);
                    result["finder"] = true;
                    inputs.push_back({{"id", id(*output)}, {"source", "studio"}, {"knowledgeOnly", true},
                        {"queryOnly", syntax.control && !header}});
                }
            } else if (!syntax.unknown) {
                const auto root = syntax.control || !syntax.parameters.empty()
                    ? result.at("function").get<Id>() : id(*output);
                entries.emplace(id(*output), StudioEntry{id(*output), root, syntax.parameters, syntax.parameter});
            }
            if (!prompt && !syntax.control && syntax.parameters.empty() && primitives.contains(tree.at("kind").get<std::string>())) {
                result["finder"] = true;
                const bool equation = syntax.unknown && &output->__type__() == &w.std.op.Equal;
                inputs.push_back({{"id", id(*output)}, {"source", "studio"}, {"equation", equation}});
            }
        }
        return results.emplace(key, result).first->second;
    }
};
}
