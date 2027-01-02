#include "ToolFinder.h"

#include "Compiler.h"
#include "OpTraversal.h"
#include "World.h"
#include "cells/printers/ValuePrinter.h"

#include "util/Panic.h"
#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_TRACE
#include "util/Log.h"
#include <fmt/ostream.h>

#include <algorithm>
#include <sstream>

// spdlog needs this https://fmt.dev/latest/api/#ostream-api to be able to print
template <>
struct fmt::formatter<infocell::cells::ToolFinder::ConversionToolKey> : ostream_formatter
{ };

template <>
struct fmt::formatter<infocell::cells::ToolFinder::ConversionToolBlueprint> : ostream_formatter
{ };

template <>
struct fmt::formatter<infocell::cells::ToolFinder::DescriptionKind> : ostream_formatter
{ };

template <>
struct fmt::formatter<infocell::cells::ToolFinder::SolverStateNode::MatchStatus> : ostream_formatter
{ };

template <>
struct fmt::formatter<infocell::cells::ToolFinder::SolverStateNode::InputCommand> : ostream_formatter
{ };

template <>
struct fmt::formatter<infocell::cells::ToolFinder::SolverStateNode::SubCommand::Kind> : ostream_formatter
{ };

namespace infocell {
namespace cells {

namespace {
// Lists in the index own their links, but borrow the cells on the path.
class IndexList final : public List
{
public:
    explicit IndexList(World& w) : List(w, w.std.Cell) {}
    IndexList(World& w, CellI& valueType) : List(w, valueType) {}
    ~IndexList() override { clear(); }
};

template <typename F>
void forEachChild(CellI& node, F visit)
{
    auto& id = node.w.id;
    if (node.missing(id.children)) {
        return;
    }
    auto& children = node[id.children];
    for (auto& member : children.membersList()) {
        auto& key = member[id.key];
        if (children.has(key)) {
            visit(key, children[key]);
        }
    }
}

// __type__ is reserved by Index. In a literal position escape it as op type
// and escape the op marker itself as op op.
void appendLiteral(List& path, CellI& value)
{
    auto& id = path.w.id;
    if (&value == &id.__type__ || &value == &id.op) {
        path.add(id.op);
    }
    path.add(&value == &id.__type__ ? id.type : value);
}

template <typename F>
void forEachLiteral(CellI& node, F visit)
{
    auto& id = node.w.id;
    forEachChild(node, [&](CellI& key, CellI& child) {
        if (&key != &id.op) {
            visit(key, child);
            return;
        }
        forEachChild(child, [&](CellI& escaped, CellI& end) {
            if (&escaped == &id.op || &escaped == &id.type) {
                visit(&escaped == &id.op ? id.op : id.__type__, end);
            }
        });
    });
}

CellI* terminalEntry(CellI& node)
{
    auto& id = node.w.id;
    return node.has(id.data) ? &node[id.data][id.value][id.value] : nullptr;
}
} // namespace

std::string ToolFinder::printConsequenceNodesAsGrapviz()
{
    std::stringstream ss;
    ss <<
        R"(
digraph structs {
    node  [shape=plaintext]
    graph [fontname = "Helvetica",
           fontsize = 36
          ];

)";

    std::deque<std::pair<CellI*, CellI*>> pending;
    pending.emplace_back(&m_consequences[id.rootNode], &id.first);
    while (!pending.empty()) {
        auto [node, key] = pending.front();
        pending.pop_front();
        const bool terminal = node->has(id.data);
        ss << fmt::format(
            R"("node{}" [label=<
              <TABLE BORDER="0" CELLBORDER="0">
                  <TR>
                      <TD COLSPAN="5" bgcolor="#a2d2ff">{}</TD>
                  </TR>
                  <TR>
                      <TD COLSPAN="5" bgcolor="{}">{}</TD>
                  </TR>
)",
            fmt::ptr(node), key->label(), terminal ? "#a7c957" : "wheat", terminal ? "value" : "empty");
        ss << fmt::format(
            R"(
              </TABLE>
         >];
)");
        forEachChild(*node, [&](CellI& token, CellI& child) {
            ss << fmt::format("\"node{}\" -> \"node{}\"\n", fmt::ptr(node), fmt::ptr(&child));
            pending.emplace_back(&child, &token);
        });
    }
    ss << "}";

    TRACE(toolFinderGraphviz, "{}", ss.str());

    return ss.str();
}

std::string ToolFinder::printTool(CellI& tool)
{
    std::stringstream ss;

    if (tool[id.name].label() == "Add") {
        ss << "m_lhs + m_rhs";
    } else if (tool[id.name].label() == "Subtract") {
        ss << "m_lhs - m_rhs";
    } else if (tool.has(w.id.primitiveTool)) {
        ss << tool[id.name].label() << "(";
        if (tool.has("members")) {
            int i = 0;
            for (CellI& member : tool[id.members]) {
                if (i++ > 0) {
                    ss << ", ";
                }
                ss << "m_" << member[id.key].label();
            }
        }
        ss << ")";
//        if (tool.has("returnType")) {
//            ss << " -> return";
//        }
    }
    return ss.str();
}

// ============================================================================
ToolFinder::ToolIndex::ToolIndex(World& w, const std::string& label) :
    TrieMap(w, w.std.Cell, w.std.ToolEntry, label)
{
}

ToolFinder::ToolIndex::~ToolIndex()
{
    for (auto& pair : *this) {
        auto& entry = pair[w.id.value];
        if (entry.has(w.id.builders)) {
            delete &entry[w.id.builders];
        }
        if (entry.has(w.id.solver)) {
            delete &entry[w.id.solver];
        }
        delete &entry;
        delete &pair[w.id.key];
    }
    clear();
}

CellI& ToolFinder::ToolIndex::store(std::unique_ptr<List> key, CellI& effect)
{
    if (hasKey(*key)) {
        auto& entry = getValue(*key);
        entry.set(w.id.effect, effect);
        return entry;
    }
    auto entry = std::make_unique<Object>(w, w.std.ToolEntry);
    entry->set(w.id.effect, effect);
    TrieMap::add(*key, *entry);
    key.release();
    return *entry.release();
}

// ============================================================================
ToolFinder::ToolFinder(World& w) :
    Object(w, w.std.ToolFinder, "ToolFinder"),
    id(w.id),
    std(w.std),
    m_consequences(w, "consequences"),
    m_selfBuilders(w, "selfBuilders"),
    m_solvers(w, "solvers"),
    m_knowledge(w, "knowledge"),
    m_tools(w, std.Cell)
{
    set(id.tools, m_tools);
    set(id.consequences, m_consequences);
    set(id.selfBuilders, m_selfBuilders);
    set(id.solvers, m_solvers);
    set(id.knowledge, m_knowledge);
}

ToolFinder::~ToolFinder()
{
    m_tools.clear();
}

// ============================================================================
void ToolFinder::mergeTo(ToolFinder& target)
{
    for (CellI& tool : m_tools) {
        target.add(tool);
    }
}

// ============================================================================
ToolFinder::KeyMode ToolFinder::keyMode(DescriptionKind kind)
{
    return kind == DescriptionKind::solver ? KeyMode::solver : KeyMode::pattern;
}

List& ToolFinder::serializeEffect(CellI& effect, DescriptionKind kind)
{
    return *descriptionKey(effect, keyMode(kind)).release();
}

std::ostream& operator<<(std::ostream& os, const ToolFinder::DescriptionKind& descriptionKind)
{
    switch (descriptionKind) {
    case ToolFinder::DescriptionKind::consequence:
        os << "consequence";
        break;
    case ToolFinder::DescriptionKind::selfBuilder:
        os << "selfBuilder";
        break;
    case ToolFinder::DescriptionKind::solver:
        os << "solver";
        break;
    case ToolFinder::DescriptionKind::knowledge:
        os << "knowledge";
        break;
    }

    return os;
}

// ============================================================================
ToolFinder::ConversionToolKey::ConversionToolKey(CellI& inputType, CellI& outputType) :
    m_inputType(&inputType),
    m_outputType(&outputType)
{
}

bool ToolFinder::ConversionToolKey::operator<(const ConversionToolKey& rhs) const
{
    return std::tie(m_inputType, m_outputType) < std::tie(rhs.m_inputType, rhs.m_outputType);
}

std::ostream& operator<<(std::ostream& os, const ToolFinder::ConversionToolKey& key)
{
    os << "ConversionToolKey [from: " << key.m_inputType->label() << ", to: " << key.m_outputType->label() << "]";
    return os;
}

ToolFinder::ConversionToolBlueprint::ConversionToolBlueprint(CellI& tool, CellI& slotId) :
    m_tool(&tool),
    m_slotId(&slotId)
{
}

bool ToolFinder::ConversionToolBlueprint::operator<(const ConversionToolBlueprint& blueprint) const
{
    return std::tie(m_tool, m_slotId) < std::tie(blueprint.m_tool, blueprint.m_slotId);
}

std::ostream& operator<<(std::ostream& os, const ToolFinder::ConversionToolBlueprint& blueprint)
{
    os << "ConversionToolBlueprint [tool: " << blueprint.m_tool->label() << ", input: " << blueprint.m_slotId->label() << "]";
    return os;
}

// ============================================================================
void ToolFinder::add(CellI& tool)
{
    if (tool.has(id.returnType)) {
        // so this can be a conversion tool
        CellI& returnType = tool[id.returnType];
        if (tool.has(id.parameters)) {
            for (CellI& parameterKV : tool[id.parameters].__type__()[id.members]) {
                CellI& parameter = parameterKV[id.value];
                CellI& inputType = parameter[id.type];
                ConversionToolKey key(inputType, returnType);
                ConversionToolBlueprint blueprint(tool, parameter[id.name]);
                m_conversionTools.insert({ key, blueprint });
            }
        }
    }
    m_tools.add(tool);

    TRACE(toolFinder, "{} =>", tool.label());

    auto& description = tool[id.description];
    if (description.has(id.consequences)) {
        for (CellI& consequence : description[id.consequences]) {
            add(tool, consequence, DescriptionKind::consequence);
        }
    }
    if (description.has(id.selfBuilders)) {
        // The tool may already belong to another finder. Populate this index
        // without replacing the original tool's builder and mapping cells.
        if (tool.has(id.selfBuilders)) {
            for (CellI& selfBuilder : description[id.selfBuilders]) {
                add(tool, selfBuilder, DescriptionKind::selfBuilder);
            }
            return;
        }
        bool firstBuilder = true;
        // A shared tool can outlive this finder. Keep its builder list on the tool.
        List& mappingList = *new List(w, std.Cell);
        List& toolBuilders = *new List(w, std.Cell);
        Object& selfBuilders = *new Object(w, std.op.SelfBuilders, "SelfBuilders");
        tool.set(id.selfBuilders, selfBuilders);
        selfBuilders.set(id.builder, toolBuilders);

        for (CellI& selfBuilder : description[id.selfBuilders]) {
            List& builders = add(tool, selfBuilder, DescriptionKind::selfBuilder);
            toolBuilders.add(builders[id.last][id.value]);

            if (firstBuilder) {
                firstBuilder = false;
                mappingList.add(id.emptyObject);
            } else {
                Map& alternativeParameterMapping = generateAlternativeParameterMapping(selfBuilder);
                mappingList.add(alternativeParameterMapping);
            }
        }
        selfBuilders.set(id.memberMapping, mappingList);
    }
}

// ============================================================================
void ToolFinder::addPrompt(CellI& prompt)
{
    m_knowledge.store(descriptionKey(prompt, KeyMode::pattern), prompt);
}

// ============================================================================
Map& ToolFinder::generateAlternativeParameterMapping(CellI& selfBuilder)
{
    bool primitiveTool = selfBuilder.__type__().has(id.primitiveTool);
    Map& generatedMapping = *new Map(w, w.std.String, w.std.String);
    for (auto& parameterKV : selfBuilder.__type__()[id.parametersType][id.members]) {
        auto& fromKey       = parameterKV[id.key];

        CellI& parameterObj = primitiveTool ? selfBuilder : selfBuilder[id.parameters];
        auto& parameter     = parameterObj[fromKey];

        CellI* toKeyPtr = nullptr;
        if (&parameter.__type__() == &std.ast.Parameter) {
            toKeyPtr = &parameter[id.key];
        } else if (&parameter.__type__() == &std.ast.Self) {
            toKeyPtr = &id.self;
        } else {
            panic("Unknown parameter type!");
        }
        CellI& toKey = *toKeyPtr;
        generatedMapping.add(fromKey, toKey);
    }

    return generatedMapping;
}

// ============================================================================
List& ToolFinder::add(CellI& tool, CellI& description, DescriptionKind descriptionKind)
{
    Map memberIds(w, std.Cell, std.Cell);
    auto path = descriptionKey(description, keyMode(descriptionKind), &memberIds);
    if (IS_LOG_ENABLED) {
        std::stringstream ss;
        for (CellI& value : *path) {
            if (value.has(id.primitiveTool)) {
                ss << value[id.name].label() << " ";
            } else {
                ss << value.label() << " ";
            }
        }
        TRACE(toolFinder, "  {}: {}", descriptionKind, ss.str());
    }

    auto& entry = indexFor(descriptionKind).store(std::move(path), description);
    entry.set(id.tool, tool);
    if (entry.missing(id.builders)) {
        entry.set(id.builders, *new IndexList(w));
    }
    auto& builders = static_cast<List&>(entry[id.builders]);
    builders.add(createBuilder(tool, memberIds, memberIds.hasKey(id.return_)));
    return builders;
}

// ============================================================================
namespace {
// A field borrows the actual key and value in this World. A literal is already
// unwrapped, whereas a constant input retains its wrapper for solver keys.
struct DescriptionField
{
    enum class Kind { literal, constant, unknown, parameter, expression, internal };
    Kind kind;
    CellI& key;
    CellI& value;

