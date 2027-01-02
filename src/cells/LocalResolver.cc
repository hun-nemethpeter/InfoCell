#include "LocalResolver.h"
#include "World.h"

#include <stdexcept>

namespace infocell::cells {
namespace {

void bind(Ast::Var& variable, CellI& symbol)
{
    auto& id = variable.w.id;
    variable.set(id.symbol, symbol);
    if (!symbol.has(id.type)) symbol.copyMemberFrom(variable, id.type);
    variable.copyMemberFrom(symbol, id.type);
}

void createSymbol(CellI& scope, Ast::Var& variable, CellI& declaration, bool visible)
{
    auto& w       = scope.w;
    auto& id      = w.id;
    auto& name    = variable[id.name];
    auto& symbols = static_cast<Map&>(scope[id.symbols]);
    if (visible && symbols.hasKey(name)) {
        throw std::invalid_argument(fmt::format("Duplicate local declaration '{}'", name.label()));
    }
    auto& symbol = *new Object(w, w.std.LocalSymbol, name.label());
    symbol.set(id.name, name);
    symbol.set(id.scope, scope);
    symbol.set(id.declaration, declaration);
    bind(variable, symbol);
    if (visible) symbols.add(name, symbol);
}

} // namespace

LocalResolver::LocalResolver(CellI& owner, const LocalResolver* parent) :
    m_scope(*new Object(owner.w, owner.w.std.LocalScope, "locals"))
{
    auto& w = owner.w;
    m_scope.set(w.id.owner, owner);
    m_scope.set(w.id.symbols, *new Map(w, w.std.String, w.std.LocalSymbol));
    if (parent) m_scope.set(w.id.parent, parent->m_scope);
    owner.set(w.id.localScope, m_scope);
}

void LocalResolver::declare(Ast::Var& variable, CellI& declaration) const
{
    createSymbol(m_scope, variable, declaration, true);
}

void LocalResolver::bindTemporary(Ast::Var& variable, CellI& declaration) const
{
    // Generated variables have an identity but never enter source name lookup.
    createSymbol(m_scope, variable, declaration, false);
}

void LocalResolver::resolve(Ast::Var& variable) const
{
    auto& id    = variable.w.id;
    auto& name  = variable[id.name];
    auto* scope = &m_scope;
    for (;;) {
        auto& symbols = static_cast<Map&>((*scope)[id.symbols]);
        if (symbols.hasKey(name)) {
            bind(variable, symbols.getValue(name));
            return;
        }
        if (scope->missing(id.parent)) break;
        scope = &(*scope)[id.parent];
    }
    // Existing programs can first use a function local inside a nested block.
    createSymbol(*scope, variable, variable, true);
}

} // namespace infocell::cells
