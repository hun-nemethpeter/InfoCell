#include "OpTraversal.h"
#include "World.h"

namespace infocell {
namespace cells {

namespace {
CellI& argumentValue(CellI& value)
{
    auto& id = value.w.id;
    if (&value.__type__() == &value.w.std.ast.Parameter && value.has(id.value)) {
        return value[id.value];
    }
    return value;
}
} // namespace

OperandCursor::OperandCursor(CellI& cell, View view, CellI* current) :
    m_cell(cell),
    m_map(view != View::Activation && CallArguments::isMap(cell)),
    m_view(view),
    m_node(current),
    m_beforeFirst(!current)
{
}

bool OperandCursor::first()
{
    auto& id = m_cell.w.id;
    auto& list = m_map ? m_cell[id.list] : m_cell.membersList();
    m_beforeFirst = false;
    return select(list.has(id.first) ? &list[id.first] : nullptr);
}

bool OperandCursor::next()
{
    if (m_beforeFirst) return first();
    return m_node && select(m_node->getNextOrNullptr());
}

bool OperandCursor::select(CellI* node)
{
    auto& id = m_cell.w.id;
    auto& roles = m_cell.w.std.op.Member.Role;
    for (m_node = node; m_node; m_node = m_node->getNextOrNullptr()) {
        if (m_map || m_view == View::Arguments) return true;
        if (m_view == View::Activation) {
            // The phase can identify an unfinished operand even when its
            // value is absent. Never evaluate it while selecting a slot.
            if (activationState()) return true;
        } else {
            auto& slot = *member();
            if (!slot.has(id.role) || !m_cell.has(key())) continue;
            auto& role = slot[id.role];
            if (&role == &roles.input || &role == &roles.constValue || &role == &roles.constVarValue) return true;
        }
    }
    return false;
}

CellI& OperandCursor::key() const
{
    auto& id = m_cell.w.id;
    return m_node ? (*m_node)[id.value][id.key] : id.__type__;
}

CellI* OperandCursor::member() const
{
    auto& id = m_cell.w.id;
    return m_map || !m_node ? nullptr : &(*m_node)[id.value][id.value];
}

CellI* OperandCursor::activationState() const
{
    auto* slot = member();
    auto& state = m_cell.w.id.activationState;
    return slot && slot->has(state) ? &(*slot)[state] : nullptr;
}

CellI& OperandCursor::operand() const
{
    if (!m_node) return m_cell.__type__();
    auto& id = m_cell.w.id;
    if (m_map) return argumentValue((*m_node)[id.value][id.value]);
    auto& name = key();
    if (!m_cell.has(name)) throw "Missing operand";
    return m_cell[name];
}

bool CallArguments::isMap(CellI& args)
{
    return dynamic_cast<Map*>(&args) || args.isA(args.w.std.Map);
}

CellI& CallArguments::find(CellI& name) const
{
    auto& id = m_cell.w.id;
    if (m_map) {
        auto& index = m_cell[id.index];
        if (!index.has(name)) throw "Missing call argument";
        return argumentValue(index[name][id.value][id.value]);
    }
    if (!m_cell.has(name)) throw "Missing call argument";
    return m_cell[name];
}

CellI& CallArguments::receiver() const
{
    return find(m_cell.w.id.self);
}

} // namespace cells
} // namespace infocell