    bool nested() const { return kind == Kind::expression || kind == Kind::internal; }

    CellI* boundValue() const
    {
        auto& id = value.w.id;
        return value.has(id.value) && value[id.value].has(id.value) ? &value[id.value] : nullptr;
    }
};

OperandCursor descriptionCursor(CellI& cell, CellI* current = nullptr)
{
    return OperandCursor(cell, OperandCursor::View::Description, current);
}

DescriptionField describeInput(CellI& key, CellI& value)
{
    using Kind = DescriptionField::Kind;
    auto& type = value.__type__();
    auto& op   = value.w.std.op;
    auto& ast  = value.w.std.ast;
    if (&type == &op.ConstVar) {
        return { Kind::constant, key, value };
    } else if (&type == &op.UnknownVar) {
        return { Kind::unknown, key, value };
    } else if (&type == &ast.Self || &type == &ast.Return || &type == &ast.Parameter || &type == &ast.Member) {
        return { Kind::parameter, key, value };
    } else if (&type == &op.Var) {
        // A loop local is a typed reference. Its type is part of the
        // description, and its current runtime value is not a capture.
        return { Kind::expression, key, value };
    } else if (&type == &op.Call || type.has(value.w.id.primitiveTool) || &type == &ast.For) {
        return { Kind::expression, key, value };
    }
    throw "Unsupported description input";
}

// The key builder, unknown check and suspended trie search all consume the
// same fields. A call's parameter object is structural, never a wildcard.
DescriptionField describeMember(const OperandCursor& cursor)
{
    using Kind = DescriptionField::Kind;
    auto& cell  = cursor.cell();
    auto& id    = cell.w.id;
    auto& key   = cursor.key();
    auto& value = cursor.operand();
    if (!cursor.node()) return { Kind::literal, key, value };

    auto* member = cursor.member();
    if (!member) return describeInput(key, value); // argument map
    auto& info = cell.w.std.op.Member;
    auto& role = (*member)[id.role];
    if (&role == &info.Role.input) return describeInput(key, value);
    if (&(*member)[id.relation] == &info.Relation.internal) return { Kind::internal, key, value };
    if (&role == &info.Role.constVarValue && &value.__type__() == &cell.w.std.op.ConstVar) {
        return { Kind::literal, key, value[id.value] };
    }
    return { Kind::literal, key, value };
}

struct DescriptionPath
{
    CellI& cell;
    CellI& key;
    const DescriptionPath* parent;
};

// Track ancestors only. Shared operands are visited once per occurrence.
void checkDescriptionPath(CellI& cell, const DescriptionPath* parent)
{
    for (auto* p = parent; p; p = p->parent) {
        if (&cell == &p->cell) throw "Cyclic description input";
    }
}

// A visitor can stop at any field, e.g. after the first unknown input.
template <typename Visitor>
bool visitDescription(CellI& cell, Visitor& visitor, const DescriptionPath* parent = nullptr)
{
    checkDescriptionPath(cell, parent);
    if (&cell.__type__() == &cell.w.std.ast.For && cell.has(cell.w.id.values)) {
        return visitor.forDefaults(cell);
    }
    if (!visitor.field(describeMember(descriptionCursor(cell)), parent)) return false;
    return visitOperands(cell, OperandCursor::View::Description, [&](const OperandCursor& cursor) {
        auto field = describeMember(cursor);
        if (!visitor.field(field, parent)) return false;
        if (field.nested()) {
            DescriptionPath step { cell, field.key, parent };
            if (!visitDescription(field.value, visitor, &step)) return false;
            visitor.leave();
        }
        return true;
    });
}
} // namespace

// ============================================================================
class ToolFinder::DescriptionKeyBuilder
{
    using Kind = DescriptionField::Kind;
    World& w;
    ID& id;
    KeyMode mode;
    List& path;
    Map* memberIds;
    size_t pendingPops = 0;

    void literal(CellI& key, CellI& value)
    {
        if (&key == &id.__type__) {
            path.add(id.op, id.type);
        } else {
            path.add(key);
        }
        appendLiteral(path, value);
    }

    CellI& parameterName(CellI& slot) const
    {
        auto& type = slot.__type__();
        if (&type == &w.std.ast.Self) return id.self;
        if (&type == &w.std.ast.Return) return id.return_;
        return slot[id.key];
    }

    void rememberParameter(const DescriptionField& field, const DescriptionPath* parent)
    {
        if (!memberIds) return;
        auto& name = parameterName(field.value);
        if (memberIds->hasKey(name)) return;

        auto& steps = *new List(w, w.std.Cell, fmt::format("path for {}", name.label()));
        auto prepend = [&](CellI& key) {
            if (&key == &id.self) steps.addFront(w.ast.member(key));
            else steps.addFront(w.ast.parameter(key));
        };
        prepend(field.key);
        for (auto* p = parent; p; p = p->parent) prepend(p->key);
        memberIds->add(name, steps);
    }

public:
    DescriptionKeyBuilder(World& world, KeyMode mode, List& path, Map* memberIds) :
        w(world), id(w.id), mode(mode), path(path), memberIds(memberIds)
    {
    }

    void forPrefix(CellI& containerValue)
    {
        literal(id.__type__, w.std.ast.For);
        literal(id.container, containerValue);
        path.add(id.variable, id.op, id.value);
    }

    void forItem(CellI& value, bool first)
    {
        if (!first) path.add(id.op, id.next);
        appendLiteral(path, value);
    }

    bool forDefaults(CellI& loop)
    {
        auto& container = loop[id.container];
        if (&container.__type__() != &w.std.op.ConstVar) throw "For defaults require a constant container";
        forPrefix(container[id.value]);
        bool first = true;
        for (auto& item : loop[id.values]) {
            if (&item.__type__() != &w.std.op.ConstVar) throw "Not a const value in the default value list!";
            forItem(item[id.value], first);
            first = false;
        }
        return true;
    }

    bool field(const DescriptionField& field, const DescriptionPath* parent)
    {
        // A terminal trie key has no trailing pops. Emit them only when
        // another field follows, including when several levels end together.
        while (pendingPops) {
            path.add(id.op, id.pop);
            --pendingPops;
        }

        auto& [kind, key, value] = field;
        if (kind == Kind::literal) {
            literal(key, value);
        } else if (field.nested()) {
            path.add(key, id.op, id.push);
        } else if (kind == Kind::parameter) {
            if (auto* bound = field.boundValue()) {
                path.add(key, id.op, id.value);
                appendLiteral(path, (*bound)[id.value]);
            } else {
                path.add(key, id.op, id.variable);
            }
            rememberParameter(field, parent);
        } else if (mode == KeyMode::permutation) {
            literal(key, value);
        } else if (mode == KeyMode::solver && (kind == Kind::unknown || value.missing(id.value))) {
            path.add(key, id.op, id.push);
            literal(id.__type__, value.__type__());
            path.add(id.op, id.pop);
        } else if (kind == Kind::unknown) {
            path.add(key, id.op, id.variable);
        } else {
            path.add(key, id.op, id.value);
            appendLiteral(path, value[id.value]);
        }
        return true;
    }

    void leave() { ++pendingPops; }
};

std::unique_ptr<List> ToolFinder::descriptionKey(CellI& description, KeyMode mode, Map* memberIds)
{
    auto path = std::make_unique<IndexList>(w);
    DescriptionKeyBuilder builder(w, mode, *path, memberIds);
    visitDescription(description, builder);
    return path;
}

// ============================================================================
List& ToolFinder::createBuilder(CellI& tool, Map& memberIds, bool hasReturnInEffect)
{
    List& builder = *new List(w, std.Cell, fmt::format("builder for {}", tool.label()));

    if (hasReturnInEffect) {
        builder.add(w.ast.member(id.__type__));
        builder.add(w.ast.primitiveToolName(std.op.Equal[id.ast]));
        builder.add(w.ast.member(id.lhs));
        builder.add(id.push);
    }
    builder.add(w.ast.member(id.__type__));
    if (tool[id.ast].has(w.id.primitiveTool)) {
        builder.add(w.ast.primitiveToolName(tool[id.ast]));
    } else {
        builder.add(w.ast._(std.op.Call));
        builder.add(w.ast.member(id.method));
        builder.add(w.op.const_(tool));
    }

    for (CellI& parameterKV : tool[id.parameters].__type__()[id.members]) {
        CellI& key = parameterKV[id.key];
        if (memberIds.hasKey(key)) {
            builder.add(w.ast.parameter(key));
            builder.add(memberIds.getValue(key));
        }
    }
    if (hasReturnInEffect) {
        builder.add(id.pop);
        builder.add(w.ast.member(id.rhs));
        builder.add(memberIds.getValue(id.return_));
    }

    return builder;
}

// ============================================================================
List& ToolFinder::findToolsByDescription(CellI& effect, DescriptionKind descriptionKind)
{
    List& ret = *new List(w, std.ast.Base);
    auto buildersPtr = findBuildersForDescription(effect, descriptionKind);
    if (!buildersPtr) {
        return ret;
    }
    for (auto& builder : *buildersPtr) {
        TRACE(toolFinder, "build with {}", builder.label());
        Object retVal(w, std.op.ConstVar);
        buildTool({ retVal, w.ast.member(id.value), effect, builder });
        auto& tool = retVal[id.value];
        DEBUG(toolFinderLookup, "result: {}", tool.printAsValue());
        if (checkUnknownsInTool(tool)) {
            tool.set(id.state, std.op.State.missingInput);
            TRACE(toolFinderLookup, "Unknown in the result");
            ret.add(tool);
        } else {
            tool.set(id.state, std.op.State.ready);
            TRACE(toolFinderLookup, "Constant result");
            if (tool.__type__().has(id.returnType)) {
                tool(); // constatnt folding
                CellI& resultVar = w.op.const_(tool[id.value]);
                resultVar.set(id.type, tool[id.value].__type__());
                ret.add(resultVar);
            } else {
                ret.add(tool);
            }
        }
    }

    return ret;
}

// ============================================================================
std::unique_ptr<List> ToolFinder::findBuildersForDescription(CellI& description, DescriptionKind descriptionKind)
{
    return findMatches(description, descriptionKind, LookupResult::builders);
}

// The deque keeps the graph addresses stable. Only final assignments are
// materialized. KVPair keys can be any cell, including the reserved __type__.
class ToolFinder::MatchResultList final : public List
{
public:
    class Result final : public Object
    {
        std::deque<Object> pairs;
        IndexList bindings;
        IndexList entries;
        std::set<CellI*> seen;

    public:
        Result(CellI& input, const SolverStateNode::Bindings& values) :
            Object(input.w, input.w.std.MatchResult),
            bindings(w, w.std.KVPair),
            entries(w, w.std.ToolEntry)
        {
            set(w.id.input, input);
            set(w.id.bindings, bindings);
            set(w.id.entries, entries);
            for (auto [variable, value] : values) {
                auto& pair = pairs.emplace_back(w, w.std.KVPair);
                pair.set(w.id.key, *variable);
                pair.set(w.id.value, *value);
                bindings.add(pair);
            }
        }

        void include(CellI& entry)
        {
            if (seen.insert(&entry).second) entries.add(entry);
        }
    };

    explicit MatchResultList(CellI& input) : List(input.w, input.w.std.MatchResult), input(input) {}
    ~MatchResultList() override { clear(); }

    Result& create(const SolverStateNode::Bindings& bindings = {})
    {
        auto& result = owned.emplace_back(input, bindings);
        add(result);
        return result;
    }

private:
    CellI& input;
    std::deque<Result> owned;
};

ToolFinder::Matches ToolFinder::match(CellI& description, DescriptionKind kind)
{
    auto results = std::make_unique<MatchResultList>(description);
    auto entries = findMatches(description, kind, LookupResult::entries, results.get());
    return { std::move(entries), std::move(results) };
}

std::unique_ptr<List> ToolFinder::matchResults(CellI& description, DescriptionKind kind)
{
    return match(description, kind).results;
}

std::unique_ptr<List> ToolFinder::matchEntries(CellI& description, DescriptionKind kind)
{
    return findMatches(description, kind, LookupResult::entries);
}

namespace {
CellI* lookupBinding(CellI& variable, CellI* frame)
{
    auto& id = variable.w.id;
    if (!frame || &variable.__type__() != &variable.w.std.op.Var || variable.missing(id.symbol)) return nullptr;
    auto& symbol = variable[id.symbol];
    if (&symbol.__type__() != &variable.w.std.LocalSymbol) return nullptr;
    for (;;) {
        auto& locals = (*frame)[id.localVars];
        if (locals.has(symbol)) return &locals[symbol];
        if (frame->missing(id.parent)) return nullptr;
        frame = &(*frame)[id.parent];
    }
}

using Bindings = ToolFinder::SolverStateNode::Bindings;

CellI* bindingOf(const Bindings& bindings, CellI& variable)
{
    auto it = bindings.find(&variable);
    return it == bindings.end() ? nullptr : it->second;
}

// Matching never activates an initializer or reads a cached op::Var value.
CellI* inputValue(CellI& operand, CellI* frame, const Bindings& bindings)
{
    auto& id = operand.w.id;
    if (&operand.__type__() == &operand.w.std.op.ConstVar && operand.has(id.value)) return &operand[id.value];
    if (&operand.__type__() == &operand.w.std.op.UnknownVar && operand.has(id.value)) {
        return bindingOf(bindings, operand[id.value]);
    }
    return lookupBinding(operand, frame);
}

CellI* declaredSymbol(CellI& variable, CellI& scope)
{
    auto& w  = variable.w;
    auto& id = w.id;
    if (&variable.__type__() != &w.std.op.Var || variable.missing(id.symbol)) return nullptr;
    auto& symbol = variable[id.symbol];
    if (&symbol.__type__() != &w.std.LocalSymbol || !symbol.has(id.scope) || &symbol[id.scope] != &scope) return nullptr;
    return &symbol;
}

class MatchFrame final : public Object
{
public:
    MatchFrame(CellI& scope, const std::shared_ptr<MatchFrame>& parent) :
        Object(scope.w, scope.w.std.MatchFrame), parent(parent), locals(Index::createOwned(scope.w))
    {
        if (parent) set(w.id.parent, *parent);
        set(w.id.localScope, scope);
        set(w.id.localVars, *locals);
    }

