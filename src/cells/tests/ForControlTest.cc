#include "CellTestBase.h"
#include "cells/OpActivator.h"

#include <vector>

namespace infocell::cells::test {
namespace {

class ForControlTest : public CellTest
{
protected:
    Ast::Scope root{ w, "root" };
    Ast::Scope& scope = root.add<Ast::Scope>("sample");
    Library library{ w, root, "sample" };
    Compiler compiler{ w };

    Object makeList()
    {
        return Object(w, getStruct(w.templateId("std::List", id.valueType, std.Cell)), w.name("constructor"));
    }

    Object input = makeList();
    Object visits = makeList();
    Object processed = makeList();

    void addPair()
    {
        input.method(w.name("add"), { id.value, _1_ });
        input.method(w.name("add"), { id.value, _2_ });
    }

    Ast::Call& record(Object& list, const char* name = "x")
    {
        return ast.call(ast._(list), "add")(id.value, *ast.var_(name));
    }

    void expectItems(Object& list, std::vector<CellI*> expected)
    {
        std::vector<CellI*> actual;
        for (auto& item : list) actual.push_back(&item);
        EXPECT_EQ(actual, expected);
    }

    void run(Ast::Base& body, CellI* expectedResult = nullptr)
    {
        auto& fn = scope.add<Ast::Function>("run");
        if (expectedResult) fn.returnType(ast._(std.Number));
        fn.instructions(body);
        compiler.compile(library);
        auto& compiled = library.getFunction("sample::run");
        compiled.createSelfStack();
        OpActivator runner(compiled);
        for (int step = 0; step < 20000 && !runner.finished(); ++step) runner.step();
        EXPECT_TRUE(runner.finished());
        if (expectedResult) {
            EXPECT_EQ(compiled.has(id.value) ? &compiled[id.value] : nullptr, expectedResult);
        }
        Object::clearStack(compiled);
    }

    void transferOnVisit(CellI& visit, Ast::Base& branch)
    {
        addPair();
        // Trigger only once, so a stalled iterator produces a finite counterexample.
        auto& condition = ast.same(ast.get(ast._(visits), ast._(id.size)), ast._(visit));
        run(ast.for_("x").in(ast._(input))(ast.block(
            record(visits), ast.if_(condition).then_(branch), record(processed))));
    }
};

TEST_F(ForControlTest, ContinueInNestedBlockSkipsRestOfLoopBody)
{
    // A single-statement block can be elided by the compiler.
    transferOnVisit(_1_, ast.block(ast._(_1_), ast.continue_()));
    expectItems(visits, { &_1_, &_2_ });
    expectItems(processed, { &_2_ });
}

TEST_F(ForControlTest, BreakInNestedBlockLeavesLoop)
{
    transferOnVisit(_1_, ast.block(ast._(_1_), ast.break_()));
    expectItems(visits, { &_1_ });
    expectItems(processed, {});
}

TEST_F(ForControlTest, BreakOnFirstVisitLeavesLoop)
{
    transferOnVisit(_1_, ast.break_());
    expectItems(visits, { &_1_ });
    expectItems(processed, {});
}

TEST_F(ForControlTest, ContinueOnLastElementDoesNotRepeatIt)
{
    transferOnVisit(_2_, ast.continue_());
    expectItems(visits, { &_1_, &_2_ });
    expectItems(processed, { &_1_ });
}

TEST_F(ForControlTest, EmptyContainerSkipsBody)
{
    run(ast.for_("x").in(ast._(input))(record(visits)));
    expectItems(visits, {});
}

TEST_F(ForControlTest, BreakLeavesOnlyInnermostLoop)
{
    addPair();
    auto& inner = ast.for_("y").in(ast._(input))(ast.block(record(visits, "y"), ast.break_()));
    run(ast.for_("x").in(ast._(input))(ast.block(inner, record(processed))));
    expectItems(visits, { &_1_, &_1_ });
    expectItems(processed, { &_1_, &_2_ });
}

TEST_F(ForControlTest, ReturnLeavesFunctionFromLoop)
{
    addPair();
    auto& loop = ast.for_("x").in(ast._(input))(ast.block(record(visits), ast.return_(*ast.var_("x"))));
    run(ast.block(loop, ast.return_(ast._(_3_))), &_1_);
    expectItems(visits, { &_1_ });
}

} // namespace
} // namespace infocell::cells::test
