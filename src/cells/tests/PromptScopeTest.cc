#include "CellTestBase.h"

#include <stdexcept>

namespace infocell::cells::test {
namespace {

class PromptScopeTest : public CellTest
{
protected:
    Compiler compiler{ w };
    Set items{ w, std.Number };

    CellI& symbol(CellI& variable)
    {
        EXPECT_EQ(&variable.__type__(), &std.op.Var);
        EXPECT_EQ(&variable[id.state], &std.op.State.missingInput);
        EXPECT_FALSE(variable.has(id.value));
        auto& result = variable[id.symbol];
        EXPECT_EQ(&result.__type__(), &std.LocalSymbol);
        EXPECT_EQ(&variable[id.ast][id.symbol], &result);
        return result;
    }
};

TEST_F(PromptScopeTest, ForHeaderBindsBodyWithoutRepeatedType)
{
    auto& source = ast.for_(ast.var_("item", std.Number)).in(ast._(items))(
        ast.equal(ast.call(ast._(items), "contains")(id.value, ast.var_("item")), ast.true_()));
    auto& loop = compiler.compileAsPrompt(source);
    auto& item = loop[id.variable];
    auto& argument = loop[id.statement][id.lhs][id.parameters][id.value];

    ASSERT_TRUE(item.has(id.symbol));
    EXPECT_EQ(&symbol(item), &symbol(argument));
    EXPECT_EQ(&argument[id.type], &std.Number);
    EXPECT_EQ(&symbol(item)[id.scope], &loop[id.localScope]);
    EXPECT_EQ(&symbol(item)[id.declaration], &loop[id.localScope][id.owner]);
    EXPECT_FALSE(loop.has(id.iterator));
    EXPECT_FALSE(source.has(id.localScope));
    EXPECT_FALSE(source[id.variable].has(id.symbol));
}

TEST_F(PromptScopeTest, FreshBindingsPerCompilationAndPerName)
{
    auto& source = ast.equal(ast.var_("x", std.Number), ast.var_("x", std.Number));
    auto& first  = compiler.compileAsPrompt(source);
    auto& second = compiler.compileAsPrompt(source);
    auto& other  = compiler.compileAsPrompt(ast.equal(ast.var_("x", std.Number), ast.var_("y", std.Number)));

    ASSERT_TRUE(first[id.lhs].has(id.symbol));
    EXPECT_EQ(&symbol(first[id.lhs]), &symbol(first[id.rhs]));
    EXPECT_EQ(&symbol(second[id.lhs]), &symbol(second[id.rhs]));
    EXPECT_NE(&symbol(first[id.lhs]), &symbol(second[id.lhs]));
    EXPECT_NE(&symbol(first[id.lhs])[id.scope], &symbol(second[id.lhs])[id.scope]);
    EXPECT_NE(&symbol(other[id.lhs]), &symbol(other[id.rhs]));
}

TEST_F(PromptScopeTest, HeaderOnlyPreservesOrderedDefaultsAndOwnScope)
{
    auto& defaults = w.list(ast._(_3_), ast._(_1_), ast._(_3_));
    auto& header   = compiler.compileAsPrompt(ast.for_(ast.var_("item", std.Number), defaults).in(ast._(items)));

    ASSERT_TRUE(header.has(id.localScope));
    EXPECT_FALSE(header.has(id.statement));
    EXPECT_FALSE(header.has(id.iterator));
    auto& names = static_cast<Map&>(header[id.localScope][id.symbols]);
    EXPECT_EQ(&names.getValue(w.name("item")), &symbol(header[id.variable]));
    auto& values = header[id.values];
    EXPECT_EQ(&values[id.size], &_3_);
    EXPECT_EQ(&values[id.first][id.value][id.value], &_3_);
    EXPECT_EQ(&values[id.first][id.next][id.value][id.value], &_1_);
    EXPECT_EQ(&values[id.last][id.value][id.value], &_3_);
}

TEST_F(PromptScopeTest, NestedLoopShadowsOnlyInItsBody)
{
    auto& x = ast.var_("x");
    auto& inner = ast.for_(ast.var_("x", std.Boolean)).in(x)(ast.equal(x, ast.true_()));
    auto& outer = compiler.compileAsPrompt(ast.for_(ast.var_("x", std.Number)).in(ast._(items))(
        ast.block(inner, ast.equal(x, ast._(_1_)))));

    auto& body = outer[id.statement];
    ASSERT_EQ(&body.__type__(), &std.ast.Block);
    auto& nested = body[id.asts][id.first][id.value];
    auto& inside = nested[id.statement][id.lhs];
    auto& after  = body[id.asts][id.last][id.value][id.lhs];
    EXPECT_EQ(&body[id.localScope][id.parent], &outer[id.localScope]);
    EXPECT_EQ(&nested[id.localScope][id.parent], &body[id.localScope]);
    EXPECT_EQ(&symbol(nested[id.container]), &symbol(outer[id.variable]));
    EXPECT_EQ(&symbol(inside), &symbol(nested[id.variable]));
    EXPECT_NE(&symbol(inside), &symbol(outer[id.variable]));
    EXPECT_EQ(&inside[id.type], &std.Boolean);
    EXPECT_EQ(&symbol(after), &symbol(outer[id.variable]));
    EXPECT_EQ(&after[id.type], &std.Number);
    EXPECT_FALSE(x.has(id.type));
    EXPECT_FALSE(x.has(id.symbol));
}

TEST_F(PromptScopeTest, DescriptionSharesOuterBindingsAcrossSiblingLoops)
{
    auto& ref  = ast.var_("i");
    auto& loop = ast.for_(ref).in(ast._(items))(ast.equal(ref, ast._(_1_)));
    Ast::Description source(w);
    source.addPrompt(w.list(ast.let_(ref, ast._(_2_)), loop, loop, ref));
    auto& result = compiler.compileAsPrompt(source);
    auto& first  = result[id.prompt][id.first];
    auto& left   = first[id.next][id.value];
    auto& right  = first[id.next][id.next][id.value];
    auto& outer  = first[id.value][id.variable];
    auto& after  = result[id.prompt][id.last][id.value];

    EXPECT_EQ(&symbol(outer)[id.scope], &result[id.localScope]);
    EXPECT_EQ(&symbol(outer), &symbol(after));
    EXPECT_NE(&symbol(outer), &symbol(left[id.variable]));
    EXPECT_NE(&symbol(left[id.variable]), &symbol(right[id.variable]));
    for (auto* child : { &left, &right }) {
        EXPECT_EQ(&(*child)[id.localScope][id.parent], &result[id.localScope]);
        EXPECT_EQ(&symbol((*child)[id.variable]), &symbol((*child)[id.statement][id.lhs]));
    }
    EXPECT_FALSE(source.has(id.localScope));
    EXPECT_FALSE(loop.has(id.localScope));
    EXPECT_FALSE(ref.has(id.symbol));
}

TEST_F(PromptScopeTest, DeclarationInitializerSeesOuterSymbolAndKeepsItsExpression)
{
    auto& ref = ast.var_("a");
    auto& result = compiler.compileAsPrompt(ast.block(
        ast.let_(ast.var_("a", std.Number), ast._(_1_)),
        ast.block(ast.let_(ref, ast.add(ref, ast._(_2_))), ref),
        ref));
    auto& first  = result[id.asts][id.first];
    auto& outer  = first[id.value];
    auto& nested = first[id.next][id.value][id.asts];
    auto& inner  = nested[id.first][id.value];

    ASSERT_EQ(&outer.__type__(), &std.ast.VarDecl);
    EXPECT_EQ(&outer[id.value][id.value], &_1_);
    EXPECT_EQ(&inner[id.value].__type__(), &std.op.Add);
    EXPECT_EQ(&symbol(inner[id.value][id.lhs]), &symbol(outer[id.variable]));
    EXPECT_NE(&symbol(inner[id.variable]), &symbol(outer[id.variable]));
    EXPECT_EQ(&symbol(inner[id.variable]), &symbol(nested[id.last][id.value]));
    EXPECT_EQ(&symbol(outer[id.variable]), &symbol(result[id.asts][id.last][id.value]));
}

TEST_F(PromptScopeTest, UnknownCaptureNeverBindsByLabel)
{
    Object capture(w, std.Number, "x");
    auto& body = ast.equal(ast.unknown_(capture), ast.var_("x"));
    auto& loop = compiler.compileAsPrompt(ast.for_("x").in(ast._(items))(body));
    auto& unknown = loop[id.statement][id.lhs];
    EXPECT_EQ(&unknown.__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&unknown[id.value], &capture);
    EXPECT_FALSE(unknown.has(id.symbol));
    EXPECT_EQ(&symbol(loop[id.variable]), &symbol(loop[id.statement][id.rhs]));
    EXPECT_EQ(&loop[id.variable][id.type], &std.Cell);

    auto& header = compiler.compileAsPrompt(ast.for_(ast.unknown_(capture), w.list(ast._(_1_))).in(ast._(items)));
    EXPECT_EQ(&header[id.variable].__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&header[id.variable][id.value], &capture);
    EXPECT_FALSE(header[id.variable].has(id.symbol));
    EXPECT_FALSE(static_cast<Map&>(header[id.localScope][id.symbols]).hasKey(w.name("x")));
    EXPECT_FALSE(header.has(id.statement));
}

TEST_F(PromptScopeTest, DuplicateDeclarationDoesNotPolluteNextPrompt)
{
    auto& declaration = ast.let_("a");
    EXPECT_THROW(compiler.compileAsPrompt(ast.block(declaration, declaration)), std::invalid_argument);
    auto& result = compiler.compileAsPrompt(ast.block(declaration, ast.var_("a")));
    auto& first  = result[id.asts][id.first][id.value];
    EXPECT_FALSE(first.has(id.value));
    EXPECT_EQ(&symbol(first[id.variable]), &symbol(result[id.asts][id.last][id.value]));
    EXPECT_FALSE(declaration[id.variable].has(id.symbol));
}

TEST_F(PromptScopeTest, RepeatedReferencesShareIdentityButKeepIndependentState)
{
    auto& x = ast.var_("x");
    auto& result = compiler.compileAsPrompt(ast.equal(x, ast.var_("x", std.Number)));
    auto& lhs = result[id.lhs];
    auto& rhs = result[id.rhs];
    EXPECT_NE(&lhs, &rhs);
    EXPECT_EQ(&symbol(lhs), &symbol(rhs));
    EXPECT_EQ(&lhs[id.type], &std.Number);
    EXPECT_EQ(&rhs[id.type], &std.Number);
    lhs.set(id.value, _1_);
    EXPECT_FALSE(rhs.has(id.value));
    EXPECT_FALSE(rhs[id.symbol].has(id.value));
    EXPECT_FALSE(x.has(id.type));
}

} // namespace
} // namespace infocell::cells::test