    bool bind(CellI& symbol, CellI& value)
    {
        auto& id = w.id;
        if (symbol.has(id.type) && &symbol[id.type] != &w.std.Cell && !value.isA(symbol[id.type])) return false;
        locals->set(symbol, value);
        return true;
    }

    std::shared_ptr<MatchFrame> fork()
    {
        auto copy = std::make_shared<MatchFrame>((*this)[w.id.localScope], parent);
        for (auto& member : locals->membersList()) {
            auto& key = member[w.id.key];
            if (locals->has(key)) copy->locals->set(key, (*locals)[key]);
        }
        return copy;
    }

    const std::shared_ptr<MatchFrame> parent;

private:
    std::unique_ptr<Index> locals;
};
} // namespace

// A row is one still viable assignment for the whole query. Keep its
// witnesses private until all the conditions have succeeded. Locals belong
// to the current lexical frame, while unknowns survive leaving that frame.
class ToolFinder::KnowledgeMatch
{
    // A group records all the entries proving one statement for the same
    // assignment. Share the prefix instead of copying the entire history
    // or multiplying identical alternatives at every subsequent statement.
    struct Witness
    {
        Witness* previous;
        std::vector<CellI*> entries;
        bool used = false;
        std::set<MatchResultList::Result*> solutions;
    };

    struct Row
    {
        std::shared_ptr<const Bindings> bindings = std::make_shared<Bindings>();
        std::shared_ptr<MatchFrame> frame;
        Witness* witness = nullptr;

        CellI* read(CellI& operand) const { return inputValue(operand, frame.get(), *bindings); }

        void enter(CellI& scope) { frame = std::make_shared<MatchFrame>(scope, frame); }
        void leave() { frame = frame->parent; }
    };
    using Rows = std::vector<Row>;

    struct Results
    {
        Rows rows;
        // Only merge alternatives for the same input row. Earlier statements
        // or lexical frames may differ even when their bindings agree.
        std::map<Bindings, size_t> byBinding;
    };

    struct Loop
    {
        struct Item
        {
            CellI* value;
            CellI* end;
            Rows prefix;
        };

        CellI* symbol   = nullptr;
        CellI* exact    = nullptr;
        CellI* position = nullptr;
        std::deque<Item> pending;
        Rows inputs;
        Results results;
    };

    struct Goal
    {
        CellI& cell;
        bool collect;
        CellI* next = nullptr;
        std::unique_ptr<Loop> loop;
    };

    ToolFinder& finder;
    ID& id;
    List& entries;
    std::set<CellI*> active;
    std::deque<Goal> goals;
    std::deque<Witness> witnesses;
    // A child consumes the current rows and returns only their successful
    // extensions. The explicit goal stack also handles deep nesting.
    Rows rows;

    void push(CellI& cell, bool collect)
    {
        if (!active.insert(&cell).second) throw "Cyclic description input";
        goals.push_back({ cell, collect, nullptr, nullptr });
    }

    void accept(Results& results, const Row& row, CellI* entry)
    {
        auto [it, fresh] = results.byBinding.try_emplace(*row.bindings, results.rows.size());
        if (fresh) {
            auto& output = results.rows.emplace_back(row);
            if (entry) {
                witnesses.push_back({ row.witness, {}, false, {} });
                output.witness = &witnesses.back();
            }
        }
        if (entry) results.rows[it->second].witness->entries.push_back(entry);
    }

    void matchExpression(const Goal& goal)
    {
        Results results;
        for (auto& row : rows) {
            results.byBinding.clear();
            SolverState search(&finder.m_knowledge[id.rootNode], finder, goal.cell, DescriptionKind::knowledge);
            search.m_saveCapturePaths = false;
            auto& start               = search.startSolverNode();
            start.m_matchFrame        = row.frame.get();
            start.m_bindings          = row.bindings;
            search.m_resultFn = [&](SolverStateNode& last) {
                if (auto* entry = terminalEntry(*last.m_nodePtr)) {
                    // A wildcard leaves its operand unconstrained. A literal
                    // on another branch may still bind it for a later goal.
                    Row result{ last.m_bindings, row.frame, row.witness };
                    accept(results, result, goal.collect ? entry : nullptr);
                }
            };
            search.run();
        }
        rows = std::move(results.rows);
    }

    void declareLocal(CellI& declaration, CellI& scope)
    {
        auto* symbol = declaredSymbol(declaration[id.variable], scope);
        if (!symbol) {
            rows.clear();
            return;
        }
        if (declaration.missing(id.value)) return;

        Rows initialized;
        for (auto& row : rows) {
            auto* value = row.read(declaration[id.value]);
            if (!value) continue;
            // Earlier statements may have forked on an unknown. The
            // initializer can now be different for each surviving row.
            if (row.frame.use_count() > 1) row.frame = row.frame->fork();
            if (row.frame->bind(*symbol, *value)) initialized.push_back(std::move(row));
        }
        rows = std::move(initialized);
    }

    bool matchBlock(Goal& goal, CellI& key)
    {
        auto& block = goal.cell;
        if (!goal.next) {
            if (block.missing(id.localScope) || block.missing(key)) {
                rows.clear();
                return true;
            }
            for (auto& row : rows) row.enter(block[id.localScope]);
            if (block[key].has(id.first)) goal.next = &block[key][id.first];
        } else {
            goal.next = goal.next->getNextOrNullptr();
        }
        while (goal.next && !rows.empty()) {
            auto& statement = (*goal.next)[id.value];
            if (&statement.__type__() != &finder.std.ast.VarDecl) {
                push(statement, goal.collect);
                return false;
            }
            declareLocal(statement, block[id.localScope]);
            goal.next = goal.next->getNextOrNullptr();
        }
        for (auto& row : rows) row.leave();
        return true;
    }

    bool startLoop(Goal& goal)
    {
        auto& cell  = goal.cell;
        auto& loop  = *goal.loop;
        auto& input = loop.inputs.back();
        loop.results.byBinding.clear();
        loop.exact = nullptr;
        auto* container = input.read(cell[id.container]);
        if (!container) return false;

        // Resolve the header in the enclosing frame, before binding the new
        // variable. Use the same literal escaping and separators as Register.
        IndexList key(finder.w);
        DescriptionKeyBuilder builder(finder.w, KeyMode::pattern, key, nullptr);
        builder.forPrefix(*container);
        if (cell.has(id.values)) {
            for (auto& item : cell[id.values]) {
                auto* value = input.read(item);
                if (!value) return false;
                builder.forItem(*value, loop.pending.empty());
                loop.pending.push_back({ value, nullptr, {} });
            }
            if (!finder.m_knowledge.hasKey(key)) return false;
            loop.exact = &finder.m_knowledge.getValue(key);
        } else {
            loop.position = &finder.m_knowledge[id.rootNode];
            for (auto& token : key) {
                if (!finder.checkConstValue(loop.position, token)) return false;
            }
        }
        rows.push_back(input);
        return true;
    }

    void acceptHeader(Goal& goal, CellI& entry)
    {
        for (auto& row : rows) accept(goal.loop->results, row, goal.collect ? &entry : nullptr);
    }

    // Only the rows satisfying this entire prefix may try its extensions.
    // Sibling prefixes keep their own alternatives, including the empty list.
    void advancePrefix(Goal& goal, bool first)
    {
        auto& loop = *goal.loop;
        auto* position = loop.position;
        if (auto* entry = terminalEntry(*position)) acceptHeader(goal, *entry);
        if (first || finder.checkConstKeyValue(position, id.op, id.next)) {
            forEachLiteral(*position, [&](CellI& value, CellI& end) {
                loop.pending.push_back({ &value, &end, rows });
            });
        }
    }

    bool scheduleIteration(Goal& goal)
    {
        auto& loop = *goal.loop;
        while (!loop.pending.empty()) {
            auto item = std::move(loop.pending.front());
            loop.pending.pop_front();
            // The exact list is sequential. A trie alternative instead resumes
            // the assignments for its own prefix.
            if (!loop.exact) {
                rows = std::move(item.prefix);
                loop.position = item.end;
            }
            for (auto& row : rows) {
                row.enter(goal.cell[id.localScope]);
                if (!row.frame->bind(*loop.symbol, *item.value)) {
                    // Every row binds the same item to the same typed symbol.
                    rows.clear();
                    break;
                }
            }
            if (rows.empty()) {
                if (loop.exact) loop.pending.clear();
                continue;
            }
            push(goal.cell[id.statement], false);
            return true;
        }
        return false;
    }

    bool matchFor(Goal& goal)
    {
        auto& cell = goal.cell;
        bool first = !goal.loop;
        if (first) {
            goal.loop = std::make_unique<Loop>();
            if (cell.has(id.statement) && cell.has(id.localScope)) {
                goal.loop->symbol = declaredSymbol(cell[id.variable], cell[id.localScope]);
            }
            if (cell.has(id.statement) ? !goal.loop->symbol : cell.missing(id.values)) {
                rows.clear();
                return true;
            }
            goal.loop->inputs.swap(rows);
            std::reverse(goal.loop->inputs.begin(), goal.loop->inputs.end());
        } else {
            for (auto& row : rows) row.leave();
        }

        auto& loop = *goal.loop;
        while (!loop.inputs.empty()) {
            if (!first || startLoop(goal)) {
                if (loop.exact) {
                    if (loop.pending.empty() || cell.missing(id.statement)) {
                        acceptHeader(goal, *loop.exact);
                        loop.pending.clear();
                    }
                } else if (!rows.empty()) {
                    advancePrefix(goal, first);
                }
                if (scheduleIteration(goal)) return false;
            }
            loop.pending.clear();
            loop.inputs.pop_back();
            rows.clear();
            first = true;
        }
        rows = std::move(loop.results.rows);
        return true;
    }

    bool advance(Goal& goal)
    {
        auto& type = goal.cell.__type__();
        auto& ast  = finder.std.ast;
        if (&type == &ast.For) return matchFor(goal);
        if (&type == &ast.Block || &type == &ast.Description) {
            return matchBlock(goal, &type == &ast.Block ? id.asts : id.prompt);
        }
        matchExpression(goal);
        return true;
    }

public:
    KnowledgeMatch(ToolFinder& finder, List& entries) :
        finder(finder), id(finder.id), entries(entries) {}

    void run(CellI& root, MatchResultList* results)
    {
        rows.emplace_back();
        push(root, true);
        while (!goals.empty()) {
            if (!advance(goals.back())) continue;
            active.erase(&goals.back().cell);
            goals.pop_back();
        }
        // A later condition may have eliminated an entire branch. Mark only
        // complete proofs, then emit the surviving entries in statement order.
        std::map<Bindings, MatchResultList::Result*> assignments;
        for (auto& row : rows) {
            if (!results) {
                for (auto* p = row.witness; p && !p->used; p = p->previous) p->used = true;
                continue;
            }
            // Different proofs can converge on the same assignment, e.g.
            // through a registered wildcard and an exact literal.
            if (!row.witness) continue;
            auto [it, fresh] = assignments.try_emplace(*row.bindings);
            if (fresh) it->second = &results->create(*row.bindings);
            for (auto* p = row.witness; p; p = p->previous) {
                if (!p->solutions.insert(it->second).second) break;
                p->used = true;
            }
        }
        std::set<CellI*> seen;
        for (auto& witness : witnesses) {
            if (!witness.used) continue;
            for (auto* entry : witness.entries) {
                if (seen.insert(entry).second) entries.add(*entry);
                for (auto* solution : witness.solutions) solution->include(*entry);
            }
        }
    }
};

std::unique_ptr<List> ToolFinder::findMatches(CellI& description, DescriptionKind descriptionKind, LookupResult result, MatchResultList* results)
{
    TRACE(toolFinderExplore, "findMatches {}", description.label());

    auto ret = std::make_unique<IndexList>(w);
    auto accept = [&](CellI& entry, const Bindings& bindings = {}) {
        ret->add(entry);
        if (results) results->create(bindings).include(entry);
    };
    if (descriptionKind == DescriptionKind::solver && result == LookupResult::entries) {
        for (auto* entry : getSolvers(description, result)) accept(*entry);
        return ret;
    }
    auto& index = indexFor(descriptionKind);
    if (&description.__type__() == &std.ast.For && description.missing(id.statement)) {
        // A header describes the ordered defaults themselves. Only a loop
        // with a body starts the solver's per-item search.
        if (description.has(id.values) && result == LookupResult::entries) {
            auto key = descriptionKey(description, keyMode(descriptionKind));
            if (index.hasKey(*key)) accept(index.getValue(*key));
        }
        return ret;
    }
    if (descriptionKind == DescriptionKind::knowledge) {
        if (result == LookupResult::entries) {
            KnowledgeMatch(*this, *ret).run(description, results);
            return ret;
        }
        auto& type = description.__type__();
        if (&type == &std.ast.For || &type == &std.ast.Block || &type == &std.ast.Description) return ret;
    }
    SolverState solverState(&index[id.rootNode], *this, description, descriptionKind);
    solverState.m_saveCapturePaths = result == LookupResult::builders;

    if (result == LookupResult::entries) solverState.startSolverNode().m_bindings = std::make_shared<Bindings>();
    solverState.m_resultFn = [this, &ret, &accept, result](SolverStateNode& solverNode) {
        auto* entry = terminalEntry(*solverNode.m_nodePtr);
        if (!entry) {
            return;
        }

        if (result == LookupResult::entries) {
            accept(*entry, *solverNode.m_bindings);
            return;
        }
        if (solverNode.m_capturedValue) {
            List& builder = *new List(w, std.Cell, fmt::format("builder for unfify {} with {}", solverNode.m_capturedVar->label(), solverNode.m_capturedValue->label()));

            builder.add(w.ast.member(id.__type__));
            builder.add(w.ast.primitiveToolName(std.op.Equal[id.ast]));
            builder.add(w.ast.member(id.lhs));
            builder.add(*solverNode.m_capturedPath);
            builder.add(w.ast.member(id.rhs));
            builder.add(w.op.const_(*solverNode.m_capturedValue));
            ret->add(builder);
            return;
        }
        if (entry->missing(id.builders)) {
            return;
        }
        for (auto& builder : (*entry)[id.builders]) {
            ret->add(builder);
        }
    };

    solverState.run();

    return ret;
}

