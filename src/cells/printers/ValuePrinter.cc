#include "ValuePrinter.h"
#include "cells/OpTraversal.h"

#include <algorithm>
#include <optional>
#include <unordered_set>

namespace infocell {
namespace cells {
namespace {

// Bound both recursion and repeated expansion of a shared subgraph.
constexpr int maxDepth = 64;
constexpr int maxNodes = 2048;
constexpr int maxItems = 256;
constexpr int postfix = 7;

struct Infix
{
    const char* text;
    int precedence;
};

Infix infix(CellI& type)
{
    auto& op = type.w.std.op;
    if (&type == &op.Or) return { " or ", 1 };
    if (&type == &op.And) return { " and ", 2 };
    if (&type == &op.Same) return { " is ", 3 };
    if (&type == &op.NotSame) return { " is not ", 3 };
    if (&type == &op.Equal) return { " == ", 3 };
    if (&type == &op.NotEqual) return { " != ", 3 };
    if (&type == &op.LessThan) return { " < ", 4 };
    if (&type == &op.LessThanOrEqual) return { " <= ", 4 };
    if (&type == &op.GreaterThan) return { " > ", 4 };
    if (&type == &op.GreaterThanOrEqual) return { " >= ", 4 };
    if (&type == &op.Add) return { " + ", 5 };
    if (&type == &op.Subtract) return { " - ", 5 };
    if (&type == &op.Multiply) return { " * ", 6 };
    if (&type == &op.Divide) return { " / ", 6 };
    return { nullptr, 0 };
}

CellI* constant(CellI& cell)
{
    auto& type = cell.__type__();
    auto& std  = cell.w.std;
    auto& id   = cell.w.id;
    if (&type == &std.ast.ResolvedType && cell.has(id.compiled)) return &cell[id.compiled];
    if ((&type == &std.ast.ConstVar || &type == &std.op.ConstVar) && cell.has(id.value)) return &cell[id.value];
    return nullptr;
}

std::string valueLabel(CellI& cell)
{
    if (!cell.label().empty()) return cell.label();
    // Hybrid values created outside the world's pools need not have labels.
    if (auto* number = dynamic_cast<Number*>(&cell)) return std::to_string(number->value());
    if (auto* string = dynamic_cast<String*>(&cell)) return string->value();
    return "<empty>";
}

std::string typeName(CellI& type)
{
    auto& id = type.w.id;
    if (&type.__type__() == &type.w.std.ast.TypeName && type.has(id.name)) {
        std::string name;
        if (type.has(id.scopes)) {
            int count = 0;
            for (auto& scope : type[id.scopes]) {
                if (++count > maxItems) return name + "...";
                name += scope.label() + "::";
            }
        }
        return name + type[id.name].label();
    }
    auto* value = constant(type);
    return value ? value->label() : type.label();
}

// A lowered for starts by assigning the compiler's private iterator. Its
// symbol points back to the resolved loop, even if a user local has the same name.
CellI* blockSource(CellI& block)
{
    auto& id  = block.w.id;
    auto& ast = block.w.std.ast;
    auto& op  = block.w.std.op;
    if (block.has(id.ast) && &block[id.ast].__type__() == &ast.New) return &block[id.ast];
    if (block.missing(id.input)) return nullptr;
    auto& step = block[id.input];
    if (&step.__type__() != &op.Activate || step.missing(id.input)) return nullptr;
    auto& set = step[id.input];
    if (&set.__type__() != &op.Set || set.missing(id.cell)) return nullptr;
    auto& target = set[id.cell];
    if (&target.__type__() != &op.Get || target.missing(id.ast)) return nullptr;
    auto& var = target[id.ast];
    if (&var.__type__() != &ast.Var || var.missing(id.symbol) || var[id.symbol].missing(id.declaration)) return nullptr;
    auto& loop = var[id.symbol][id.declaration];
    if (&loop.__type__() == &ast.For && loop.has(id.iterator) && &loop[id.iterator] == &var) return &loop;
    return nullptr;
}

// AST calls have a list of initializers. OP calls use either a map or
// a parameter object. Preserve argument order independently of self's position.
struct Arguments
{
    explicit Arguments(CellI& cell)
    {
        auto& id = cell.w.id;
        if (cell.missing(id.parameters)) return;
        auto& args = cell[id.parameters];
        auto& type = cell.__type__();
        auto& ast  = cell.w.std.ast;
        int count  = 0;
        if (&type == &ast.Call || &type == &ast.New) {
            for (auto& arg : args) {
                if (++count > maxItems) break;
                values.emplace_back(&arg[id.key], &arg[id.value]);
            }
        } else {
            const bool mapped = CallArguments::isMap(args);
            if (mapped && args.missing(id.list)) return;
            auto& schema = args.__type__();
            if (!mapped && (schema.missing(id.members) || schema[id.members].missing(id.list))) return;
            CallArguments cursor(args);
            while (cursor.next()) {
                if (++count > maxItems) break;
                auto& key = cursor.key();
                if (&key == &id.__type__ || (!mapped && args.missing(key))) continue;
                values.emplace_back(&key, &cursor.operand());
            }
        }
        truncated = count > maxItems;
    }

