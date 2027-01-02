#include "CellTestBase.h"
#include "arc/hybridcells/ShapeField.h"
#include "cells/printers/ValuePrinter.h"

namespace infocell::cells::test {
namespace {

class ValuePrinterTest : public CellTest
{
protected:
    Ast::Scope root{ w, "root" };
    Ast::Scope& scope = root.add<Ast::Scope>("sample");
    Library library{ w, root, "sample" };
    Compiler compiler{ w };
    CellValuePrinter printer{ w };
    Object items{ w, getStruct(w.templateId("std::List", id.valueType, std.Cell)), w.name("constructor"), "items" };

    CellI& compile(Ast::Base& body)
    {
        scope.add<Ast::Function>("run").instructions(body);
        compiler.compile(library);
        return library.getFunction("sample::run")[id.op];
    }
};

TEST_F(ValuePrinterTest, ReusingPrinterStartsWithEmptyOutput)
{
    EXPECT_EQ(printer.print(_1_), "1");
    EXPECT_EQ(printer.print(_2_), "2");
}

TEST_F(ValuePrinterTest, UnlabelledHybridValuesKeepTheirData)
{
    Number number(w, -23);
    String name(w, "items");
    EXPECT_EQ(number.printAsValue(), "-23");
    EXPECT_EQ(op.const_(number).printAsValue(), "-23");
    EXPECT_EQ(ast._(name).printAsValue(), "items");
}

TEST_F(ValuePrinterTest, HeaderKeepsOrderAndDistinguishesEmptyFromAbsentDefaults)
{
    auto& defaults = w.list(ast._(_3_), ast._(_1_), ast._(_3_));
    auto& header   = ast.for_("x", defaults).in(ast._(items));
    EXPECT_EQ(header.printAsValue(), "for var_x = [3, 1, 3] in items");
    EXPECT_EQ(compiler.compileAsPrompt(header).printAsValue(), header.printAsValue());

    List empty(w, std.Cell);
    auto& exact = ast.for_("x", empty).in(ast._(items));
    EXPECT_EQ(compiler.compileAsPrompt(exact).printAsValue(), "for var_x = [] in items");
    EXPECT_EQ(ast.for_("x").in(ast._(items)).printAsValue(), "for var_x in items");
    Object capture(w, std.Number, "X");
    auto& unknown = ast.for_(ast.unknown_(capture), defaults).in(ast._(items));
    EXPECT_EQ(compiler.compileAsPrompt(unknown).printAsValue(), "for X = [3, 1, 3] in items");
    auto& fn = scope.add<Ast::Function>("sampleLoop");
    EXPECT_EQ(compiler.compileAsDescription(unknown, fn).printAsValue(), "for X = [3, 1, 3] in items");
}

TEST_F(ValuePrinterTest, SourceAndPromptShowTheSameLoopAndBody)
{
    auto& loop = ast.for_("x").in(ast._(items))(ast.block(
        ast.let_("y", ast.var_("x")), ast.equal(ast.var_("y"), ast._(_1_))));
    const char* expected = "for var_x in items {\n    let var_y = var_x;\n    var_y == 1;\n}";
    EXPECT_EQ(loop.printAsValue(), expected);
    auto& prompt = compiler.compileAsPrompt(loop);
    EXPECT_EQ(prompt.printAsValue(), expected);
    EXPECT_FALSE(prompt[id.variable].has(id.value));
    EXPECT_FALSE(loop.has(id.localScope));
}

TEST_F(ValuePrinterTest, SingleStatementAndNestedLoopsKeepTheirScopes)
{
    auto& x = ast.var_("x");
    auto& inner = ast.for_(x).in(x)(ast.equal(x, ast._(_2_)));
    auto& outer = ast.for_(x).in(ast._(items))(ast.block(inner, ast.equal(x, ast._(_1_))));
    auto& prompt = compiler.compileAsPrompt(outer);
    EXPECT_EQ(printer.print(prompt),
        "for var_x in items {\n    for var_x#2 in var_x {\n        var_x#2 == 2;\n    };\n    var_x == 1;\n}");
    EXPECT_EQ(printer.print(prompt[id.statement][id.asts][id.last][id.value]), "var_x == 1");
}

TEST_F(ValuePrinterTest, DeclarationsKeepInitializersAndDistinctCompiledSymbols)
{
    auto& body = ast.block(ast.let_("a", ast._(_2_)),
        ast.block(ast.let_("a", ast._(_3_)), ast.return_(*ast.var_("a"))), ast.let_("b"));
    auto& code = compile(body);
    auto text = code.printAsValue();
    EXPECT_NE(text.find("let var_a = 2;"), std::string::npos) << text;
    EXPECT_NE(text.find("let var_a#2 = 3;"), std::string::npos) << text;
    EXPECT_NE(text.find("return var_a#2"), std::string::npos) << text;
    EXPECT_NE(text.find("let var_b;"), std::string::npos) << text;
    EXPECT_EQ(printer.print(code), text);
    auto& inner = code[id.input][id.next][id.input];
    EXPECT_NE(printer.print(inner).find("let var_a = 3;"), std::string::npos);
}

TEST_F(ValuePrinterTest, ParameterUsesKeyAndOptionalTypeOrValue)
{
    auto& key = w.name("n");
    EXPECT_EQ(ast.parameter(key).printAsValue(), "p_n");
    EXPECT_EQ(ast.parameterDeclaration(key, ast._(std.Number)).printAsValue(), "p_n: Number");
    EXPECT_EQ(ast.parameterDeclaration(key, ast.typeName("std::Number")).printAsValue(), "p_n: std::Number");
    EXPECT_EQ(ast.parameterInit(key, ast._(_1_)).printAsValue(), "n=1");
}

TEST_F(ValuePrinterTest, CallsUseSelfKeyAndPreserveArgumentsAcrossRepresentations)
{
    auto& reversed = ast.call(ast._("add"))(id.value, ast._(_1_))(id.self, ast._(items));
    auto& normal   = ast.call(ast._(items), "add")(id.value, ast._(_1_));
    const char* expected = "items.add(value=1)";
    EXPECT_EQ(reversed.printAsValue(), expected);
    EXPECT_EQ(compile(reversed).printAsValue(), expected);
    EXPECT_EQ(compiler.compileAsPrompt(reversed).printAsValue(), expected);
    auto& prompt = compiler.compileAsPrompt(normal);
    EXPECT_EQ(prompt.printAsValue(), expected);
    prompt[id.parameters].erase(id.value);
    EXPECT_EQ(prompt.printAsValue(), "items.add()");
    EXPECT_EQ(compiler.compileAsDescription(reversed, scope.getItem<Ast::Function>("run")).printAsValue(), expected);
    auto& wrapped = op.call(op.const_(items), op.const_("add"))(id.value, op.const_(_1_));
    EXPECT_EQ(wrapped.printAsValue(), expected);
}

TEST_F(ValuePrinterTest, FunctionSignatureAndParameterReferencesArePrintedOnce)
{
    scope.add<Ast::Function>("echo")
        .parameters(ast.parameterDeclaration("n", ast._(std.Number)))
        .returnType(ast._(std.Number))
        .instructions(ast.return_(ast.parameter(w.name("n"))));
    compiler.compile(library);
    auto& fn = library.getFunction("sample::echo");
    EXPECT_EQ(fn.printAsValue(), "fn echo(p_n: Number) -> Number\n{\n    return p_n;\n}");
    Object direct(w, std.op.Call);
    direct.set(id.method, fn);
    EXPECT_EQ(direct.printAsValue(), "echo()");
}

TEST_F(ValuePrinterTest, ActivateReadsInputAndBlockDoesNotRequireSourceAst)
{
    Object step(w, std.op.Activate);
    step.set(id.input, op.const_(_1_));
    EXPECT_EQ(step.printAsValue(), "activate (1)");
    Object block(w, std.op.Block);
    EXPECT_EQ(block.printAsValue(), "{}");
    block.set(id.input, step);
    EXPECT_EQ(block.printAsValue(), "{\n    1;\n}");
    step.set(id.next, step);
    EXPECT_NE(block.printAsValue().find("<cycle>"), std::string::npos);
}

TEST_F(ValuePrinterTest, ExecutableLoopUsesItsIteratorDeclaration)
{
    auto& branch = ast.if_(ast.same(*ast.var_("x"), ast._(_1_))).then_(ast.continue_()).else_(ast.break_());
    auto& loop = ast.for_("x").in(ast._(items))(branch);
    auto& code = compile(loop);
    EXPECT_EQ(code.printAsValue(), loop.printAsValue());
    const auto text = library.getFunction("sample::run").printAsValue();
    EXPECT_TRUE(text.starts_with("fn run()\n{\n    for var_x in items {")) << text;
    EXPECT_NE(text.find("continue;"), std::string::npos) << text;
    EXPECT_NE(text.find("break;"), std::string::npos) << text;
}

TEST_F(ValuePrinterTest, StatusWritesUseIdentityInsteadOfLabels)
{
    Object block(w, std.op.Block);
    Object write(w, std.op.Set, "__continue__");
    write.set(id.cell, op.const_(block));
    write.set(id.key, op.const_(id.status));
    write.set(id.value, op.const_(id.break_));
    EXPECT_EQ(write.printAsValue(), "break");
    write.set(id.value, op.const_(id.continue_));
    write.label("");
    EXPECT_EQ(write.printAsValue(), "continue");
    write.set(id.key, op.const_(id.value));
    write.label("__break__");
    EXPECT_NE(write.printAsValue(), "break");
}

TEST_F(ValuePrinterTest, OrdinaryIteratorLocalDoesNotTurnABlockIntoALoop)
{
    auto& local = ast.var_("iterator");
    auto& body = ast.block(local = ast._(_1_), ast.return_(*local));
    auto& code = compile(body);
    EXPECT_EQ(code.printAsValue(), body.printAsValue());
    EXPECT_TRUE(code.printAsValue().starts_with("{\n    var_iterator.set("));
}

TEST_F(ValuePrinterTest, LongListsAndDeepExpressionsAreBounded)
{
    List values(w, std.Number);
    for (int i = 0; i < 300; ++i) values.add(_1_);
    EXPECT_TRUE(printer.print(values).ends_with(", ...]"));
    Ast::Base* expr = &ast.true_();
    for (int i = 0; i < 100; ++i) expr = &ast.not_(*expr);
    EXPECT_NE(printer.print(*expr).find("..."), std::string::npos);
    EXPECT_EQ(printer.print(_1_), "1");
}

TEST_F(ValuePrinterTest, NativeAndCompiledMapsPrintTheirPairsInOrder)
{
    auto& mapType = getStruct(w.templateId("std::Map", id.keyType, std.Number, id.valueType, test.Color));
    Object compiled(w, mapType, w.name("constructor"));
    Map native(w, std.Number, test.Color);
    compiled.method(w.name("add"), { id.key, _2_ }, { id.value, id.green });
    compiled.method(w.name("add"), { id.key, _1_ }, { id.value, id.red });
    native.add(_2_, id.green);
    native.add(_1_, id.red);
    const auto expected = "{2: " + id.green.label() + ", 1: " + id.red.label() + "}";
    EXPECT_TRUE(native.printAsValue().ends_with(expected)) << native.printAsValue();
    EXPECT_TRUE(compiled.printAsValue().ends_with(expected)) << compiled.printAsValue();
}

TEST_F(ValuePrinterTest, HybridShapeFieldPrintsNestedTrieWithoutCompiledSpecialization)
{
    // EdgeDetector constructs the internal edge map with an AST value type.
    cells::arc::ShapeField field(w, 4, 3);
    cells::arc::Vector offset(w, w.pools.numbers.get(1), w.pools.numbers.get(2));
    List line(w, arc.Direction);
    line.add(arc.Direction.right);
    TrieMap edges(w, arc.Vector, ast.tt_("std::List", "valueType", "Direction"));
    cells::arc::Shape shape(w, arc.Color.red, line, edges);
    field.addShape(offset, shape);
    const auto text = field.printAsValue();
    EXPECT_NE(text.find(".width: 4"), std::string::npos) << text;
    EXPECT_NE(text.find(arc.Direction.right.label()), std::string::npos) << text;
    EXPECT_NE(text.find(".internalEdges: TrieMap{}"), std::string::npos) << text;
}

TEST_F(ValuePrinterTest, InfixPrecedenceAndGroupingPreserveTheExpressionTree)
{
    auto& sum = ast.add(ast._(_1_), ast._(_2_));
    auto& mul = ast.multiply(sum, ast._(_3_));
    EXPECT_EQ(mul.printAsValue(), "(1 + 2) * 3");
    EXPECT_EQ(compile(mul).printAsValue(), "(1 + 2) * 3");
    auto& diff = ast.subtract(ast._(_3_), ast.subtract(ast._(_2_), ast._(_1_)));
    EXPECT_EQ(compiler.compileAsPrompt(diff).printAsValue(), "3 - (2 - 1)");
    EXPECT_EQ(ast.divide(ast._(_4_), ast.multiply(ast._(_1_), ast._(_2_))).printAsValue(), "4 / (1 * 2)");
    EXPECT_EQ(ast.add(ast._(_1_), ast.multiply(ast._(_2_), ast._(_3_))).printAsValue(), "1 + 2 * 3");
    EXPECT_EQ(ast.and_(ast.or_(ast.true_(), ast.false_()), ast.true_()).printAsValue(), "(true or false) and true");
    EXPECT_EQ(ast.equal(sum, sum).printAsValue(), "1 + 2 == 1 + 2");
}

TEST_F(ValuePrinterTest, FallbackReadsPresentValuesAndStopsOnAncestorCycles)
{
    Index child(w, "child"), parent(w, "parent");
    child.insert(w.name("item"), _2_);
    parent.insert(w.name("left"), child);
    parent.insert(w.name("right"), child);
    child.insert(w.name("back"), parent);
    auto text = parent.printAsValue();
    auto first = text.find(".item: 2");
    ASSERT_NE(first, std::string::npos) << text;
    EXPECT_NE(text.find(".item: 2", first + 1), std::string::npos) << text;
    EXPECT_NE(text.find("<cycle>"), std::string::npos) << text;

    Object symbol(w, std.LocalSymbol);
    symbol.set(id.name, w.name("onlyName"));
    auto local = symbol.printAsValue();
    EXPECT_NE(local.find(".name: onlyName"), std::string::npos) << local;
    EXPECT_EQ(local.find(".scope"), std::string::npos) << local;
}

} // namespace
} // namespace infocell::cells::test