// ============================================================================
List* ToolFinder::solve(CellI& equation)
{
    TRACE(toolFinderExplore, "solving equation: {}", equation.printAsValue());
    auto solvers = getSolvers(equation);
    if (solvers.empty()) {
        DEBUG(toolFinderExplore, "No solver for {}", equation.printAsValue());
        return nullptr;
    }

    List& ret = *new List(w, w.std.List, "solvers");
    for (auto solver : solvers) {
        Object resultVar(w, std.op.ConstVar, "solved");
        resultVar.set(id.value, equation);
        for (auto& step : *solver) {
            if (&step.__type__() != &std.op.BuilderNode) {
                buildTool({ resultVar, w.ast.member(id.value), resultVar[id.value], step });
                TRACE(toolFinderExplore, "transformed as: {}", resultVar[id.value].printAsValue());
            } else {
                struct TreeNode
                {
                    CellI& m_outCell;
                    CellI& m_outKey;
                    CellI& m_cellToRebuildFrom;
                    CellI& m_builderNode;
                };
                std::list<TreeNode> nodes;
                nodes.push_back({ resultVar, id.value, resultVar[id.value], step });

                int i = 1;
                while (!nodes.empty()) {
                    TreeNode& treeNode = nodes.front();
                    CellI& builderNode = treeNode.m_builderNode;
                    buildTool({ treeNode.m_outCell, w.ast.member(treeNode.m_outKey), treeNode.m_cellToRebuildFrom, builderNode[id.builder] });

                    TRACE(toolFinderExplore, "mutate step #{}: {}", i++, resultVar[id.value].printAsValue());

                    if (builderNode.missing(id.children)) {
                        nodes.pop_front();
                        continue;
                    }

                    auto& outCell = treeNode.m_outCell[treeNode.m_outKey];
                    auto& parent  = treeNode.m_cellToRebuildFrom;

                    for (auto& childBuilderNode : builderNode[id.children]) {
                        nodes.push_back({ outCell, childBuilderNode[id.transformedKey], parent[childBuilderNode[id.originalKey]], childBuilderNode });
                    }
                    nodes.pop_front();
                }
                TRACE(toolFinderExplore, "mutated as: {}", resultVar[id.value].printAsValue());
            }
        }
        ret.add(resultVar[id.value]);
    }

    return &ret;
}

// ============================================================================
void ToolFinder::addSolver(CellI& description, std::initializer_list<CellI*> steps)
{
    TRACE(toolFinderExplore, "addSolver {}", description.label());
    auto& entry = m_solvers.store(descriptionKey(description, KeyMode::solver), description);
    if (entry.missing(id.solver)) {
        entry.set(id.solver, *new IndexList(w));
    }
    auto& chain = static_cast<List&>(entry[id.solver]);
    chain.clear();
    for (auto* step : steps) {
        chain.add(*step);
    }
}

// ============================================================================
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::SubCommand::Kind& kind)
{
    using Kind = ToolFinder::SolverStateNode::SubCommand::Kind;

    switch (kind) {
    case Kind::nop:
        os << "nop";
        break;
    case Kind::checkKey:
        os << "checkKey";
        break;
    case Kind::checkKeyValue:
        os << "checkKeyValue";
        break;
    case Kind::checkAndCaptureValue:
        os << "checkAndCaptureValue";
        break;
    };

    return os;
}

// ============================================================================
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::MatchStatus& matchStatus)
{
    using MatchStatus = ToolFinder::SolverStateNode::MatchStatus;

    switch (matchStatus) {
    case MatchStatus::created:
        os << "created";
        break;
    case MatchStatus::accepted:
        os << "accepted";
        break;
    case MatchStatus::checked:
        os << "checked";
        break;
    case MatchStatus::failed:
        os << "failed";
        break;
    case MatchStatus::finished:
        os << "finished";
        break;
    };

    return os;
}

// ============================================================================
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::InputCommand& command)
{
    using Command = ToolFinder::SolverStateNode::InputCommand;

    switch (command) {
    case Command::and_:
        os << "and";
        break;
    case Command::or_:
        os << "or";
        break;
    case Command::push:
        os << "push";
        break;
    };

    return os;
}

// ============================================================================
ToolFinder::SolverState::SolverState(CellI* rootNode, ToolFinder& toolFinder, CellI& description, DescriptionKind kind) :
    m_kind(kind),
    m_toolFinder(toolFinder)
{
    SolverPointer solverPointer(description);
    m_startSolverNode = std::make_unique<SolverStateNode>(*this, solverPointer, rootNode);
}

// ============================================================================
void ToolFinder::SolverState::printAsDot()
{
#ifdef INFOCELL_WEB
    return;
#else
    auto logger = spdlog::get("toolFinderGraphviz");
    if (!logger || !logger->should_log(spdlog::level::trace)) return;
#endif
    std::stringstream ss;
    ss <<
        R"(digraph structs {
    node  [shape=plaintext]
    graph [fontname = "Helvetica",
           fontsize = 36
          ];

)";
    struct Edge
    {
        SolverStateNode* from;
        SolverStateNode* to;
    };
    std::deque<Edge> edges;
    std::set<SolverStateNode*> states;
    edges.push_back({ nullptr, &startSolverNode() });

    while (!edges.empty()) {
        Edge edge = edges.front();
        edges.pop_front();
        states.insert(edge.from);
        states.insert(edge.to);
        for (auto& child : edge.to->m_children) {
            edges.push_back({ edge.to, child.get() });
        }
    }
    for (SolverStateNode* stateNodePtr : states) {
        if (!stateNodePtr) {
            ss << fmt::format(R"("state{}" [shape=Mdiamond style=filled,color="#bde0fe" label=Start];
)",
                              fmt::ptr(stateNodePtr));
            continue;
        }
        SolverStateNode& stateNode = *stateNodePtr;
        ss << fmt::format(
            R"("state{}" [label=<
              <TABLE BORDER="0" CELLBORDER="0">
                  <TR>
                      <TD COLSPAN="5" bgcolor="#a2d2ff">{}</TD>
                  </TR>
                  <TR>
                      <TD COLSPAN="1" bgcolor="wheat"></TD>
                      <TD COLSPAN="2" bgcolor="wheat">{}</TD>
                      <TD COLSPAN="2" bgcolor="wheat">{}</TD>
                  </TR>
)",
            fmt::ptr(stateNodePtr), (*stateNode.m_solverPointer.m_cellPtr).__type__().label(), stateNode.m_matchStatus, stateNode.m_inputCommand);
        CellI& currentMemberName = stateNode.m_solverPointer.memberName();
        int i = 0;
        auto& cell = *stateNode.m_solverPointer.m_cellPtr;
        auto cursor = descriptionCursor(cell);
        do {
            auto& memberName = cursor.key();
            std::string memberNameStr = memberName.label();
            std::string bgcolor;
            if (&currentMemberName == &memberName) {
                bgcolor = stateNode.m_matchStatus == SolverStateNode::MatchStatus::failed ? R"(bgcolor="orangered")" : R"(bgcolor="#a7c957")";
                auto subCommandsNum = stateNode.m_subCommands.size();
                ss << fmt::format(
                    R"(
                  <TR>
                      <TD COLSPAN="1" ROWSPAN="{}" bgcolor="lightgoldenrod2">{}</TD>
                      <TD COLSPAN="2" ROWSPAN="{}" {}>{}</TD>
                      <TD COLSPAN="1">{}</TD>
                      <TD COLSPAN="1">{}</TD>
                  </TR>
)",
                    subCommandsNum, i++,
                    subCommandsNum, bgcolor, memberNameStr,
                    stateNode.m_subCommands.empty() ? "" : stateNode.m_subCommands.front().printKey1(),
                    stateNode.m_subCommands.empty() ? "" : stateNode.m_subCommands.front().printKey2());
                bool first = true;
                for (auto subCommand : stateNode.m_subCommands) {
                    if (first) {
                        first = false;
                        continue;
                    }
                    ss << fmt::format(
                        R"(
                  <TR>
                          <TD COLSPAN="1">{}</TD>
                          <TD COLSPAN="1">{}</TD>
                  </TR>
)",
                        subCommand.printKey1(), subCommand.printKey2());
                }
            } else {
                ss << fmt::format(
                    R"(
                  <TR>
                      <TD COLSPAN="1" bgcolor="lightgoldenrod2">{}</TD>
                      <TD COLSPAN="2" {}>{}</TD>
                      <TD COLSPAN="2"></TD>
                  </TR>
)",
                    i++,
                    bgcolor, memberNameStr);
            }
        } while (cursor.next());

        ss << fmt::format(
            R"(
              </TABLE>
         >];
)");
    }

    edges.push_back({ nullptr, &startSolverNode() });
    while (!edges.empty()) {
        Edge edge = edges.front();
        edges.pop_front();
        states.insert(edge.from);
        states.insert(edge.to);

        ss << fmt::format("\"state{}\" -> \"state{}\"\n", fmt::ptr(edge.from), fmt::ptr(edge.to));
        for (auto& child : edge.to->m_children) {
            edges.push_back({ edge.to, child.get() });
        }
    }

    ss << "}";

    // offline graphviz: https://graphviz.org/download/
    //  online graphviz: https://dreampuf.github.io/GraphvizOnline/
    TRACE(toolFinderGraphviz, "\n{}", ss.str());
}

// ============================================================================
ToolFinder::SolverStateNode& ToolFinder::SolverState::startSolverNode()
{
    return *m_startSolverNode;
}

// ============================================================================
namespace {
using SearchNode = ToolFinder::SolverStateNode;

void matchNested(SearchNode& node, CellI& key)
{
    auto& id = key.w.id;
    node.checkKey(key);
    node.checkKeyValue(id.op, id.push);
    node.push();
}

void matchValue(SearchNode& node, CellI& key, CellI& value)
{
    auto& id = key.w.id;
    node.checkKey(key);
    node.checkKey(id.op);
    node.checkKeyValue(id.value, value);
}

void matchTypedSlot(SearchNode& node, CellI& key, CellI& type)
{
    auto& id = key.w.id;
    node.checkKey(key);
    node.checkKeyValue(id.op, id.push);
    node.checkKeyValue(id.__type__, type);
    node.checkKeyValue(id.op, id.pop);
}

void matchSolverInput(SearchNode& node, const DescriptionField& field)
{
    using Kind = DescriptionField::Kind;
    auto& [kind, key, value] = field;
    auto& id = key.w.id;
    auto& op = key.w.std.op;
    if (kind == Kind::constant) {
        if (value.has(id.value)) {
            node.or_();
            matchValue(node.addChild(), key, value[id.value]);
            matchTypedSlot(node.addChild(), key, op.ConstVar);
        } else {
            matchTypedSlot(node, key, op.ConstVar);
        }
    } else if (kind == Kind::unknown) {
        matchTypedSlot(node, key, op.UnknownVar);
    } else if (value.has(id.state) && &value[id.state] == &op.State.missingInput) {
        node.or_();
        matchTypedSlot(node.addChild(), key, op.UnknownVar);
        matchNested(node.addChild(), key);
    } else {
        matchNested(node, key);
    }
}

void matchPatternInput(SearchNode& node, const DescriptionField& field)
{
    using Kind = DescriptionField::Kind;
    auto& [kind, key, value] = field;
    auto& id = key.w.id;
    auto wildcard = [&](SearchNode& branch) {
        branch.checkKey(key);
        branch.checkKeyValue(id.op, id.variable);
    };
    CellI* operand = kind == Kind::parameter ? field.boundValue() : &value;
    if (!operand) {
        wildcard(node);
        return;
    }

    // Only the structural alternative descends into an expression. A wildcard
    // consumes the entire operand without visiting the rest of its subtree.
    node.or_();
    wildcard(node.addChild());
    if (kind == Kind::expression) {
        if (auto* local = node.lookupLocal(value)) {
            matchValue(node.addChild(), key, *local);
        } else {
            matchNested(node.addChild(), key);
        }
    } else if (kind == Kind::unknown) {
        if (value.missing(id.value)) return;
        if (node.m_bindings) {
            if (auto* bound = bindingOf(*node.m_bindings, value[id.value])) {
                matchValue(node.addChild(), key, *bound);
                return;
            }
        }
        auto* prefix = node.m_nodePtr;
        if (node.checkConstValue(prefix, key) && node.checkConstKeyValue(prefix, id.op, id.value)) {
            forEachLiteral(*prefix, [&](CellI& literal, CellI&) {
                auto& branch = node.addChild();
                branch.checkKey(key);
                branch.checkKeyValue(id.op, id.value);
                branch.checkAndCaptureValue(literal, value[id.value]);
            });
        }
    } else if (operand->has(id.value)) {
        matchValue(node.addChild(), key, (*operand)[id.value]);
    }
}

void matchDescriptionMember(SearchNode& node, ToolFinder::DescriptionKind kind)
{
    auto& pointer     = node.pointer();
    auto& cell        = *pointer.m_cellPtr;
    const bool solver = kind == ToolFinder::DescriptionKind::solver;
    auto field        = describeMember(descriptionCursor(cell, pointer.m_memberNodePtr));
    if (field.kind == DescriptionField::Kind::literal) {
        node.checkKeyValue(field.key, field.value);
    } else if (field.kind == DescriptionField::Kind::internal) {
        matchNested(node, field.key);
    } else if (solver && field.kind != DescriptionField::Kind::parameter) {
        matchSolverInput(node, field);
    } else {
        matchPatternInput(node, field);
    }
}
} // namespace

