#include "CellTestBase.h"

namespace infocell::cells::test {
namespace {

class LinkedScopeTest : public CellTest
{
protected:
    Ast::Scope root{ w, "root" };
    Ast::Scope& local = root.add<Ast::Scope>("app");
    Library app{ w, root, "app" };
    Compiler compiler{ w };
};

TEST_F(LinkedScopeTest, StdSymbolsStayVisibleWithoutRecompilingTheirScope)
{
    auto& source = w.stdLib().scope().getItem<Ast::Scope>("std");
    auto& previous = source[id.resolvedScope];
    auto& listKey = w.templateId("std::List", id.valueType, std.Cell);
    auto& list = w.stdLib().getStruct(listKey);
    auto& add = static_cast<Map&>(std.Number[id.methods]).getValue(w.name("add"));
    auto& addAst = add[id.ast];

    app.include(w.stdLib());
    auto& link = root.getItem<Ast::Scope>("std");
    ASSERT_EQ(link.getLinkedScope(), &source);
    const int typeCount = app.structs().size();
    local.add<Ast::Function>("use")
        .parameters(
            ast.parameterDeclaration("n", ast.typeName("std::Number")),
            ast.parameterDeclaration("xs", ast.templatedType("std::List", "valueType", ast._(std.Cell))))
        .instructions(ast.return_());
    compiler.compile(app);

    auto& resolved = static_cast<Ast::Scope&>(app[id.resolvedScope]);
    EXPECT_TRUE(resolved.hasItem<Ast::Scope>(w.name("app")));
    EXPECT_FALSE(resolved.hasItem<Ast::Scope>(w.name("std")));
    EXPECT_FALSE(link.has(id.resolvedScope));
    EXPECT_EQ(&source[id.resolvedScope], &previous);
    EXPECT_EQ(app.structs().size(), typeCount);
    auto& parameters = app.getFunction("app::use")[id.parameters];
    EXPECT_EQ(&parameters[w.name("n")][id.type], &std.Number);
    EXPECT_EQ(&parameters[w.name("xs")][id.type], &list);
    EXPECT_EQ(&app.getStruct(listKey), &list);
    EXPECT_EQ(&static_cast<Map&>(app.getStruct("std::Number")[id.methods]).getValue(w.name("add")), &add);
    EXPECT_EQ(&add[id.ast], &addAst);
    EXPECT_EQ(&compiler.compileAsPrompt(ast.typeName("std::op::Get"), app)[id.value], &std.op.Get);
}

TEST_F(LinkedScopeTest, LinkedFunctionKeepsItsCodeAndDescription)
{
    Ast::Scope sourceRoot(w, "sourceRoot");
    auto& api = sourceRoot.add<Ast::Scope>("api");
    Library source(w, sourceRoot, "source");
    api.add<Ast::Function>("check")
        .parameters(ast.parameterDeclaration("n", ast._(std.Number)))
        .descriptionBegin()
            .consequences(ast.equal(ast.parameter(w.name("n")), ast._(_1_)))
        .descriptionEnd()
        .instructions(ast.return_());
    Compiler builder(w);
    builder.compile(source);
    auto& fn = source.getFunction("api::check");
    auto& code = fn[id.op];
    auto& description = fn[id.description];
    auto& previous = api[id.resolvedScope];

    app.include(source);
    local.add<Ast::Function>("run").instructions(ast.return_());
    compiler.compile(app);

    auto& imported = app.getFunction("api::check");
    EXPECT_EQ(&imported, &fn);
    EXPECT_EQ(&imported[id.op], &code);
    EXPECT_EQ(&imported[id.description], &description);
    EXPECT_EQ(&api[id.resolvedScope], &previous);
    EXPECT_FALSE(root.getItem<Ast::Scope>("api").has(id.resolvedScope));
    EXPECT_FALSE(static_cast<Ast::Scope&>(app[id.resolvedScope]).hasItem<Ast::Scope>(w.name("api")));
    EXPECT_EQ(app.functions().size(), 2);
    EXPECT_TRUE(app.getFunction("app::run").has(id.op));
    EXPECT_EQ(&app.toolFinder()[id.tools][id.size], &_0_);
    EXPECT_EQ(&source.toolFinder()[id.tools][id.size], &_1_);
}

TEST_F(LinkedScopeTest, NewSpecializationOfImportedTemplateBelongsToConsumer)
{
    app.include(w.stdLib());
    auto& source = w.stdLib().scope().getItem<Ast::Scope>("std");
    auto& previous = source[id.resolvedScope];
    const int count = w.stdLib().structs().size();
    local.add<Ast::Struct>("Record");
    local.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("records", ast.templatedType("std::List", "valueType", ast.typeName("Record"))))
        .instructions(ast.return_());
    compiler.compile(app);

    auto& record = app.getStruct("app::Record");
    auto& full = w.templateId("std::List", id.valueType, record);
    auto& key = w.templateId("List", id.valueType, record);
    ASSERT_TRUE(app.structs().hasKey(full));
    auto& type = app.getStruct(full);
    EXPECT_EQ(&app.getFunction("app::use")[id.parameters][w.name("records")][id.type], &type);
    EXPECT_FALSE(type.has(id.incomplete));
    EXPECT_TRUE(static_cast<Ast::Scope&>(local[id.resolvedScope]).hasItem<Ast::Struct>(key));
    EXPECT_FALSE(static_cast<Ast::Scope&>(previous).hasItem<Ast::Struct>(key));
    EXPECT_FALSE(w.stdLib().structs().hasKey(full));
    EXPECT_EQ(w.stdLib().structs().size(), count);
    EXPECT_EQ(&source[id.resolvedScope], &previous);
}

TEST_F(LinkedScopeTest, ExplicitLinkCanBeTheOnlyChild)
{
    Ast::Scope loneRoot(w, "loneRoot");
    Library consumer(w, loneRoot, "consumer");
    auto& source = w.stdLib().scope().getItem<Ast::Scope>("std");
    auto& link   = source.createLink();
    loneRoot.add<Ast::Scope>(link);
    w.stdLib().mergeTo(consumer);

    compiler.compile(consumer);
    EXPECT_FALSE(consumer[id.resolvedScope].has(id.scopes));
    EXPECT_FALSE(link.has(id.resolvedScope));
    EXPECT_EQ(&compiler.compileAsPrompt(ast.typeName("std::Number"), consumer)[id.value], &std.Number);
}

} // namespace
} // namespace infocell::cells::test
