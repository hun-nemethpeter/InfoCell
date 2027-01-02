#pragma once

#include "Ast.h"

namespace infocell::cells {

// Each recursive call borrows its lexical context. Leaving a block, including
// on an exception, never changes the resolver used by its parent.
class LocalResolver
{
public:
    explicit LocalResolver(CellI& owner, const LocalResolver* parent = nullptr);

    void declare(Ast::Var& variable, CellI& declaration) const;
    void resolve(Ast::Var& variable) const;
    void bindTemporary(Ast::Var& variable, CellI& declaration) const;

private:
    CellI& m_scope;
};

} // namespace infocell::cells