void ToolFinder::SolverState::run()
{
    TRACE(toolFinderExplore, "SolverState::run");

    SolverStateNode* startSolverNodePtr = &startSolverNode();
    m_nextStates.push_back(startSolverNodePtr);

    while (!m_nextStates.empty()) {
        SolverStateNode* solverNodePtr = m_nextStates.front();
        m_nextStates.pop_front();

        if (solverNodePtr->m_matchStatus == SolverStateNode::MatchStatus::accepted) {
            SolverStateNode& lastSolverNode = *solverNodePtr;
            solverNodePtr = solverNodePtr->step();
            printAsDot();
            if (&lastSolverNode == solverNodePtr) {
                continue;
            }
            if (lastSolverNode.m_matchStatus == SolverStateNode::MatchStatus::finished) {
                TRACE(toolFinderExplore, "getSolvers solver found");
                m_resultFn(lastSolverNode);
                continue;
            }
            if (lastSolverNode.m_matchStatus == SolverStateNode::MatchStatus::failed) {
                TRACE(toolFinderExplore, "getSolvers deadend");
                continue;
            }
        }
        matchDescriptionMember(*solverNodePtr, m_kind);
        if (solverNodePtr->m_matchStatus == SolverStateNode::MatchStatus::failed) {
            TRACE(toolFinderExplore, "getSolvers deadend");
            continue;
        }
        addNextState(*solverNodePtr);
    }
}

// ============================================================================
void ToolFinder::SolverState::addNextState(SolverStateNode& solverStateNode)
{
    TRACE(toolFinderExplore, "getSolvers accepted: {}, {}", solverStateNode.m_inputCommand, solverStateNode.m_solverPointer.printKV());
    solverStateNode.m_matchStatus = SolverStateNode::MatchStatus::accepted;
    m_nextStates.push_back(&solverStateNode);
}

// ============================================================================
ToolFinder::SolverPointer::SolverPointer() = default;

// ============================================================================
ToolFinder::SolverPointer::SolverPointer(CellI& description) :
    m_cellPtr(&description)
{
}

// ============================================================================
ToolFinder::SolverPointer::SolverPointer(SolverPointer* parent, CellI* cellPtr, CellI* memberNodePtr) :
    m_parent(parent), m_cellPtr(cellPtr), m_memberNodePtr(memberNodePtr)
{
}

// ============================================================================
CellI& ToolFinder::SolverPointer::memberName()
{
    return descriptionCursor(*m_cellPtr, m_memberNodePtr).key();
}

// ============================================================================
CellI& ToolFinder::SolverPointer::memberValue()
{
    return describeMember(descriptionCursor(*m_cellPtr, m_memberNodePtr)).value;
}

// ============================================================================
std::string ToolFinder::SolverPointer::printKV()
{
    return fmt::format("{}:{}", (*m_cellPtr).__type__().label(), memberName().label());
}

// ============================================================================
ToolFinder::SolverPointer ToolFinder::SolverPointer::step(SolverStateNode& solverStateNode, int& popCount)
{
    if (solverStateNode.m_inputCommand == SolverStateNode::InputCommand::push) {
        return { this, &memberValue(), nullptr };
    }

    for (auto* cursor = this; cursor; cursor = cursor->m_parent) {
        auto operand = descriptionCursor(*cursor->m_cellPtr, cursor->m_memberNodePtr);
        if (operand.next()) return { cursor->m_parent, cursor->m_cellPtr, operand.node() };
        if (cursor->m_parent) ++popCount;
    }
    return {};
}

// ============================================================================
bool ToolFinder::SolverPointer::isLast()
{
    return !m_cellPtr;
}

// ============================================================================
ToolFinder::SolverStateNode::SolverStateNode(SolverState& state, SolverPointer solverPointer, CellI* nodePtr) :
    m_state(state),
    m_inputCommand(InputCommand::and_),
    m_nodePtr(nodePtr),
    m_parent(nullptr),
    m_solverPointer(solverPointer),
    m_matchStatus(MatchStatus::created),
    m_capturedPath(nullptr),
    m_capturedValue(nullptr),
    m_capturedVar(nullptr)
{
}

// ============================================================================
ToolFinder::SolverStateNode::SolverStateNode(SolverState& state, SolverPointer solverPointer, CellI* nodePtr, SolverStateNode& parent) :
    m_state(state),
    m_inputCommand(InputCommand::and_),
    m_nodePtr(nodePtr),
    m_parent(&parent),
    m_solverPointer(solverPointer),
    m_matchStatus(MatchStatus::created),
    m_capturedPath(parent.m_capturedPath),
    m_capturedValue(parent.m_capturedValue),
    m_capturedVar(parent.m_capturedVar),
    m_matchFrame(parent.m_matchFrame),
    m_bindings(parent.m_bindings)
{
}

bool ToolFinder::SolverStateNode::checkConstValue(CellI*& node, CellI& value)
{
    return m_state.m_toolFinder.checkConstValue(node, value);
}

bool ToolFinder::SolverStateNode::checkConstKeyValue(CellI*& node, CellI& key, CellI& value)
{
    return m_state.m_toolFinder.checkConstKeyValue(node, key, value);
}

void ToolFinder::SolverStateNode::checkKey(CellI& key)
{
    m_subCommands.emplace_back(SubCommand::Kind::checkKey, &key, nullptr);
}

void ToolFinder::SolverStateNode::checkAndCaptureValue(CellI& key, CellI& value)
{
    m_subCommands.emplace_back(SubCommand::Kind::checkAndCaptureValue, &key, &value);
}

void ToolFinder::SolverStateNode::checkKeyValue(CellI& key, CellI& value)
{
    m_subCommands.emplace_back(SubCommand::Kind::checkKeyValue, &key, &value);
}

void ToolFinder::SolverStateNode::or_()
{
    m_inputCommand = InputCommand::or_;
}

void ToolFinder::SolverStateNode::push()
{
    m_inputCommand = InputCommand::push;
}

bool ToolFinder::SolverStateNode::empty()
{
    return m_subCommands.empty();
}

bool ToolFinder::SolverStateNode::evaluate()
{
    bool ret = true;
    for (auto& command : m_subCommands) {
        ret &= command.evaluate(m_state.m_toolFinder, m_nodePtr);
        if (ret == false) {
            return ret;
        }
        if (command.m_kind == SubCommand::Kind::checkAndCaptureValue) {
            if (m_bindings) {
                // A bound input follows a literal edge in matchPatternInput.
                // Only a new binding needs a private copy for this branch.
                auto next = std::make_shared<Bindings>(*m_bindings);
                auto [it, inserted] = next->emplace(command.m_key2, command.m_key1);
                if (!inserted && it->second != command.m_key1) return false;
                m_bindings = std::move(next);
                continue;
            }
            // Tool synthesis still emits one assignment builder and its path.
            if (m_capturedValue || m_capturedVar) {
                if (m_capturedValue != command.m_key1) {
                    return false;
                }
                if (m_capturedVar != command.m_key2) {
                    return false;
                }
            } else {
                m_capturedValue = command.m_key1;
                m_capturedVar   = command.m_key2;
                if (m_state.m_saveCapturePaths) {
                    m_capturedPath = saveCurrentPath();
                }
            }
        }
    }

    return ret;
}

CellI* ToolFinder::SolverStateNode::saveCurrentPath()
{
    auto& w   = m_state.m_toolFinder.w;
    List& ret = *new List(w, w.std.Cell, fmt::format("path for {}", m_capturedVar->label()));
    SolverPointer* solverPointer = &m_solverPointer;
    while (solverPointer) {
        ret.addFront(w.ast.parameter(solverPointer->memberName()));
        solverPointer = solverPointer->m_parent;
    }

    return &ret;
}

bool ToolFinder::SolverStateNode::SubCommand::evaluate(ToolFinder& toolFinder, CellI*& node)
{
    switch (m_kind) {
    case Kind::nop:
        return true;
    case Kind::checkKey:
        return toolFinder.checkConstValue(node, *m_key1);
    case Kind::checkAndCaptureValue:
        return toolFinder.checkLiteral(node, *m_key1);
    case Kind::checkKeyValue:
        return toolFinder.checkConstKeyValue(node, *m_key1, *m_key2);
    };

    return false;
}

std::string ToolFinder::SolverStateNode::SubCommand::printKey1()
{
    if (!m_key1) {
        return "";
    }
    return (*m_key1).label();
}

std::string ToolFinder::SolverStateNode::SubCommand::printKey2()
{
    if (!m_key2) {
        return "";
    }
    return (*m_key2).label();
}

void ToolFinder::SolverStateNode::syncMatchState(const SolverStateNode& other)
{
    m_nodePtr       = other.m_nodePtr;
    m_capturedPath  = other.m_capturedPath;
    m_capturedValue = other.m_capturedValue;
    m_capturedVar   = other.m_capturedVar;
    m_matchFrame    = other.m_matchFrame;
    m_bindings      = other.m_bindings;
}

ToolFinder::SolverStateNode& ToolFinder::SolverStateNode::addNext(SolverStateNode*& solverNodePtr)
{
    m_children.push_back(std::make_unique<SolverStateNode>(m_state, solverNodePtr->m_solverPointer, solverNodePtr->m_nodePtr, *this));
    auto* ret     = m_children.back().get();
    solverNodePtr = ret;

    return *ret;
}

ToolFinder::SolverStateNode& ToolFinder::SolverStateNode::addChild()
{
    m_children.push_back(std::make_unique<SolverStateNode>(m_state, m_solverPointer, m_nodePtr, *this));
    auto* ret = m_children.back().get();

    return *ret;
}

CellI* ToolFinder::SolverStateNode::lookupLocal(CellI& variable) const
{
    return lookupBinding(variable, m_matchFrame);
}

ToolFinder::SolverStateNode* ToolFinder::SolverStateNode::step()
{
    auto& id = m_state.m_toolFinder.id;

    if (!evaluate()) {
        m_matchStatus = MatchStatus::failed;
        return nullptr;
    }

    if (m_inputCommand == InputCommand::or_) {
        m_matchStatus = SolverStateNode::MatchStatus::checked;
        for (auto& child : m_children) {
            child->syncMatchState(*this);
            m_state.addNextState(*child);
        }
        return this;
    }

    int popCount = 0;
    SolverPointer nextPointer = pointer().step(*this, popCount);
    if (nextPointer.isLast()) {
        m_matchStatus = MatchStatus::finished;
        return nullptr;
    }
    m_matchStatus = MatchStatus::checked;

    SolverStateNode* solverNodePtr = this;
    solverNodePtr->addNext(solverNodePtr).pointer(nextPointer);
    for (int i = 0; i < popCount; ++i) {
        solverNodePtr->checkKeyValue(id.op, id.pop);
    }
    // The next input may enumerate literal children immediately (e.g.
    // get(pixel, green) == X). Consume the pops before it inspects the trie.
    if (!solverNodePtr->empty()) {
        if (!solverNodePtr->evaluate()) {
            m_matchStatus = MatchStatus::failed;
            return nullptr;
        }
        solverNodePtr->m_subCommands.clear();
    }

    return solverNodePtr;
}

ToolFinder::SolverPointer& ToolFinder::SolverStateNode::pointer()
{
    return m_solverPointer;
}

void ToolFinder::SolverStateNode::pointer(CellI& description)
{
    m_solverPointer = SolverPointer(description);
}

void ToolFinder::SolverStateNode::pointer(SolverPointer& solverPointer)
{
    m_solverPointer = solverPointer;
}

// ============================================================================
std::vector<CellI*> ToolFinder::getSolvers(CellI& description, LookupResult result)
{
    TRACE(toolFinderExplore, "getSolvers {}", description.label());

    std::vector<CellI*> results;
    SolverState solverState(&m_solvers[id.rootNode], *this, description, DescriptionKind::solver);

    solverState.m_resultFn = [this, &results, result](SolverStateNode& solverNode) {
        auto* entry = terminalEntry(*solverNode.m_nodePtr);
        if (entry && entry->has(id.solver)) {
            results.push_back(result == LookupResult::entries ? entry : &(*entry)[id.solver]);
        }
    };

    solverState.run();

    return results;
}

// ============================================================================
bool ToolFinder::rememberPermutation(ToolIndex& permutations, CellI& description)
{
    auto path = descriptionKey(description, KeyMode::permutation);
    if (permutations.hasKey(*path)) {
        return false;
    }
    permutations.store(std::move(path), description);
    return true;
}

// ============================================================================
bool ToolFinder::checkConstValue(CellI*& node, CellI& value)
{
    if (!node || node->missing(id.children) || &value == &id.__type__) {
        return false;
    }
    auto& children = (*node)[id.children];
    if (children.missing(value)) {
        return false;
    }
    TRACE(toolFinderLookup, "MATCH: {}", value.label());
    node = &children[value];
    return true;
}

bool ToolFinder::checkLiteral(CellI*& node, CellI& value)
{
    if (&value == &id.__type__ || &value == &id.op) {
        return checkConstValue(node, id.op) && checkConstValue(node, &value == &id.__type__ ? id.type : id.op);
    }
    return checkConstValue(node, value);
}

