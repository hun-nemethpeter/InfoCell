#include "CellTestBase.h"
#include "cells/OpActivator.h"

#include <stdexcept>
#include <vector>

namespace infocell::cells::test {
namespace {

class LocalScopeTest : public CellTest
{
protected:
    Ast::Scope root{ w, "root" };
    Ast::Scope& scope = root.add<Ast::Scope>("sample");
    Library library{ w, root, "sample" };
    Compiler compiler{ w };
    Index output{ w };

    template <typename... Statements>
    Object& compile(Statements&... statements)
    {
        scope.add<Ast::Function>("run").instructions(statements...);
        compiler.compile(library);
        return library.getFunction("sample::run");
    }

    Object makeList()
    {
        return Object(w, getStruct(w.templateId("std::List", id.valueType, std.Cell)), w.name("constructor"));
    }

    Ast::Call& record(const char* key, const char* name)
    {
        return ast.set(ast._(output), ast._(w.name(key)), *ast.var_(name));
    }

    void execute(Object& fn)
    {
        fn.createSelfStack();
        OpActivator runner(fn);
        for (int step = 0; step < 20000 && !runner.finished(); ++step) runner.step();
        ASSERT_TRUE(runner.finished());
        Object::clearStack(fn);
    }
};

TEST_F(LocalScopeTest, ForContainerAndFollowingStatementSeeOuterVariable)
{
    auto items = makeList();
    items.method(w.name("add"), { id.value, _2_ });
    auto& fn = compile(
        ast.var_("a") = ast._(items),
        ast.for_("a").in(*ast.var_("a"))(record("inside", "a")),
        record("after", "a"));

    execute(fn);
    EXPECT_EQ(&output[w.name("inside")], &_2_);
    EXPECT_EQ(&output[w.name("after")], &items);
}

TEST_F(LocalScopeTest, GeneratedIteratorDoesNotOverwriteUserVariable)
{
    auto items = makeList();
    items.method(w.name("add"), { id.value, _2_ });
    auto& fn = compile(
        ast.var_("iterator") = ast._(_1_),
        ast.for_("a").in(ast._(items))(record("inside", "iterator")),
        record("after", "iterator"));

    execute(fn);
    EXPECT_EQ(&output[w.name("inside")], &_1_);
    EXPECT_EQ(&output[w.name("after")], &_1_);
}

TEST_F(LocalScopeTest, NestedLoopsRestoreOuterItemAndAdvanceIndependently)
{
    auto outer  = makeList();
    auto inner  = makeList();
    auto visits = makeList();
    outer.method(w.name("add"), { id.value, _1_ });
    outer.method(w.name("add"), { id.value, _2_ });
    inner.method(w.name("add"), { id.value, _3_ });
    inner.method(w.name("add"), { id.value, _4_ });

    auto visit = [&]() -> Ast::Call& { return ast.call(ast._(visits), "add")(id.value, *ast.var_("a")); };
    auto& fn = compile(ast.for_("a").in(ast._(outer))(ast.block(
        visit(),
        ast.for_("a").in(ast._(inner))(visit()),
        visit())));

    execute(fn);
    std::vector<CellI*> actual;
    for (auto& value : visits) actual.push_back(&value);
    const std::vector<CellI*> expected{ &_1_, &_3_, &_4_, &_1_, &_2_, &_3_, &_4_, &_2_ };
    EXPECT_EQ(actual, expected);
}

TEST_F(LocalScopeTest, ExplicitDeclarationsShadowByOccurrenceAndRestoreOuterVariable)
{
    auto items = makeList();
    items.method(w.name("add"), { id.value, _3_ });
    auto& a = ast.var_("a", std.Number);
    auto& sharedRead = *a;
    auto save = [&](const char* key) -> Ast::Call& {
        return ast.set(ast._(output), ast._(w.name(key)), sharedRead);
    };
    auto& fn = compile(
        ast.let_(a, ast._(_1_)),
        ast.block(
            ast.let_(a, ast.add(sharedRead, ast._(_1_))),
            save("inner")),
        save("afterBlock"),
        ast.for_(a).in(ast._(items))(save("loop")),
        save("afterLoop"));

    EXPECT_FALSE(a.has(id.symbol));
    execute(fn);
    EXPECT_EQ(&output[w.name("inner")], &_2_);
    EXPECT_EQ(&output[w.name("afterBlock")], &_1_);
    EXPECT_EQ(&output[w.name("loop")], &_3_);
    EXPECT_EQ(&output[w.name("afterLoop")], &_1_);
}

TEST_F(LocalScopeTest, ScopeChainAndFrameSlotsAreOrdinaryCells)
{
    auto items = makeList();
    auto& fn = compile(
        ast.let_(ast.var_("a", std.Number), ast._(_1_)),
        ast.block(ast.let_("a", ast._(_2_))),
        ast.for_("a").in(ast._(items))(ast.block(ast.let_("iterator", *ast.var_("a")))));

    auto& body = fn[id.ast][id.instructions];
    auto& first = body[id.asts][id.first];
    auto& nested = first[id.next][id.value];
    auto& loop = first[id.next][id.next][id.value];
    auto& rootScope = body[id.localScope];
    EXPECT_EQ(&rootScope.__type__(), &std.LocalScope);
    EXPECT_EQ(&fn[id.ast][id.localScope], &rootScope);
    EXPECT_EQ(&rootScope[id.owner], &body);
    EXPECT_FALSE(rootScope.has(id.parent));
    EXPECT_EQ(&nested[id.localScope][id.parent], &rootScope);
    EXPECT_EQ(&loop[id.localScope][id.parent], &rootScope);
    EXPECT_EQ(&loop[id.statement][id.localScope][id.parent], &loop[id.localScope]);

    auto lookup = [&](CellI& owner, const char* name) -> CellI& {
        auto& scope = owner[id.localScope];
        auto& symbol = static_cast<Map&>(scope[id.symbols]).getValue(w.name(name));
        EXPECT_EQ(&symbol.__type__(), &std.LocalSymbol);
        EXPECT_EQ(&symbol[id.scope], &scope);
        EXPECT_EQ(&symbol[id.name], &w.name(name));
        EXPECT_EQ(&symbol[id.declaration][id.variable][id.symbol], &symbol);
        return symbol;
    };
    auto& outer = lookup(body, "a");
    auto& inner = lookup(nested, "a");
    auto& item = lookup(loop, "a");
    auto& user = lookup(loop[id.statement], "iterator");
    auto& temporary = loop[id.iterator][id.symbol];
    EXPECT_EQ(&outer[id.type], &std.Number);
    EXPECT_EQ(&temporary[id.declaration], &loop);
    EXPECT_EQ(&temporary[id.scope], &loop[id.localScope]);
    EXPECT_FALSE(static_cast<Map&>(loop[id.localScope][id.symbols]).hasKey(id.iterator));
    EXPECT_EQ(&fn[id.op][id.input][id.input][id.cell][id.key][id.value], &outer);
    auto& schema = fn[id.localVars];
    EXPECT_FALSE(schema.has(w.name("a")));
    EXPECT_EQ(static_cast<Index&>(schema).size(), 5);
    fn.createSelfStack();
    auto& slots = fn[id.stack][id.value][id.localVars];
    EXPECT_EQ(&slots[outer][id.type], &std.Number);
    EXPECT_NE(&slots[outer], &slots[inner]);
    EXPECT_NE(&slots[inner], &slots[item]);
    EXPECT_NE(&slots[outer], &slots[item]);
    EXPECT_NE(&slots[user], &slots[temporary]);
    int count = 0;
    for (auto& member : slots.membersList()) {
        auto& key = member[id.key];
        EXPECT_EQ(&key.__type__(), &std.LocalSymbol);
        EXPECT_TRUE(schema.has(key));
        EXPECT_EQ(&member[id.value][id.type], &std.op.Var);
        EXPECT_NE(&schema[key], &slots[key]);
        EXPECT_FALSE(schema[key].has(id.value));
        EXPECT_EQ(&slots[key][id.ast][id.symbol], &key);
        EXPECT_EQ(&slots[key].__type__(), &std.op.Var);
        ++count;
    }
    EXPECT_EQ(count, 5);
    Object::clearStack(fn);
}

TEST_F(LocalScopeTest, SingleStatementAndSiblingBlocksKeepDistinctDeclarations)
{
    auto& fn = compile(
        ast.let_("a", ast._(_1_)),
        ast.block(ast.let_("a", ast._(_2_))),
        ast.block(ast.let_("a", ast._(_3_)), record("sibling", "a")),
        record("after", "a"));

    execute(fn);
    EXPECT_EQ(&output[w.name("sibling")], &_3_);
    EXPECT_EQ(&output[w.name("after")], &_1_);
    EXPECT_EQ(static_cast<Index&>(fn[id.localVars]).size(), 3);
}

TEST_F(LocalScopeTest, DuplicateDeclarationFailsAndNextFunctionUsesFreshScope)
{
    EXPECT_THROW(compile(ast.block(ast.let_("a"), ast.let_("a"))), std::invalid_argument);

    Ast::Scope next(w, "next");
    Library other(w, next, "other");
    next.add<Ast::Function>("valid").instructions(ast.let_("a", ast._(_1_)), record("value", "a"));
    compiler.compile(other);
    execute(other.getFunction("valid"));
    EXPECT_EQ(&output[w.name("value")], &_1_);
}

TEST_F(LocalScopeTest, AssignmentUpdatesVisibleLocalAndImplicitLocalsRemainFunctionWide)
{
    auto& fn = compile(
        ast.let_("a", ast._(_1_)),
        ast.block(
            ast.var_("a") = ast._(_2_),
            ast.var_("legacy") = *ast.var_("a")),
        record("updated", "a"),
        record("implicit", "legacy"));

    execute(fn);
    EXPECT_EQ(&output[w.name("updated")], &_2_);
    EXPECT_EQ(&output[w.name("implicit")], &_2_);
    EXPECT_EQ(static_cast<Index&>(fn[id.localVars]).size(), 2);
}

TEST_F(LocalScopeTest, UninitializedDeclarationResetsValueOnEachEntry)
{
    auto items = makeList();
    items.method(w.name("add"), { id.value, _1_ });
    items.method(w.name("add"), { id.value, _2_ });
    auto& fn = compile(ast.for_("item").in(ast._(items))(ast.block(
        ast.let_("a"),
        ast.set(ast._(output), *ast.var_("item"), ast.has(ast.var_("a"), ast._(id.value))),
        ast.var_("a") = *ast.var_("item"))));

    execute(fn);
    EXPECT_EQ(&output[_1_], &false_);
    EXPECT_EQ(&output[_2_], &false_);
}

TEST_F(LocalScopeTest, RepeatedActivationAndSteppingUseFreshFrameSlots)
{
    auto& fn = compile(
        ast.let_("a", ast._(_1_)),
        ast.block(ast.let_("a", ast._(_2_)), record("inner", "a")),
        record("outer", "a"));

    const auto start = w.ap.m_time.value();
    execute(fn);
    const auto steps = w.ap.m_time.value() - start;
    ASSERT_GT(steps, 0u);
    const int live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) {
        output.set(w.name("outer"), _0_);
        output.set(w.name("inner"), _0_);
        fn.createSelfStack();
        auto& locals = fn[id.stack][id.value][id.localVars];
        for (auto& slot : locals.membersList()) EXPECT_FALSE(locals[slot[id.key]].has(id.value));
        const auto before = w.ap.m_time.value();
        fn();
        EXPECT_EQ(w.ap.m_time.value() - before, steps);
        EXPECT_EQ(&output[w.name("inner")], &_2_);
        EXPECT_EQ(&output[w.name("outer")], &_1_);
        Object::clearStack(fn);
    }
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
}

TEST_F(LocalScopeTest, SingleBranchDeclarationsAreIndependent)
{
    auto& fn = compile(
        ast.let_("a", ast._(_1_)),
        ast.if_(ast.true_()).then_(ast.let_("a", ast._(_2_))).else_(ast.let_("a", ast._(_3_))),
        record("after", "a"));

    execute(fn);
    EXPECT_EQ(&output[w.name("after")], &_1_);
    EXPECT_EQ(static_cast<Index&>(fn[id.localVars]).size(), 3);
}

TEST_F(LocalScopeTest, RecursiveCallsPreserveCallerLocals)
{
    auto& counter = scope.add<Ast::Struct>("Counter");
    auto& input   = ast.parameter(id.input);
    auto& recurse = ast.self()("sum")(id.input, ast.subtract(input, ast._(_1_)));
    counter.addMethod("sum")
        .parameters(ast.parameterDeclaration(id.input, ast._(std.Number)))
        .returnType(ast._(std.Number))
        .instructions(
            ast.let_("n", input),
            ast.if_(ast.same(input, ast._(_0_))).then_(ast.return_(*ast.var_("n"))),
            ast.return_(ast.add(recurse, *ast.var_("n"))));
    compiler.compile(library);

    auto& type = library.getStruct("sample::Counter");
    Object instance(w, type);
    auto& method = static_cast<Map&>(type[id.methods]).getValue(w.name("sum"));
    EXPECT_EQ(&instance.method(w.name("sum"), { id.input, _3_ }), &_6_);
    EXPECT_FALSE(method.has(id.stack));
    EXPECT_EQ(&instance.method(w.name("sum"), { id.input, _2_ }), &_3_);
    EXPECT_FALSE(method.has(id.stack));
}

TEST_F(LocalScopeTest, TemplateInstantiationRetainsDeclarationAndType)
{
    scope.add<Ast::Struct>("Sibling");
    auto& box = scope.add<Ast::StructT>("Box");
    box.templateParams(ast.parameterDeclaration("T", ast._(std.Struct)));
    box.addMethod("read")
        .returnType(ast._(std.Number))
        .instructions(
            ast.let_(ast.var_("a", std.Number), ast._(_1_)),
            ast.block(ast.let_("a", ast._(_2_))),
            ast.return_(*ast.var_("a")));
    scope.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("arg", ast.templatedType("Box", "T", ast._(std.Number))))
        .instructions(ast.return_());
    compiler.compile(library);

    auto& type = library.getStruct(w.templateId("sample::Box", w.name("T"), std.Number));
    auto& method = static_cast<Map&>(type[id.methods]).getValue(w.name("read"));
    auto& symbol = static_cast<Map&>(method[id.ast][id.localScope][id.symbols]).getValue(w.name("a"));
    EXPECT_EQ(&symbol[id.type], &std.Number);
    Object instance(w, type);
    EXPECT_EQ(&instance.method("read"), &_1_);
}

} // namespace
} // namespace infocell::cells::test