    CellI* find(CellI& key) const
    {
        for (auto [name, value] : values) {
            if (name == &key) return value;
        }
        return nullptr;
    }

    std::vector<std::pair<CellI*, CellI*>> values;
    bool truncated = false;
};

} // namespace

CellValuePrinter::CellValuePrinter(World& w) :
    NodeBase(w)
{
}

std::string CellValuePrinter::print(CellI& cell)
{
    m_ss.str({});
    m_ss.clear();
    m_indent    = 0;
    m_remaining = maxNodes;
    m_path.clear();
    m_symbolIds.clear();
    m_nameCounts.clear();
    printImpl(cell);
    return m_ss.str();
}

void CellValuePrinter::printImpl(CellI& cell, int precedence)
{
    if (!m_remaining || m_path.size() >= maxDepth) {
        m_ss << "...";
        return;
    }
    --m_remaining;
    // Only ancestors form a cycle. Shared operands are printed at each use.
    if (std::find(m_path.begin(), m_path.end(), &cell) != m_path.end()) {
        m_ss << "<cycle>";
        return;
    }
    m_path.push_back(&cell);
    printValue(cell, precedence);
    m_path.pop_back();
}

void CellValuePrinter::printVariable(CellI& cell)
{
    auto* symbol = cell.has(id.symbol) ? &cell[id.symbol] : nullptr;
    if (!symbol && cell.has(id.ast) && cell[id.ast].has(id.symbol)) symbol = &cell[id.ast][id.symbol];
    auto& source = symbol ? *symbol : cell;
    auto name    = source.has(id.name) ? source[id.name].label() : source.label();
    if (!symbol && &cell.__type__() == &std.op.Var) {
        m_ss << (name.empty() ? "<empty>" : name);
        return;
    }
    m_ss << "var_" << name;
    if (symbol) {
        auto [it, inserted] = m_symbolIds.try_emplace(symbol, 0);
        if (inserted) it->second = ++m_nameCounts[name];
        if (it->second > 1) m_ss << "#" << it->second;
    }
}

void CellValuePrinter::printFor(CellI& cell)
{
    m_ss << "for ";
    printImpl(cell[id.variable]);
    if (cell.has(id.values)) {
        m_ss << " = ";
        printList(cell[id.values]);
    }
    if (cell.has(id.container)) {
        m_ss << " in ";
        printImpl(cell[id.container]);
    }
    if (cell.has(id.statement)) {
        m_ss << " ";
        printBody(cell[id.statement]);
    }
}

void CellValuePrinter::printIndent()
{
    m_ss << std::string(m_indent * 4, ' ');
}

void CellValuePrinter::printStatement(CellI& statement)
{
    m_ss << "\n";
    printIndent();
    printImpl(statement);
    m_ss << ";";
}

void CellValuePrinter::printBody(CellI& statement)
{
    auto& type = statement.__type__();
    if (&type == &std.ast.Block || (&type == &std.op.Block && !blockSource(statement))) {
        printImpl(statement);
        return;
    }
    m_ss << "{";
    ++m_indent;
    printStatement(statement);
    --m_indent;
    m_ss << "\n";
    printIndent();
    m_ss << "}";
}

void CellValuePrinter::printBlock(CellI& block)
{
    m_ss << "{";
    ++m_indent;
    int count = 0;
    if (block.has(id.asts)) {
        for (auto& statement : block[id.asts]) {
            if (++count > maxItems || !m_remaining) {
                m_ss << " ...";
                break;
            }
            printStatement(statement);
        }
    } else if (block.has(id.input)) {
        std::unordered_set<CellI*> seen;
        for (auto* step = &block[id.input]; step; step = step->getNextOrNullptr()) {
            if (++count > maxItems || !m_remaining) {
                m_ss << " ...";
                break;
            }
            if (!seen.insert(step).second) {
                m_ss << " <cycle>";
                break;
            }
            printStatement(step->has(id.input) ? (*step)[id.input] : *step);
        }
    }
    --m_indent;
    if (count) {
        m_ss << "\n";
        printIndent();
    }
    m_ss << "}";
}

void CellValuePrinter::printCall(CellI& call)
{
    Arguments args(call);
    auto* self = args.find(id.self);
    if (self) {
        printImpl(*self, postfix);
        m_ss << ".";
    }
    auto& key = call.has(id.constructor) ? id.constructor : id.method;
    if (call.missing(key)) {
        m_ss << "<missing>";
    } else {
        auto& method = call[key];
        auto* target = constant(method);
        if (!target && &method.__type__() == &std.op.Function) target = &method;
        if (target) m_ss << (target->has(id.name) ? (*target)[id.name].label() : valueLabel(*target));
        else printImpl(method, postfix);
    }
    m_ss << "(";
    bool first = true;
    for (auto [key, value] : args.values) {
        if (key == &id.self) continue;
        if (!first) m_ss << ", ";
        first = false;
        m_ss << key->label() << "=";
        printImpl(*value);
    }
    if (args.truncated) m_ss << (first ? "..." : ", ...");
    m_ss << ")";
}

void CellValuePrinter::printSignature(CellI& function, bool qualified)
{
    Arguments params(function);
    m_ss << "fn ";
    if (function.has(id.static_)) m_ss << "static ";
    if (auto* self = params.find(id.self); qualified && self && self->has(id.type)) {
        m_ss << typeName((*self)[id.type]) << "::";
    }
    m_ss << (function.has(id.name) ? function[id.name].label() : function.label()) << "(";
    bool first = true;
    for (auto [key, param] : params.values) {
        if (key == &id.self) continue;
        if (!first) m_ss << ", ";
        first = false;
        m_ss << "p_" << key->label();
        if (param->has(id.type)) m_ss << ": " << typeName((*param)[id.type]);
    }
    if (params.truncated) m_ss << (first ? "..." : ", ...");
    m_ss << ")";
    if (function.has(id.returnType)) m_ss << " -> " << typeName(function[id.returnType]);
}

void CellValuePrinter::printList(CellI& list)
{
    m_ss << "[";
    int count = 0;
    for (auto& value : list) {
        if (count) m_ss << ", ";
        if (++count > maxItems || !m_remaining) {
            m_ss << "...";
            break;
        }
        printImpl(value);
    }
    m_ss << "]";
}

void CellValuePrinter::printMap(CellI& map, CellI& type)
{
    m_ss << type.label() << "{";
    if (map.has(id.list)) {
        int count = 0;
        for (auto& pair : map[id.list]) {
            if (count) m_ss << ", ";
            if (++count > maxItems || !m_remaining) {
                m_ss << "...";
                break;
            }
            printImpl(pair[id.key]);
            m_ss << ": ";
            printImpl(pair[id.value]);
        }
    }
    m_ss << "}";
}

void CellValuePrinter::printObject(CellI& cell)
{
    auto& type = cell.__type__();
    if (!cell.label().empty()) m_ss << cell.label() << ": ";
    m_ss << type.label() << " {";
    if (type.has(id.members) && type[id.members].has(id.list)) {
        bool first = true;
        int count  = 0;
        for (auto& entry : cell.membersList()) {
            if (++count > maxItems || !m_remaining) {
                m_ss << " ...";
                break;
            }
            auto& key = entry[id.key];
            if (&key == &id.__type__ || cell.missing(key)) continue;
            m_ss << (first ? " ." : ", .") << key.label() << ": ";
            first = false;
            printImpl(cell[key]);
        }
    }
    m_ss << " }";
}

void CellValuePrinter::printStdStruct(CellI& cell)
{
    m_ss << "struct " << cell.label();
    if (cell.has(id.memberOf)) {
        int count = 0;
        for (auto& entry : cell[id.memberOf]) {
            if (++count > maxItems) {
                m_ss << ", ...";
                break;
            }
            m_ss << (count == 1 ? " : " : ", ") << entry[id.key].label();
        }
    }
    m_ss << "\n{\n";
    for (auto* section : { &id.typeAliases, &id.members, &id.methods }) {
        if (cell.missing(*section)) continue;
        int count = 0;
        for (auto& entry : cell[*section]) {
            if (++count > maxItems) {
                m_ss << "    ...\n";
                break;
            }
            auto& key   = entry[id.key];
            auto& value = entry[id.value];
            m_ss << "    ";
            if (section == &id.typeAliases) {
                m_ss << "type " << key.label() << " = " << value.label();
            } else if (section == &id.members) {
                m_ss << "m_" << key.label();
                if (value.has(id.type)) m_ss << ": " << typeName(value[id.type]);
            } else {
                printSignature(value, false);
            }
            m_ss << ";\n";
        }
    }
    m_ss << "}\n";
}

bool CellValuePrinter::printOperation(CellI& cell, CellI& operation, int precedence)
{
    // Primitive AST calls name their inputs self/other. Compiled operations
    // have dedicated operand slots. Both forms use the same formatting rules.
    std::optional<Arguments> args;
    if (&cell.__type__() == &std.ast.Call) args.emplace(cell);
    auto operand = [&](CellI& slot, CellI& key) -> CellI* {
        if (args) return args->find(key);
        return cell.has(slot) ? &cell[slot] : nullptr;
    };
    auto write = [&](CellI* value, int priority = 0) {
        if (value) printImpl(*value, priority);
        else m_ss << "<missing>";
    };

    auto [text, priority] = infix(operation);
    if (text) {
        // Preserve the tree even for a right-nested subtraction or division.
        const bool comparison = priority == 3 || priority == 4;
        if (priority < precedence) m_ss << "(";
        write(operand(id.lhs, id.self), priority + comparison);
        m_ss << text;
        write(operand(id.rhs, id.other), priority + 1);
        if (priority < precedence) m_ss << ")";
        return true;
    }
    auto& ops = std.op;
    if (&operation == &ops.Not || &operation == &ops.Delete || &operation == &ops.Activate) {
        m_ss << (&operation == &ops.Not ? "not(" : &operation == &ops.Delete ? "delete (" : "activate (");
        write(operand(id.input, id.self));
        m_ss << ")";
        return true;
    }

    if (&operation != &ops.Get && &operation != &ops.Set && &operation != &ops.Has
        && &operation != &ops.Missing && &operation != &ops.Erase) return false;

    auto* target = operand(id.cell, id.self);
    auto* key    = operand(id.key, id.key);
    auto* value  = &operation == &ops.Set ? operand(id.value, id.value) : nullptr;
    if (&operation == &ops.Set && target && key && value) {
        auto* slot  = constant(*key);
        auto* block = constant(*target);
        if (slot == &id.status && block && &block->__type__() == &ops.Block) {
            auto* status = constant(*value);
            if (status == &id.break_ || status == &id.continue_) {
                m_ss << (status == &id.break_ ? "break" : "continue");
                return true;
            }
        }
        auto& source = target->has(id.ast) ? (*target)[id.ast] : *target;
        if (slot && &source.__type__() == &std.ast.Self) {
            m_ss << "m_" << slot->label() << " = ";
            printImpl(*value);
            return true;
        }
    }
    write(target, postfix);
    if (&operation == &ops.Get) m_ss << ".get(";
    else if (&operation == &ops.Set) m_ss << ".set(";
    else if (&operation == &ops.Has) m_ss << ".has(";
    else if (&operation == &ops.Missing) m_ss << ".missing(";
    else m_ss << ".erase(";
    write(key);
    if (&operation == &ops.Set) {
        m_ss << ", ";
        write(value);
    }
    m_ss << ")";
    return true;
}

void CellValuePrinter::printValue(CellI& cell, int precedence)
{
    // A native trie can hold an unresolved template argument (e.g. ARC
    // internal edges). Its list is readable without a compiled specialization.
    if (dynamic_cast<TrieMap*>(&cell)) {
        printMap(cell, std.TrieMap);
        return;
    }
    auto& type = cell.__type__();
    auto& a    = std.ast;
    auto& ops  = std.op;

    // Recover the source construct where the compiler lowered it into
    // stack access, a slot update or an allocation block.
    if (&type == &ops.Block) {
        if (auto* source = blockSource(cell)) printImpl(*source);
        else printBlock(cell);
        return;
    }
    if ((&type == &ops.Get || &type == &ops.Set || &type == &ops.Erase) && cell.has(id.ast)) {
        auto& source = cell[id.ast];
        auto& kind   = source.__type__();
        if (&type == &ops.Get && (&kind == &a.Self || &kind == &a.Member || &kind == &a.Parameter || &kind == &a.Var)) {
            printImpl(source);
            return;
        }
        if ((&type == &ops.Set || &type == &ops.Erase) && &kind == &a.VarDecl) {
            m_ss << "let ";
            printImpl(source[id.variable]);
            if (&type == &ops.Set && cell.has(id.value)) {
                m_ss << " = ";
                printImpl(cell[id.value]);
            }
            return;
        }
    }

    if (&type == &a.Call) {
        if (cell.has(id.method) && &cell[id.method].__type__() == &a.PrimitiveToolName
            && printOperation(cell, cell[id.method][id.name], precedence)) return;
    } else if (printOperation(cell, type, precedence)) {
        return;
    }

    if (&type == &a.For) {
        printFor(cell);
    } else if (&type == &a.Block) {
        printBlock(cell);
    } else if (&type == &a.Call || &type == &ops.Call) {
        printCall(cell);
    } else if (&type == &a.Function || &type == &ops.Function) {
        printSignature(cell, true);
        auto& bodyKey = &type == &a.Function ? id.instructions : id.op;
        if (cell.has(bodyKey)) {
            m_ss << "\n";
            printBody(cell[bodyKey]);
        }
    } else if (&type == &a.VarDecl) {
        m_ss << "let ";
        printImpl(cell[id.variable]);
        if (cell.has(id.value)) {
            m_ss << " = ";
            printImpl(cell[id.value]);
        }
    } else if (&type == &a.Var || &type == &ops.Var) {
        printVariable(cell);
    } else if (&type == &a.ConstVar || &type == &ops.ConstVar || &type == &a.UnknownVar || &type == &ops.UnknownVar) {
        m_ss << valueLabel(cell.has(id.value) ? cell[id.value] : cell);
    } else if (&type == &a.ResolvedType || &type == &a.TypeName) {
        m_ss << typeName(cell);
    } else if (&type == &a.Parameter) {
        auto& key = cell[id.key];
        if (cell.has(id.value)) {
            m_ss << key.label() << "=";
            printImpl(cell[id.value]);
        } else {
            m_ss << "p_" << key.label();
            if (cell.has(id.type) && (constant(cell[id.type]) || &cell[id.type].__type__() == &a.TypeName)) {
                m_ss << ": " << typeName(cell[id.type]);
            }
        }
    } else if (&type == &a.Member) {
        m_ss << "m_" << cell[id.key].label();
    } else if (&type == &ops.Member || &type == &ops.Parameter) {
        m_ss << cell[id.name].label();
        if (cell.has(id.type)) m_ss << ": " << typeName(cell[id.type]);
    } else if (&type == &a.Self) {
        m_ss << "self";
    } else if (&type == &a.Break || &type == &a.Continue) {
        m_ss << (&type == &a.Break ? "break" : "continue");
    } else if (&type == &a.Return || &type == &ops.Return) {
        m_ss << "return";
        if (&type == &a.Return && cell.has(id.value)) {
            m_ss << " ";
            printImpl(cell[id.value]);
        } else if (cell.has(id.result)) {
            auto& result = cell[id.result];
            m_ss << " ";
            printImpl(&result.__type__() == &ops.Set ? result[id.value] : result);
        }
    } else if (&type == &a.If || &type == &ops.If) {
        m_ss << "if ";
        printImpl(cell[id.condition]);
        m_ss << " then ";
        printBody(cell[id.then]);
        if (cell.has(id.else_)) {
            m_ss << " else ";
            printBody(cell[id.else_]);
        }
    } else if (&type == &a.While || &type == &ops.While) {
        m_ss << "while (";
        printImpl(cell[id.condition]);
        m_ss << ") ";
        printBody(cell[id.statement]);
    } else if (&type == &a.Do || &type == &ops.Do) {
        m_ss << "do ";
        printBody(cell[id.statement]);
        m_ss << " while (";
        printImpl(cell[id.condition]);
        m_ss << ")";
    } else if (&type == &a.New || &type == &ops.New) {
        m_ss << "new ";
        printImpl(cell[id.objectType]);
        if (cell.has(id.constructor)) {
            m_ss << ".";
            printCall(cell);
        }
    } else if (&type == &std.Number || &type == &std.String || &type == &std.Char || type.has(id.enum_)
        || &cell == &id.red || &cell == &id.green || &cell == &id.blue) {
        m_ss << valueLabel(cell);
    } else if (&type == &std.Struct) {
        printStdStruct(cell);
    } else if (cell.isA(std.List)) {
        if (type.has(id.typeAliases) && type[id.typeAliases][id.index].has(id.valueType)
            && &type[id.typeAliases][id.index][id.valueType][id.value][id.value] == &std.Char) {
            m_ss << cell.label();
            return;
        }
        m_ss << type.label();
        printList(cell);
    } else if (cell.isA(std.Map) || cell.isA(std.TrieMap)) {
        printMap(cell, type);
    } else {
        printObject(cell);
    }
}

} // namespace cells
} // namespace infocell