bool ToolFinder::checkConstKeyValue(CellI*& node, CellI& key, CellI& value)
{
    if (&key == &id.__type__) {
        return checkConstValue(node, id.op) && checkConstValue(node, id.type) && checkLiteral(node, value);
    }
    return checkConstValue(node, key) && checkLiteral(node, value);
}

// ============================================================================
namespace {
struct FoldingTarget
{
    CellI* cell;
    CellI* parent;
    CellI* key;
};

// The solver simplifies one expression at a time. Follow its first nested
// operand in schema order, just as when exploring permutations.
FoldingTarget findFoldingTarget(CellI& cell, const DescriptionPath* parent = nullptr)
{
    using Kind = DescriptionField::Kind;
    checkDescriptionPath(cell, parent);
    auto cursor = descriptionCursor(cell);
    if (!cursor.first()) return {};
    bool allConstant = true;
    do {
        auto field = describeMember(cursor);
        if (field.kind == Kind::expression) {
            DescriptionPath step { cell, field.key, parent };
            return findFoldingTarget(field.value, &step);
        }
        if (field.kind != Kind::constant) allConstant = false;
    } while (cursor.next());
    if (!allConstant) return {};
    return { &cell, parent ? &parent->cell : nullptr, parent ? &parent->key : nullptr };
}
} // namespace

bool ToolFinder::isConstantFoldingPossible(CellI& description)
{
    return findFoldingTarget(description).cell != nullptr;
}

// ============================================================================
CellI& ToolFinder::doConstantFolding(CellI& description)
{
    auto [cell, parent, key] = findFoldingTarget(description);
    if (!cell) return description;
    (*cell)();
    auto& value = (*cell)[id.value];
    if (!parent) return value;
    parent->set(*key, w.op.const_(value));
    return description;
}

// ============================================================================
class RecombineInfo
{
public:
    RecombineInfo(CellI& outCell) :
        w(outCell.w),
        m_parent(nullptr),
        m_outCellPtr(&outCell),
        m_outKeyPtr(nullptr),
        m_referenceOutKeyPtr(nullptr),
        m_cellToRecombine(nullptr),
        m_firstBuilderNodePtr(nullptr),
        m_builderNodePtr(nullptr),
        m_firstMappingNodePtr(nullptr),
        m_mappingNodePtr(nullptr)
    {
    }

    RecombineInfo(RecombineInfo& parent, CellI& outKey, CellI& cellToRecombine) :
        w(parent.w),
        m_parent(&parent),
        m_outCellPtr(nullptr),
        m_outKeyPtr(nullptr),
        m_referenceOutKeyPtr(&outKey),
        m_cellToRecombine(&cellToRecombine),
        m_firstBuilderNodePtr(&cellToRecombine.__type__()[w.id.selfBuilders][w.id.builder][w.id.first]),
        m_builderNodePtr(m_firstBuilderNodePtr),
        m_firstMappingNodePtr(&cellToRecombine.__type__()[w.id.selfBuilders][w.id.memberMapping][w.id.first]),
        m_mappingNodePtr(m_firstMappingNodePtr)
    {
    }

    void setParent()
    {
        m_parent->m_children.push_back(this);
    }

    bool prepareBuild()
    {
        if (!m_parent) {
            return false;
        }
        m_outCellPtr = m_parent->outCell();
        m_outKeyPtr  = m_parent->mappedKey(*m_referenceOutKeyPtr);

        return true;
    }

    CellI* outCell()
    {
        if (!m_parent) {
            return m_outCellPtr;
        }
        return &(*m_outCellPtr)[*m_outKeyPtr];
    }

    CellI* mappedKey(CellI& key)
    {
        if (!m_parent || m_mappingNodePtr == m_firstMappingNodePtr) {
            return &key;
        } else {
            auto& mapping = static_cast<Map&>((*m_mappingNodePtr)[w.id.value]);
            return &mapping.getValue(key);
        }
    }

    bool step() // true if wrap around, so go from last to first
    {
        if (!m_parent) {
            return true;
        }
        if (CellI* nextOrNull = m_builderNodePtr->getNextOrNullptr()) {
            m_builderNodePtr = nextOrNull;
            m_mappingNodePtr = m_mappingNodePtr->getNextOrNullptr();
            return false;
        } else {
            m_builderNodePtr = m_firstBuilderNodePtr;
            m_mappingNodePtr = m_firstMappingNodePtr;
            return true;
        }
    }

    bool isLast()
    {
        return m_parent == nullptr;
    }

    World& w;
    RecombineInfo* m_parent;
    std::list<RecombineInfo*> m_children;
    CellI* m_outCellPtr;
    CellI* m_outKeyPtr;
    CellI* m_referenceOutKeyPtr;
    CellI* m_cellToRecombine;
    CellI* m_firstBuilderNodePtr;
    CellI* m_builderNodePtr;
    CellI* m_firstMappingNodePtr;
    CellI* m_mappingNodePtr;
};

// ============================================================================
std::list<ToolFinder::RecombineResult> ToolFinder::recombine(ToolIndex& permutations, CellI& description)
{
    std::deque<RecombineInfo> recombineInfos;
    Object outCell(w, std.op.ConstVar);
    std::list<ToolFinder::RecombineResult> ret;
    recombineInfos.push_back({ outCell });
    recombineInfos.push_back({ recombineInfos.back(), id.value, description });
    recombineInfos.back().setParent();

    std::vector<RecombineInfo*> pending { &recombineInfos.back() };
    while (!pending.empty()) {
        auto& parent = *pending.back();
        pending.pop_back();
        auto& cell = *parent.m_cellToRecombine;
        auto cursor = descriptionCursor(cell);
        while (cursor.next()) {
            auto field = describeMember(cursor);
            if (field.kind != DescriptionField::Kind::expression) continue;
            recombineInfos.emplace_back(parent, field.key, field.value);
            recombineInfos.back().setParent();
            pending.push_back(&recombineInfos.back());
        }
    }

    bool hasMorePermutation = true;
    while (hasMorePermutation) {
        for (auto& recombineInfo : recombineInfos) {
            if (recombineInfo.prepareBuild()) {
                buildTool({ *recombineInfo.m_outCellPtr, w.ast.member(*recombineInfo.m_outKeyPtr), *recombineInfo.m_cellToRecombine, (*recombineInfo.m_builderNodePtr)[id.value] });
            }
        }
        CellI& tool = outCell[id.value];
        if (rememberPermutation(permutations, tool)) {
            struct TreeNode
            {
                RecombineInfo& m_recombineInfo;
                Object& m_builderNode;
            };
            std::list<TreeNode> nodes;
            RecombineInfo& firstRecombineInfo = recombineInfos.at(1);
            Object& firstBuilderNode          = *new Object(w, std.op.BuilderNode);
            firstBuilderNode.set(id.originalKey, id.emptyObject);
            firstBuilderNode.set(id.transformedKey, id.emptyObject);
            firstBuilderNode.set(id.builder, (*firstRecombineInfo.m_builderNodePtr)[id.value]);
            nodes.push_back({ firstRecombineInfo, firstBuilderNode });
            bool first = true;

            while (!nodes.empty()) {
                RecombineInfo& currentInfo = nodes.front().m_recombineInfo;
                Object& builderNode        = nodes.front().m_builderNode;

                if (currentInfo.m_children.empty()) {
                    nodes.pop_front();
                    continue;
                }

                List& children = *new List(w, std.op.BuilderNode);
                builderNode.set(id.children, children);
                for (RecombineInfo* recombineInfoChild : currentInfo.m_children) {
                    Object& newBuilderNode = *new Object(w, std.op.BuilderNode);
                    newBuilderNode.set(id.originalKey, *recombineInfoChild->m_referenceOutKeyPtr);
                    newBuilderNode.set(id.transformedKey, *recombineInfoChild->m_outKeyPtr);
                    newBuilderNode.set(id.builder, (*recombineInfoChild->m_builderNodePtr)[id.value]);
                    children.add(newBuilderNode);
                    nodes.push_back({ *recombineInfoChild, newBuilderNode });
                }
                nodes.pop_front();
            }
            if (isConstantFoldingPossible(tool)) {
                ret.push_back({ true, &firstBuilderNode, tool });
            } else {
                ret.push_back({ false, &firstBuilderNode, tool });
            }
        }

        // stepping
        bool wrapAround = true;
        auto lastIt     = recombineInfos.begin() + recombineInfos.size() - 1;
        while (true) {
            auto& recombineInfo = *lastIt;
            if (wrapAround) {
                wrapAround = recombineInfo.step();
            }
            if (recombineInfo.isLast() || !wrapAround) {
                break;
            }
            --lastIt;
        }
        hasMorePermutation = !wrapAround;
    }

    return ret;
}

class SubEffect
{
public:
    CellI* cell;
    CellI* key;
    CellI* effect;
};

ToolFinder::BuildToolInfo::BuildToolInfo(CellI& outCell, CellI& outKey, CellI& matchedEffect, CellI& builder) :
    m_outCell(outCell), m_outKey(outKey), m_matchedEffect(matchedEffect), m_builder(builder)
{
}

// ============================================================================
void ToolFinder::buildTool(const BuildToolInfo& buildToolInfo)
{
    auto& ListOfCellStruct = w.getStruct(w.templateId("std::List", id.valueType, std.Cell));

    std::list<BuildToolInfo> toCreate;
    toCreate.push_back(buildToolInfo);

    auto getValuePtrFromValueCell = [this, &ListOfCellStruct](CellI& matchedEffect, CellI& valueCell) -> CellI* {
        if (&valueCell.__type__() == &std.op.ConstVar) {
            return &valueCell;
        } else if (&valueCell.__type__() == &ListOfCellStruct) {
            CellI* valuePtr = &matchedEffect;
            for (CellI& pathItem : valueCell) {
                CellI& currentValue = *valuePtr;
                auto& type = pathItem.__type__();
                if (&type != &std.ast.Member && &type != &std.ast.Parameter) {
                    panic("Unknown builder path item type!");
                }
                auto& key = pathItem[id.key];
                if (CallArguments::isMap(currentValue)) {
                    valuePtr = &CallArguments(currentValue).find(key);
                } else {
                    valuePtr = &currentValue[key];
                }
            }

            return valuePtr;
        } else {
            panic("Unknown builder path item type!");
        }
    };

    while (!toCreate.empty()) {
        BuildToolInfo& buildToolInfo = toCreate.front();
        CellI& matchedEffect         = buildToolInfo.m_matchedEffect;
        CellI& builder               = buildToolInfo.m_builder;
        CellI* retPtr                = &buildToolInfo.m_outCell;
        CellI* retKeyPtr             = &buildToolInfo.m_outKey;
        CellI* slotItemPtr           = &builder[id.first];
        bool first                   = true;
        CellI* primitiveToolPtr      = nullptr;
        std::list<SubEffect> subEffects;
        std::deque<StackNode> stack;
        while (slotItemPtr) {
            CellI& ret = *retPtr;
            CellI& key = (*slotItemPtr)[id.value];

            if (first) {
                if (&key.__type__() != &std.ast.Member || (&key[id.key] != &id.__type__)) {
                    panic("The first item in a builder must be a member with a value of __type__!");
                }
                first               = false;
                CellI& nextSlotItem = (*slotItemPtr)[id.next];
                CellI& valueCell    = nextSlotItem[id.value];
                Object* newObj      = nullptr;
                CellI* typePtr      = nullptr;
                if (&valueCell.__type__() == &std.ast.ConstVar) {
                    typePtr     = &valueCell[id.value];
                    newObj      = new Object(w, *typePtr, fmt::format("built from {}", builder.label()));
                    slotItemPtr = &nextSlotItem;
                } else if (&valueCell.__type__() == &std.ast.PrimitiveToolName) {
                    CellI& ast = valueCell[id.name];
                    typePtr    = &ast[w.id.primitiveTool];
                    newObj     = new Object(w, *typePtr, fmt::format("built from {}", builder.label()));
                    (*newObj).set(w.id.ast, ast);
                    primitiveToolPtr = &ast;
                } else {
                    panic("Builder type is not a constant value!");
                }
                newObj->set(id.state, std.op.State.ready); // TODO
                CellI& type = *typePtr;
                CellI& retKey = *retKeyPtr;
                if (&retKey.__type__() == &std.ast.Member) {
                    retPtr->set(retKey[id.key], *newObj);
                } else if (&retKey.__type__() == &std.ast.Parameter) {
                    CellI& paramKey = retKey[id.key];
                    CellI& slot     = *new Object(w, std.op.Parameter);
                    slot.set(w.id.key, paramKey);
                    slot.set(w.id.value, (*newObj));
                    (*newObj).set(w.id.stack, (*retPtr)[id.method][id.value]);
                    (*retPtr)[id.parameters].set(paramKey, slot);
                } else {
                    panic("Unknown builder item type");
                }
                retPtr = newObj;
                TRACE(toolFinderLookup, "BUILD: __type__:{}", type.label());

                slotItemPtr = &nextSlotItem;
            } else if (primitiveToolPtr) {
                if (&key == &id.pop) {
                    TRACE(toolFinderLookup, "BUILD: pop");
                    retPtr           = stack.back().effectPtr;
                    primitiveToolPtr = stack.back().slotItemPtr;
                    retKeyPtr        = stack.back().paramItemPtr;
                    stack.pop_back();
                    slotItemPtr      = slotItemPtr->getNextOrNullptr();
                    first            = false;
                    std::cout << "";
                    continue;
                }
                CellI& unwrappedKey  = key[id.key];
                CellI& nextSlotItem  = (*slotItemPtr)[id.next];
                slotItemPtr          = &nextSlotItem;
                CellI& valueCell     = nextSlotItem[id.value];
                if (&valueCell == &id.push) {
                    TRACE(toolFinderLookup, "BUILD: push to '{}'", unwrappedKey.label());
                    stack.push_back({ retPtr, primitiveToolPtr, retKeyPtr });
                    retKeyPtr        = &key;
                    primitiveToolPtr = nullptr;
                    slotItemPtr      = slotItemPtr->getNextOrNullptr();
                    first            = true;
                    std::cout << "";
                    continue;
                }
                CellI* valuePtr      = getValuePtrFromValueCell(matchedEffect, valueCell);
                if (!(&(*valuePtr).__type__() == &std.op.UnknownVar || &(*valuePtr).__type__() == &std.op.ConstVar)) {
                    subEffects.push_back({ retPtr, &w.ast.member(unwrappedKey), valuePtr });
                    TRACE(toolFinderLookup, "BUILD: '{}' is a sub effect", unwrappedKey.label());
                } else {
                    ret.set(unwrappedKey, *valuePtr);
                    TRACE(toolFinderLookup, "BUILD: '{}':{}", unwrappedKey.label(), (*valuePtr).label());
                }
            } else if (&key.__type__() == &std.ast.Member) {
                CellI& unwrappedKey = key[id.key];
                CellI& nextSlotItem = (*slotItemPtr)[id.next];
                CellI& valueCell    = nextSlotItem[id.value];
                CellI* valuePtr     = getValuePtrFromValueCell(matchedEffect, valueCell);

                if (!(&(*valuePtr).__type__() == &std.op.UnknownVar || &(*valuePtr).__type__() == &std.op.ConstVar)) {
                    subEffects.push_back({ retPtr, &key, valuePtr });
                    TRACE(toolFinderLookup, "BUILD: '{}' is a sub effect", unwrappedKey.label());
                } else {
                    ret.set(unwrappedKey, *valuePtr);
                    TRACE(toolFinderLookup, "BUILD: '{}':{}", unwrappedKey.label(), (*valuePtr).label());
                }
                slotItemPtr = &nextSlotItem;
            } else if (&key.__type__() == &std.ast.Parameter) {
                CellI& unwrappedKey = key[id.key];
                CellI& nextSlotItem = (*slotItemPtr)[id.next];
                CellI& valueCell    = nextSlotItem[id.value];
                CellI* valuePtr     = getValuePtrFromValueCell(matchedEffect, valueCell);

                if (ret.missing(id.parameters)) {
                    CellI& ParameterType = ret[id.method][id.value][id.parametersType];
                    ret.set(id.parameters, *new Object(w, ParameterType));
                    TRACE(toolFinderLookup, "BUILD: parameters");
                }
                CellI& parameters = ret[id.parameters];
                if (!(&(*valuePtr).__type__() == &std.op.UnknownVar || &(*valuePtr).__type__() == &std.op.ConstVar)) {
                    subEffects.push_back({ retPtr, &key, valuePtr });
                    TRACE(toolFinderLookup, "BUILD: param: '{}' is a sub effect", unwrappedKey.label());
                } else {
                    parameters.set(unwrappedKey, *valuePtr);
                    TRACE(toolFinderLookup, "BUILD: param: '{}':{}", unwrappedKey.label(), (*valuePtr).label());
                }
                slotItemPtr = &nextSlotItem;
            } else {
                panic("Unknown builder item!");
            }

            slotItemPtr = slotItemPtr->getNextOrNullptr();
        }
        for (auto& subEffect : subEffects) {
            CellI& cell             = *subEffect.cell;
            CellI& key              = *subEffect.key;
            CellI& effect           = *subEffect.effect;
            auto subToolBuildersPtr = findBuildersForDescription(effect, DescriptionKind::selfBuilder);

            if (subToolBuildersPtr->empty()) {
                panic("Sub effect not found!");
            }
            CellI* subToolBuilder  = &(*subToolBuildersPtr)[id.first][id.value]; // the first self builder is the copy constructor
            toCreate.push_back({ cell, key, effect, *subToolBuilder });
        }
        toCreate.erase(toCreate.begin());
    }
}

