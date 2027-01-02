#pragma once
#include "Cells.h"

namespace infocell {
namespace cells {

// A position is a borrowed list node in the schema or the argument map.
// A null starting position denotes the type edge in ToolFinder. The first
// advance selects an operand. No child is read until operand() is called.
class OperandCursor
{
public:
    enum class View { Description, Activation, Arguments };

    OperandCursor(CellI& cell, View view, CellI* current = nullptr);
    bool first();
    bool next();
    CellI* node() const { return m_node; }
    CellI& cell() const { return m_cell; }
    CellI& key() const;
    CellI& operand() const;
    CellI* member() const;
    CellI* activationState() const;

protected:
    CellI& m_cell;
    bool m_map;

private:
    bool select(CellI* node);
    View m_view;
    CellI* m_node;
    bool m_beforeFirst;
};

// A call can use a typed parameter object or a map of direct operands or
// ast::Parameter initializers. Explicit lookup and iteration agree on both.
class CallArguments : public OperandCursor
{
public:
    explicit CallArguments(CellI& args, CellI* current = nullptr) :
        OperandCursor(args, View::Arguments, current)
    {
    }

    CellI& find(CellI& name) const;
    CellI& receiver() const;
    static bool isMap(CellI& args);
};

// Returning false stops before the next operand. The caller decides which
// children to descend into and whether a shared child should be visited again.
template <typename Visitor>
bool visitOperands(CellI& cell, OperandCursor::View view, Visitor&& visit)
{
    OperandCursor cursor(cell, view);
    while (cursor.next()) {
        if (!visit(cursor)) return false;
    }
    return true;
}

} // namespace cells
} // namespace infocell