// ============================================================================
ToolFinder::ToolIndex& ToolFinder::indexFor(DescriptionKind descriptionKind)
{
    switch (descriptionKind) {
    case DescriptionKind::consequence:
        return m_consequences;
    case DescriptionKind::selfBuilder:
        return m_selfBuilders;
    case DescriptionKind::solver:
        return m_solvers;
    case DescriptionKind::knowledge:
        return m_knowledge;
    }
    panic("Unknown description kind!");
}

// ============================================================================
bool ToolFinder::checkUnknownsInTool(CellI& effect)
{
    if (&effect.__type__() == &std.op.UnknownVar) return true;
    if (&effect.__type__() == &std.op.ConstVar) return false;

    struct KnownInputs
    {
        bool field(const DescriptionField& field, const DescriptionPath*) const { return field.kind != DescriptionField::Kind::unknown; }
        bool forDefaults(CellI&) const { return true; }
        void leave() const {}
    } known;
    return !visitDescription(effect, known);
}

// ============================================================================
static CellI* findMissingParameterKey(ToolFinder::ConversionToolBlueprint& blueprint)
{
    CellI& tool       = *blueprint.m_tool;
    World& w          = tool.w;
    CellI& filledKey  = *blueprint.m_slotId;
    for (CellI& parameter : tool[w.id.parameters].__type__()[w.id.members]) {
        CellI& key = parameter[w.id.key];
        if (&key != &filledKey) {
            return &key;
        }
    }

    return nullptr;
}

class ConversionLib : public Library
{
public:
    ConversionLib(World& w, Ast::Scope& parentScope, const std::string& conversionToolName, CellI& conversionToolAst, CellI& inputType, CellI& returnType);
    Ast::Scope& m_conversionScope;
};
class ConversionLibAst : public AstHelper
{
public:
    ConversionLibAst(World& w, Ast::Scope& scope, const std::string& conversionToolName, CellI& conversionToolAst, CellI& inputType, CellI& returnType);
};

ConversionLibAst::ConversionLibAst(World& w, Ast::Scope& parentScope, const std::string& conversionToolName, CellI& conversionToolAst, CellI& inputType, CellI& returnType) :
    AstHelper(w)
{
    parentScope.add<Function>(conversionToolName)
        .parameters(
            parameter("from", _(inputType)))
        .returnType(_(returnType))
        .instructions(
            return_(conversionToolAst));
}

ConversionLib::ConversionLib(World& w, Ast::Scope& parentScope, const std::string& conversionToolName, CellI& conversionToolAst, CellI& inputType, CellI& returnType) :
    Library(w, parentScope, "conversion"),
    m_conversionScope(parentScope.add<Ast::Scope>("conversion"))
{
    ConversionLibAst solverLibAst(w, m_conversionScope, conversionToolName, conversionToolAst, inputType, returnType);
}

// ============================================================================
void ToolFinder::createConversionToolFromBlueprint(CellI& from, CellI& to, ToolFinder::ConversionToolBlueprint& blueprint, List& results)
{
    CellI& blueprintTool = *blueprint.m_tool;
    CellI& blueprintKey  = *blueprint.m_slotId;

    DEBUG(toolFinderConversion, "check conversion with tool `{}` from: {}:{}, to: {}", blueprint.m_tool->label(), blueprintKey.label(), from.label(), to.label());

    if (static_cast<Map&>(blueprintTool[id.parameters].__type__()[id.members]).size() == 1) {
        // nothing to solve here, just test
        CellI* toolPtr = nullptr;
        if (blueprintTool.has(w.id.primitiveTool)) {
            CellI& tool = *new Object(w, blueprintTool);
            toolPtr     = &tool;
            tool.set(blueprintKey, w.op.const_(from));
            tool.set(id.state, std.op.State.ready);
        } else {
            CellI& tool = *new Object(w, std.op.Call);
            toolPtr     = &tool;
            tool.set(id.method, *blueprint.m_tool);
            Map& parameters = w.op.parameters(blueprintKey, w.op.const_(from));
            tool.set(id.parameters, parameters);
        }
        CellI& tool = *toolPtr;
        tool();
        if (&tool[id.value] != &to) {
            return;
        }
        std::string conversionToolName = fmt::format("conversionToolFor_{}", blueprintTool[id.name].label());
        Ast::Base* conversionToolAstPtr = nullptr;
        if (blueprintTool.has(w.id.primitiveTool)) {
            conversionToolAstPtr = &w.ast.call(w.ast.parameter(w.name("from")), w.ast.primitiveToolName(blueprintTool));
        } else {
            panic("TODO");
        }
        Ast::Base& conversionToolAst = *conversionToolAstPtr;

        Ast::Scope rootScope(w, "toolFinder");
        Compiler compiler(w);
        ConversionLib conversionLib(w, rootScope, conversionToolName, conversionToolAst, from.__type__(), to.__type__());
        conversionLib.include(w.arcLib());
        compiler.compile(conversionLib);
        auto& conversionTool        = conversionLib.getFunction(fmt::format("conversion::{}", conversionToolName));
        auto& astFunction           = conversionLib.m_conversionScope.getItem<Ast::Function>(conversionToolName);
        auto& compiledDescription   = compiler.compileAsDescription(conversionToolAst, astFunction);
        auto& serializedDescription = serializeEffect(compiledDescription);

        DEBUG(toolFinderConversion, " generating fn {}(from:{}) -> {} ...\n{}", blueprint.m_tool->label(), from.label(), to.label(), conversionTool.printAsValue());
        results.add(w.ast.kvPair(serializedDescription, conversionTool));
        return;
    }
    if (static_cast<Map&>(blueprintTool[id.parameters].__type__()[id.members]).size() != 2) {
        return;
    }

    CellI* missingSlotIdPtr = findMissingParameterKey(blueprint);
    if (!missingSlotIdPtr) {
        return; // TODO
    }

    CellI& firstParam = blueprintTool[id.parameters].__type__()[id.members][id.list][id.first][id.value][id.value][id.name];
    bool swappedParams = &firstParam != &blueprintKey;
    TRACE(toolFinderConversion, " swappedParams: {}", swappedParams);

    // this is the from in "tool(from, x) == to"
    Object unknownX(w, std.op.ConstVar, "unknownX");
    CellI& missingSlotId = *missingSlotIdPtr;
    auto& getValueFromX  = w.op.get(w.op.unknown_(unknownX), w.op.const_(id.value));
    getValueFromX.set(id.state, std.op.State.missingInput);
    CellI* toolPtr = nullptr;
    if (blueprintTool.has(w.id.primitiveTool)) {
        CellI& tool = *new Object(w, blueprintTool);
        toolPtr     = &tool;
        tool.set(blueprintKey, w.op.const_(from));
        tool.set(missingSlotId, getValueFromX);
    } else {
        CellI& tool = *new Object(w, std.op.Call);
        toolPtr     = &tool;
        tool.set(id.method, *blueprint.m_tool);
        Map& parameters = w.op.parameters(blueprintKey, w.op.const_(from), missingSlotId, getValueFromX);
        tool.set(id.parameters, parameters);
    }
    CellI& tool = *toolPtr;
    CellI& missingSlotEquation = w.op.equal(tool, w.op.const_(to));
    missingSlotEquation.label("tool(from, x) == to");
    DEBUG(toolFinderConversion, " missingSlotEquation: {}", missingSlotEquation.printAsValue());
    CellI* solvedMissingSlotEquationPtr = solve(missingSlotEquation);
    if (!solvedMissingSlotEquationPtr) {
        return;
    }

    CellI& solvedMissingSlotEquation = (*solvedMissingSlotEquationPtr)[id.first][id.value];
    List* missingSlotSolversPtr      = &findToolsByDescription(solvedMissingSlotEquation, DescriptionKind::consequence);
    if (!missingSlotSolversPtr) {
        return;
    }

    List& missingSlotSolvers = *missingSlotSolversPtr;

    for (CellI& missingSlotSolver : missingSlotSolvers) {
        //        std::cout << blueprint << '\n';
        // printAsValue(missingSlotSolver, "");
        missingSlotSolver();

        CellI& solvedX = unknownX[id.value];

        // TODO we need to validate this value somewhere. In case of Division it can not be in the rhs
        // HACK
        if ((&solvedX == &w._0_) && (&blueprintTool == &w.std.op.Divide)) {
            DEBUG(toolFinderConversion, " Division by zero, skipped");
            continue;
        }

        DEBUG(toolFinderConversion, " solved equation: {}  =>  {}  =>  {} = {}", solvedMissingSlotEquation.printAsValue(), missingSlotSolver.printAsValue(), unknownX.label(), solvedX.label());
        TRACE(toolFinderConversion, "unknownX.value = {}", solvedX.label());

        Ast::Scope rootScope(w, "toolFinder");
        Compiler compiler(w);

        std::string conversionToolName = fmt::format("conversionToolFor_{}", blueprintTool[id.name].label());
        Ast::Base* conversionToolAstPtr = nullptr;
        if (blueprintTool.has(w.id.primitiveTool)) {
            // TODO maybe we need a dedicated AST cell that accept parameter names also in compiled form
            // so we know, that the op.LHS or op.RHS is the solvedX, but we currently can not express this with AST nodes as call expect an obj
            if (swappedParams) {
                conversionToolAstPtr = &w.ast.call(w.ast._(solvedX), w.ast.primitiveToolName(blueprintTool))(id.other, w.ast.parameter(w.name("from")));
            } else {
                conversionToolAstPtr = &w.ast.call(w.ast.parameter(w.name("from")), w.ast.primitiveToolName(blueprintTool))(id.other, w.ast._(solvedX));
            }
        } else {
            panic("TODO");
        }
        Ast::Base& conversionToolAst = *conversionToolAstPtr;
        ConversionLib conversionLib(w, rootScope, conversionToolName, conversionToolAst, from.__type__(), to.__type__());
        conversionLib.include(w.arcLib());
        compiler.compile(conversionLib);
        auto& conversionTool        = conversionLib.getFunction(fmt::format("conversion::{}", conversionToolName));
        auto& astFunction           = conversionLib.m_conversionScope.getItem<Ast::Function>(conversionToolName);
        auto& compiledDescription   = compiler.compileAsDescription(conversionToolAst, astFunction);
        auto& serializedDescription = serializeEffect(compiledDescription);

        DEBUG(toolFinderConversion, " generating fn {}(X:{}, from:{}) -> {} ...\n{}", blueprint.m_tool->label(), solvedX.label(), from.label(), to.label(), conversionTool.printAsValue());
        results.add(w.ast.kvPair(serializedDescription, conversionTool));
    }
}

// ============================================================================
CellI& ToolFinder::findConversionTools(CellI& from, CellI& to)
{
    DEBUG(toolFinderConversion, "");
    DEBUG(toolFinderConversion, "findConversionTools from: {}, to: {}", from.printAsValue(), to.printAsValue());
    DEBUG(toolFinderConversion, "");

    List& results = *new List(w, std.List);
    findConversionToolsByType(from, to, results);
    findConversionToolsByContainer(from, to, results);

    std::cout << "";

    return results;
}

// ============================================================================
void ToolFinder::findConversionToolsByType(CellI& from, CellI& to, List& results)
{
    CellI& inputType  = from.__type__();
    CellI& outputType = to.__type__();

    ConversionToolKey conversionToolKey(inputType, outputType);

    auto tools = m_conversionTools.equal_range(conversionToolKey);
    if (tools.first != m_conversionTools.end()) {
        DEBUG(toolFinderConversion, "conversionToolKey:{}", conversionToolKey);
    }
    for (auto it = tools.first; it != tools.second; ++it) {
        ConversionToolBlueprint blueprint = it->second;
        //        std::cout << "  " << blueprint << '\n';
        // ConversionToolKey [from: Number, to: Number]: ConversionToolBlueprint [tool: Add, input: lhs]
        createConversionToolFromBlueprint(from, to, blueprint, results);
    }
}

// ============================================================================
void ToolFinder::findConversionToolsByContainer(CellI& from, CellI& to, List& results)
{
}

// ============================================================================
void ToolFinder::findConversionToolsByContainer2(ToolFinder& localContext, CellI& examples, List& result)
{
    CellI& from = examples[id.first][id.value][id.key];
    CellI& to   = examples[id.first][id.value][id.value];
    std::map<CellI*, CellI*> others;
    for (CellI& exampleKV : examples) {
        CellI& currentFrom = exampleKV[id.key];
        if (&currentFrom == &from) {
            continue;
        }
        CellI& currentTo = exampleKV[id.value];
        others[&currentFrom] = &currentTo;
    }

    Object& fromX = *new Object(w, std.Number, "fromX");
    Object& toX = *new Object(w, std.Number, "toX");

    Ast::Base& astFrom = w.ast.equal(w.ast.call(w.ast._(from), "contains")(id.value, w.ast.unknown_(fromX)), w.ast.true_());
    Ast::Base& astTo   = w.ast.equal(w.ast.call(w.ast._(to), "contains")(id.value, w.ast.unknown_(toX)), w.ast.true_());
    Compiler compiler(w);
    auto& promptFrom = compiler.compileAsPrompt(astFrom);
    auto& promptTo   = compiler.compileAsPrompt(astTo);

    auto buildersFromPtr = localContext.findBuildersForDescription(promptFrom, DescriptionKind::knowledge);
    if (!buildersFromPtr) {
        return;
    }
    auto buildersToPtr = localContext.findBuildersForDescription(promptTo, DescriptionKind::knowledge);
    if (!buildersToPtr) {
        return;
    }
    std::set<CellI*> setValuesFrom;
    for (CellI& builderFrom : *buildersFromPtr) {
        CellI& valueFrom = builderFrom[id.last][id.value][id.value];
        setValuesFrom.insert(&valueFrom);
    }
    std::set<CellI*> setValuesTo;
    for (CellI& builderTo : *buildersToPtr) {
        CellI& valueTo = builderTo[id.last][id.value][id.value];
        setValuesTo.insert(&valueTo);
    }
    std::vector<CellI*> toCheck;
    if (setValuesFrom == setValuesTo) {
        DEBUG(toolFinderConversion, "hypothesis {} == {}", from.label(), to.label());
        // check this hypothesis on the examples
        for (auto otherPair : others) {
            CellI& otherFrom   = *otherPair.first;
            CellI& otherTo     = *otherPair.second;
            Ast::Base& astFor  = w.ast.for_(w.ast.var_("fromX", std.Number)).in(w.ast._(otherFrom))(
                                     w.ast.equal(w.ast.call(w.ast._(otherTo), "contains")(id.value, w.ast.var_("fromX", std.Number)), w.ast.true_()));
            auto& promptToTest = compiler.compileAsPrompt(astFor);
//            spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::trace);
            auto buildersPtr = localContext.findBuildersForDescription(promptToTest, DescriptionKind::knowledge);
            if (buildersPtr->empty()) {
                break;
            }
            DEBUG(toolFinderConversion, "examples {} == {}", otherFrom.label(), otherTo.label());
            std::cout << "";
        }

        // hypothesis is ok
        Ast::Base& astFor  = w.ast.for_(w.ast.var_("fromX", std.Number)).in(w.ast._(from))(
                                 w.ast.equal(w.ast.call(w.ast._(to), "contains")(id.value, w.ast.var_("fromX", std.Number)), w.ast.true_()));
        auto& promptToTest = compiler.compileAsPrompt(astFor);
        // spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::trace);
        auto buildersPtr = localContext.findBuildersForDescription(promptToTest, DescriptionKind::knowledge);
        std::cout << "";

    } else {
        for (CellI* fromValuePtr : setValuesFrom) {
            CellI& fromValue = *fromValuePtr;
            for (CellI* toValuePtr : setValuesTo) {
                CellI& toValue = *toValuePtr;
                DEBUG(toolFinderConversion, " from: {}  =>  {}", fromValue.label(), toValue.label());
                CellI& conversionTools = findConversionTools(fromValue, toValue);
                std::cout << "";
            }
        }
    }

    for (CellI& builderFrom : *buildersFromPtr) {
        CellI& valueFrom = builderFrom[id.last][id.value][id.value];
        for (CellI& builderTo : *buildersToPtr) {
            CellI& valueTo = builderTo[id.last][id.value][id.value];
            DEBUG(toolFinderConversion, " from: {}  =>  {}", valueFrom.label(), valueTo.label());
            std::cout << "";
        }
    }

    std::cout << "";
}

// ============================================================================
void ToolFinder::exploreSlotManipulations()
{
    Object& x = *new Object(w, std.Number, "X");

    for (CellI& tool : m_tools) {
        TRACE(toolFinderExplore, "explore: {}", tool.label());

        if (tool.missing(id.returnType)) {
            continue;
        }
        auto& parameters  = static_cast<Map&>(tool[id.parameters].__type__()[id.members]);
        CellI& returnType = tool[id.returnType];
        if (&returnType == &std.Boolean) {
            bool allInputParamIsBoolean = true;
            for (auto& parameter : parameters) {
                CellI& parameterType = parameter[id.value][id.type];
                if (&parameterType != &std.Boolean) {
                    allInputParamIsBoolean = false;
                    break;
                }
            }
            if (!allInputParamIsBoolean) {
                continue;
            }
            if (parameters.size() == 1) {
                auto& booleanTool = *new Object(w, tool);
                booleanTool.set(id.input, w.op.unknown_(x));
                for (auto* result : { &w.false_, &w.true_ }) {
                    auto& equation = w.op.equal(booleanTool, w.op.const_(*result));
                    equation.label(fmt::format("{}(X) == {}", tool.label(), result->label()));
                    exploreSlotManipulationFor(equation);
                }
                continue;
            }

            auto exploreBoolean = [&](CellI& lhs, CellI& rhs, CellI& result) {
                auto& booleanTool = *new Object(w, tool);
                booleanTool.set(id.lhs, lhs);
                booleanTool.set(id.rhs, rhs);
                auto& equation = w.op.equal(booleanTool, w.op.const_(result));
                equation.label(fmt::format("{}({}, {}) == {}", tool.label(), lhs.label(), rhs.label(), result.label()));
                exploreSlotManipulationFor(equation);
            };
            exploreBoolean(w.op.const_(w.true_), w.op.unknown_(x), w.false_);
            exploreBoolean(w.op.unknown_(x), w.op.const_(w.true_), w.false_);
            exploreBoolean(w.op.const_(w.false_), w.op.unknown_(x), w.true_);
            exploreBoolean(w.op.unknown_(x), w.op.const_(w.false_), w.true_);

            printConsequenceNodesAsGrapviz();

            continue;
        }
        if (&returnType != &std.Number) {
            continue;
        }
        bool allInputParamIsNumber = true;
        for (auto& parameter : parameters) {
            CellI& parameterType = parameter[id.value][id.type];
            if (&parameterType != &std.Number) {
                allInputParamIsNumber = false;
                break;
            }
        }
        if (!allInputParamIsNumber) {
            continue;
        }

        auto exploreNumber = [&](CellI& lhs, CellI& rhs, const char* expression) {
            auto& numberTool = *new Object(w, tool);
            numberTool.set(id.lhs, lhs);
            numberTool.set(id.rhs, rhs);
            auto& result = w.op.const_(4);
            result.erase(id.value);
            result.label("4");
            auto& equation = w.op.equal(numberTool, result);
            equation.label(fmt::format("{}{}", tool.label(), expression));
            exploreSlotManipulationFor(equation);
        };
        auto& constant = w.op.const_(2);
        constant.erase(id.value);
        constant.label("2");
        exploreNumber(constant, w.op.unknown_(x), "(x, y) == z");
        exploreNumber(w.op.unknown_(x), constant, "(y, x) == z");
    }
}

struct BuilderWithTool
{
    CellI& m_builder;
    CellI& m_tool;
};

// ============================================================================
void ToolFinder::exploreSlotManipulationFor(CellI& description)
{
    DEBUG(toolFinderExplore, "");
    DEBUG(toolFinderExplore, "input: {}", description.printAsValue());

    ToolIndex seen(w, "permutations");
    auto permutations = recombine(seen, description);
    for (auto& permutationResult : permutations) {
        CellI& permutation = permutationResult.m_recombinedTool;
        auto buildersPtr = findBuildersForDescription(permutation, DescriptionKind::consequence);
        if (!buildersPtr) {
            continue;
        }
        std::list<BuilderWithTool> tools1;
        for (auto& builder : *buildersPtr) {
            TRACE(toolFinderExplore, "build with {}", builder.label());
            Object retVal(w, std.ast.ConstVar);
            buildTool({ retVal, w.ast.member(id.value), permutation, builder });
            auto& tool = retVal[id.value];
            tools1.push_back({ builder, tool });
        }

        for (auto& builderWithTool1 : tools1) {
            auto& tool1 = builderWithTool1.m_tool;
            TRACE(toolFinderExplore, "  1. build: {}", tool1.printAsValue());
            if (&tool1.__type__() == &std.op.Equal && (&tool1[id.lhs].__type__() == &std.op.UnknownVar) && (&tool1[id.rhs].__type__() == &std.op.ConstVar)) {
                DEBUG(toolFinderExplore, "  1. result: {}", tool1.printAsValue());
                addSolver(description, { permutationResult.m_builderForTool, &builderWithTool1.m_builder });
                return;
            }
            auto tool1Permutations = recombine(seen, tool1);
            for (auto& tool1PermutationResult : tool1Permutations) {
                CellI& tool1Permutation = tool1PermutationResult.m_recombinedTool;
                TRACE(toolFinderExplore, "  1. permutation: {}", tool1Permutation.printAsValue());
                if (tool1PermutationResult.m_isConstantFoldingPossible && (&tool1Permutation[id.lhs].__type__() == &std.op.UnknownVar)) {
                    DEBUG(toolFinderExplore, "  1. result: {}", tool1Permutation.printAsValue());
                    addSolver(description, { permutationResult.m_builderForTool, &builderWithTool1.m_builder, tool1PermutationResult.m_builderForTool });
                    return;
                }
                auto buildersPtr = findBuildersForDescription(tool1Permutation, DescriptionKind::consequence);
                if (!buildersPtr) {
                    continue;
                }
                std::list<BuilderWithTool> tools2;
                for (auto& builder : *buildersPtr) {
                    TRACE(toolFinder, "build with {}", builder.label());
                    Object retVal(w, std.ast.ConstVar);
                    buildTool({ retVal, w.ast.member(id.value), tool1Permutation, builder });
                    auto& tool = retVal[id.value];
                    tools2.push_back({ builder, tool });
                }
                for (auto& builderWithTool2 : tools2) {
                    auto& tool2 = builderWithTool2.m_tool;
                    TRACE(toolFinderExplore, "    2. result: {}", tool2.printAsValue());
                    auto tool2Permutations = recombine(seen, tool2);
                    for (auto& tool2PermutationResult : tool2Permutations) {
                        CellI& tool2Permutation = tool2PermutationResult.m_recombinedTool;
                        TRACE(toolFinderExplore, "    2. permutation: {}", tool2Permutation.printAsValue());
                        if (tool2PermutationResult.m_isConstantFoldingPossible && (&tool2Permutation[id.lhs].__type__() == &std.op.UnknownVar)) {
                            TRACE(toolFinderExplore, "  1. result: {}", tool1Permutation.printAsValue());
                            DEBUG(toolFinderExplore, "  2. result: {}", tool2Permutation.printAsValue());
                            addSolver(description, { permutationResult.m_builderForTool, &builderWithTool1.m_builder,
                                tool1PermutationResult.m_builderForTool, &builderWithTool2.m_builder, tool2PermutationResult.m_builderForTool });
                            return;
                        }
                    }
                }
            }
        }
    }
}

} // namespace cells
} // namespace infocell
