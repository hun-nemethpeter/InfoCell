#include "CellTestBase.h"
#include "cells/OpActivator.h"

#include <stdexcept>
#include <vector>

namespace infocell::cells::test {
namespace {

class CompilerRegressionTest : public CellTest
{
protected:
    Ast::Scope root{ w, "root" };
    Ast::Scope& scope = root.add<Ast::Scope>("sample");
    Library library{ w, root, "sample" };
    Compiler compiler{ w };

    void declareBox()
    {
        auto& box = scope.add<Ast::StructT>("Box");
        box.templateParams(ast.parameterDeclaration("T", ast._(std.Struct)));
        box.addMember(ast.member("item", ast.templateParam(w.name("T"))));
    }

    void declareUseOfBox()
    {
        scope.add<Ast::Function>("use")
            .parameters(ast.parameterDeclaration("arg", ast.templatedType("Box", "T", ast._(std.Number))))
            .instructions(ast.return_());
    }

    Object makeList()
    {
        return Object(w, getStruct(w.templateId("std::List", id.valueType, std.Cell)), w.name("constructor"));
    }

    void runLoop(Ast::For& loop)
    {
        scope.add<Ast::Function>("run").instructions(loop);
        compiler.compile(library);
        auto& fn = library.getFunction("sample::run");
        fn.createSelfStack();
        OpActivator runner(fn);
        constexpr int maxSteps = 20000;
        for (int step = 0; step < maxSteps && !runner.finished(); ++step) {
            runner.step();
        }
        EXPECT_TRUE(runner.finished()) << "Loop exceeded " << maxSteps << " interpreter steps";
        Object::clearStack(fn);
    }
};

TEST_F(CompilerRegressionTest, StandalonePromptResolvesQualifiedType)
{
    auto& source = ast.typeName("std::Number");
    auto& prompt = compiler.compileAsPrompt(source);
    EXPECT_EQ(&prompt.__type__(), &std.op.ConstVar);
    EXPECT_EQ(&prompt[id.state], &std.op.State.ready);
    EXPECT_EQ(&prompt[id.value], &std.Number);
    EXPECT_EQ(&prompt[id.type], &std.Number.__type__());
    EXPECT_EQ(&prompt[id.ast][id.type], &prompt[id.type]);
    EXPECT_FALSE(source.has(id.value));
    EXPECT_FALSE(source.has(id.type));
}

TEST_F(CompilerRegressionTest, PromptUsesExplicitLibraryOnlyForThisCall)
{
    scope.add<Ast::Struct>("Record");
    {
        Compiler builder(w);
        builder.compile(library);
    }
    auto& record = library.getStruct("sample::Record");
    auto& name   = ast.typeName("sample::Record");
    auto& result = compiler.compileAsPrompt(ast.block(ast.equal(name, ast._(record))), library);
    EXPECT_EQ(&result[id.lhs][id.value], &record);
    EXPECT_EQ(&result[id.lhs][id.type], &record.__type__());
    EXPECT_EQ(&result[id.lhs][id.value], &result[id.rhs][id.value]);
    EXPECT_THROW(compiler.compileAsPrompt(name), std::invalid_argument);
    EXPECT_EQ(&compiler.compileAsPrompt(ast.typeName("std::Number"))[id.value], &std.Number);
}

TEST_F(CompilerRegressionTest, UncompiledPromptTypeDoesNotCreateAPlaceholder)
{
    scope.add<Ast::Struct>("Pending");
    auto& name = ast.typeName("sample::Pending");
    EXPECT_THROW(compiler.compileAsPrompt(name, library), std::invalid_argument);
    EXPECT_TRUE(library.structs().empty());
    compiler.compile(library);
    EXPECT_EQ(&compiler.compileAsPrompt(name, library)[id.value], &library.getStruct("sample::Pending"));
}

TEST_F(CompilerRegressionTest, ForwardReferencesSurviveCompilerDestruction)
{
    auto& holder = scope.add<Ast::Struct>("Holder");
    holder.addMember(ast.member("record", ast.typeName("Record")));
    holder.addMember(ast.member("kind", ast.typeName("RecordKind")));
    scope.add<Ast::Struct>("Record");
    scope.add<Ast::Enum>("RecordKind").values(ast.enumValue("first"));
    {
        Compiler builder(w);
        builder.compile(library);
    }

    auto& members = static_cast<Map&>(library.getStruct("sample::Holder")[id.members]);
    auto& record  = library.getStruct("sample::Record");
    auto& kind    = library.getStruct("sample::RecordKind");
    EXPECT_EQ(&members.getValue(w.name("record"))[id.type], &record);
    EXPECT_EQ(&members.getValue(w.name("kind"))[id.type], &kind);
    EXPECT_FALSE(record.has(id.incomplete));
    EXPECT_FALSE(kind.has(id.incomplete));
    EXPECT_EQ(&compiler.compileAsPrompt(ast.typeName("sample::RecordKind"), library)[id.value], &kind);
}

TEST_F(CompilerRegressionTest, NestedForLoopsVisitEveryPair)
{
    auto outer  = makeList();
    auto inner  = makeList();
    auto visits = makeList();
    outer.method(w.name("add"), { id.value, _1_ });
    outer.method(w.name("add"), { id.value, _2_ });
    inner.method(w.name("add"), { id.value, _3_ });
    inner.method(w.name("add"), { id.value, _4_ });

    auto& record = ast.block(
        ast.call(ast._(visits), "add")(id.value, *ast.var_("x")),
        ast.call(ast._(visits), "add")(id.value, *ast.var_("y")));
    auto& innerLoop = ast.for_("y").in(ast._(inner))(record);
    runLoop(ast.for_("x").in(ast._(outer))(innerLoop));

    std::vector<CellI*> actual;
    for (auto& value : visits) {
        actual.push_back(&value);
    }
    const std::vector<CellI*> expected{ &_1_, &_3_, &_1_, &_4_, &_2_, &_3_, &_2_, &_4_ };
    EXPECT_EQ(actual, expected);
}

TEST_F(CompilerRegressionTest, ContinueAdvancesToNextElement)
{
    auto input  = makeList();
    auto visits = makeList();
    Index processed(w);
    input.method(w.name("add"), { id.value, _1_ });
    input.method(w.name("add"), { id.value, _2_ });

    // Skip only the first visit. A stalled iterator then repeats the first
    // element once instead of spinning indefinitely.
    auto& body = ast.block(
        ast.call(ast._(visits), "add")(id.value, *ast.var_("x")),
        ast.if_(ast.same(ast.get(ast._(visits), ast._(id.size)), ast._(_1_))).then_(ast.continue_()),
        ast.set(ast._(processed), *ast.var_("x"), ast._(true_)));
    runLoop(ast.for_("x").in(ast._(input))(body));

    EXPECT_EQ(&visits[id.size], &_2_);
    EXPECT_FALSE(processed.has(_1_));
    EXPECT_TRUE(processed.has(_2_));
}

TEST_F(CompilerRegressionTest, TemplateOnlyScopeCompilesSpecialization)
{
    declareBox();
    declareUseOfBox();
    compiler.compile(library);

    auto& type = library.getFunction("sample::use")[id.parameters][w.name("arg")][id.type];
    auto& key  = w.templateId("sample::Box", w.name("T"), std.Number);
    EXPECT_FALSE(type.has(id.incomplete));
    ASSERT_TRUE(library.structs().hasKey(key));
    EXPECT_EQ(&library.getStruct(key), &type);
    ASSERT_TRUE(type.has(id.members));
    auto& members = static_cast<Map&>(type[id.members]);
    ASSERT_TRUE(members.hasKey(w.name("item")));
    EXPECT_EQ(&members.getValue(w.name("item"))[id.type], &std.Number);
}

TEST_F(CompilerRegressionTest, TemplateOnlyScopeCompilesMethodAndDescription)
{
    declareBox();
    scope.getItem<Ast::StructT>("Box").addMethod("check")
        .descriptionBegin()
            .consequences(ast.equal(ast._(_1_), ast._(_1_)))
        .descriptionEnd()
        .instructions(ast.return_());
    declareUseOfBox();
    {
        Compiler builder(w);
        builder.compile(library);
    }

    ASSERT_FALSE(scope.has(id.structs));
    auto& box = library.getStruct(w.templateId("sample::Box", w.name("T"), std.Number));
    ASSERT_TRUE(box.has(id.methods));
    auto& method = static_cast<Map&>(box[id.methods]).getValue(w.name("check"));
    ASSERT_TRUE(method.has(id.op));
    ASSERT_TRUE(method.has(id.description));
    auto& effect = method[id.description][id.consequences][id.first][id.value];
    EXPECT_EQ(&effect.__type__(), &std.op.Equal);
    EXPECT_EQ(&effect[id.lhs][id.value], &_1_);
    EXPECT_EQ(&library.toolFinder()[id.tools][id.first][id.value], &method);
}

TEST_F(CompilerRegressionTest, PromptDoesNotReinstantiateCompiledTemplates)
{
    // Ensure the specialization is complete before testing compiler reuse.
    scope.add<Ast::Struct>("Sibling");
    declareBox();
    declareUseOfBox();
    compiler.compile(library);
    auto& key = w.templateId("sample::Box", w.name("T"), std.Number);
    auto& box = library.getStruct(key);
    ASSERT_FALSE(box.has(id.incomplete));

    try {
        auto& prompt = compiler.compileAsPrompt(ast._(_1_));
        ASSERT_TRUE(prompt.has(id.value));
        EXPECT_EQ(&prompt[id.value], &_1_);
    } catch (const char* message) {
        FAIL() << "Compiling a constant prompt after Box<Number> failed with " << message;
    }
    EXPECT_EQ(&library.getStruct(key), &box);
}

TEST_F(CompilerRegressionTest, NestedSpecializationStaysInRequestingScope)
{
    scope.add<Ast::Struct>("Sibling");
    declareBox();
    auto& wrapper = scope.add<Ast::StructT>("Wrapper");
    wrapper.templateParams(ast.parameterDeclaration("T", ast._(std.Struct)));
    wrapper.addMember(ast.member("box", ast.templatedType("Box", "T", ast.templateParam(w.name("T")))));
    scope.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("arg", ast.templatedType("Wrapper", "T", ast._(std.Number))))
        .instructions(ast.return_());
    auto& other = root.add<Ast::Scope>("other");
    compiler.compile(library);

    auto& key = w.templateId("Box", w.name("T"), std.Number);
    EXPECT_TRUE(static_cast<Ast::Scope&>(scope[id.resolvedScope]).hasItem<Ast::Struct>(key));
    EXPECT_FALSE(static_cast<Ast::Scope&>(other[id.resolvedScope]).hasItem<Ast::Struct>(key));
}

TEST_F(CompilerRegressionTest, ExistingVariableDoesNotHideNewFunction)
{
    scope.add<Ast::Var>("v");
    compiler.compile(library);
    auto& variable = library.getVariable("sample::v");

    scope.add<Ast::Function>("added")
        .returnType(ast._(std.Number))
        .instructions(ast.return_(ast._(_2_)));
    compiler.compile(library);

    EXPECT_EQ(&library.getVariable("sample::v"), &variable);
    ASSERT_TRUE(library.functions().hasKey(w.name("sample::added")));
    auto& added = library.getFunction("sample::added");
    added.createSelfStack();
    added();
    auto* result = added.has(id.value) ? &added[id.value] : nullptr;
    Object::clearStack(added);
    EXPECT_EQ(result, &_2_);
}

TEST_F(CompilerRegressionTest, ExistingVariablesKeepTheirValuesAndAllowNewVariables)
{
    scope.add<Ast::Var>("a");
    scope.add<Ast::Var>("b");
    compiler.compile(library);
    auto& a = library.getVariable("sample::a");
    auto& b = library.getVariable("sample::b");
    a.set(id.value, _1_);
    b.set(id.value, _2_);

    scope.add<Ast::Var>("c");
    compiler.compile(library);
    compiler.compile(library);

    EXPECT_EQ(library.variables().size(), 3);
    EXPECT_EQ(&library.getVariable("sample::a"), &a);
    EXPECT_EQ(&library.getVariable("sample::b"), &b);
    EXPECT_EQ(&a[id.value], &_1_);
    EXPECT_EQ(&b[id.value], &_2_);
    ASSERT_TRUE(library.variables().hasKey(w.name("sample::c")));
    EXPECT_EQ(&library.getVariable("sample::c").__type__(), &std.op.Var);
}

TEST_F(CompilerRegressionTest, ExistingVariableAllowsNewTypesAndChildScopes)
{
    scope.add<Ast::Var>("v");
    compiler.compile(library);
    auto& outer = library.getVariable("sample::v");

    scope.add<Ast::Struct>("Record").addMember(ast.member("item", ast._(std.Number)));
    scope.add<Ast::Enum>("Kind").values(ast.enumValue("first"));
    auto& child = scope.add<Ast::Scope>("child");
    child.add<Ast::Var>("v");
    child.add<Ast::Function>("read").instructions(ast.return_());
    compiler.compile(library);

    ASSERT_TRUE(library.structs().hasKey(w.name("sample::Record")));
    EXPECT_FALSE(library.getStruct("sample::Record").has(id.incomplete));
    ASSERT_TRUE(library.structs().hasKey(w.name("sample::Kind")));
    EXPECT_EQ(&library.getVariable("sample::Kind::first").__type__(), &library.getStruct("sample::Kind"));
    EXPECT_EQ(&library.getVariable("sample::v"), &outer);
    EXPECT_NE(&library.getVariable("sample::child::v"), &outer);
    EXPECT_TRUE(library.getFunction("sample::child::read").has(id.op));
}

TEST_F(CompilerRegressionTest, ExistingVariableAllowsNewFunctionsWithoutDuplicatingOldOnes)
{
    scope.add<Ast::Var>("v");
    scope.add<Ast::Function>("first")
        .parameters(ast.parameterDeclaration("n", ast._(std.Number)))
        .descriptionBegin()
            .consequences(ast.equal(ast.parameter(w.name("n")), ast._(_1_)))
        .descriptionEnd()
        .instructions(ast.return_());
    compiler.compile(library);
    auto& first       = library.getFunction("sample::first");
    auto& code        = first[id.op];
    auto& description = first[id.description];

    scope.add<Ast::Function>("second").instructions(ast.return_());
    Compiler next(w);
    next.compile(library);

    EXPECT_EQ(library.functions().size(), 2);
    EXPECT_EQ(&library.getFunction("sample::first"), &first);
    EXPECT_EQ(&first[id.op], &code);
    EXPECT_EQ(&first[id.description], &description);
    EXPECT_TRUE(library.functions().hasKey(w.name("sample::second")));
    auto& resolved = static_cast<Ast::Scope&>(scope[id.resolvedScope]);
    auto& original = resolved.getItem<Ast::Function>("first");
    ASSERT_TRUE(original.has(id.compiledType));
    EXPECT_EQ(&original[id.compiledType], &first);
}

TEST_F(CompilerRegressionTest, RejectsUnknownMethodOnTypedParameter)
{
    scope.add<Ast::Function>("bad")
        .parameters(ast.parameterDeclaration("x", ast._(std.Number)))
        .instructions(
            ast.call(ast.parameter(w.name("x")), "add")("other", ast._(_1_)),
            ast.call(ast.parameter(w.name("x")), "noSuchMethod"));

    // checkMethodCall reports the missing method before calling panic().
    // A failure on the valid call or an unrelated crash must not pass.
    EXPECT_DEATH(compiler.compile(library), "Method 'noSuchMethod' doesn't exist in type Number");
}

TEST_F(CompilerRegressionTest, MethodReceiverIsSelectedByKeyEvenOnTypesWithoutMethods)
{
    scope.add<Ast::Struct>("Empty");
    // Number has add(), but it is the argument, not the receiver.
    auto& call = ast.call(ast._("add"))("other", ast._(_1_))(id.self, ast.parameter(w.name("x")));
    scope.add<Ast::Function>("bad")
        .parameters(ast.parameterDeclaration("x", ast.typeName("Empty")))
        .instructions(call);

    EXPECT_DEATH(compiler.compile(library), "Method 'add' doesn't exist in type sample::Empty");
}

TEST_F(CompilerRegressionTest, RejectsUnknownMethodOnForwardDeclaredParameter)
{
    scope.add<Ast::Struct>("Caller").addMethod("run")
        .parameters(ast.parameterDeclaration("target", ast.typeName("Target")))
        .instructions(ast.parameter(w.name("target"))("missing"));
    scope.add<Ast::Struct>("Target").addMethod("known").instructions(ast.return_());

    EXPECT_DEATH(compiler.compile(library), "Method 'missing' doesn't exist in type .*Target");
}

TEST_F(CompilerRegressionTest, RejectsUnknownMethodOnTemplateInstance)
{
    declareBox();
    scope.getItem<Ast::StructT>("Box").addMethod("check").instructions(ast.return_());
    auto& box = ast.parameter(w.name("box"));
    scope.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("box", ast.templatedType("Box", "T", ast._(std.Number))))
        .instructions(box("check"), box("missing"));

    EXPECT_DEATH(compiler.compile(library), "Method 'missing' doesn't exist in type .*Box");
}

TEST_F(CompilerRegressionTest, RejectsUnknownMethodOnSelf)
{
    scope.add<Ast::Struct>("Caller").addMethod("run").instructions(ast.self()("missing"));
    EXPECT_DEATH(compiler.compile(library), "Method 'missing' doesn't exist in type sample::Caller");
}

TEST_F(CompilerRegressionTest, RejectsUnknownMethodOnTypedMember)
{
    auto& caller = scope.add<Ast::Struct>("Caller");
    caller.addMember(ast.member("n", ast._(std.Number)));
    caller.addMethod("run").instructions(ast.member(w.name("n"))("missing"));
    EXPECT_DEATH(compiler.compile(library), "Method 'missing' doesn't exist in type Number");
}

TEST_F(CompilerRegressionTest, MethodCallsAllowForwardReferencesAndDynamicReceivers)
{
    auto& caller = scope.add<Ast::Struct>("Caller");
    auto addCaller = [&](const char* name, Ast::Base& type) {
        caller.addMethod(name)
            .parameters(ast.parameterDeclaration("target", type))
            .returnType(ast._(std.Number))
            .instructions(ast.return_(ast.call(ast._("echo"))("n", ast._(_2_))(id.self, ast.parameter(w.name("target")))));
    };
    addCaller("typed", ast.typeName("Target"));
    addCaller("dynamic", ast._(std.Cell));
    scope.add<Ast::Struct>("Target").addMethod("echo")
        .parameters(ast.parameterDeclaration("n", ast._(std.Number)))
        .returnType(ast._(std.Number))
        .instructions(ast.return_(ast.parameter(w.name("n"))));
    compiler.compile(library);

    Object instance(w, library.getStruct("sample::Caller"));
    Object target(w, library.getStruct("sample::Target"));
    EXPECT_EQ(&instance.method(w.name("typed"), { "target", target }), &_2_);
    EXPECT_EQ(&instance.method(w.name("dynamic"), { "target", target }), &_2_);
}

TEST_F(CompilerRegressionTest, OnlyNamedMethodCallsRequireSelf)
{
    scope.add<Ast::Function>("answer").returnType(ast._(std.Number)).instructions(ast.return_(ast._(_2_)));
    compiler.compile(library);
    auto& answer = library.getFunction("sample::answer");
    scope.add<Ast::Function>("run").instructions(ast.call(ast._(answer)));
    compiler.compile(library);
    auto& call = library.getFunction("sample::run")[id.op];
    ASSERT_EQ(&call.__type__(), &std.op.Call);
    EXPECT_EQ(&call[id.method][id.value], &answer);
    EXPECT_FALSE(call.has(id.parameters));

    scope.add<Ast::Function>("bad").instructions(ast.call(ast._("add"))("other", ast._(_1_)));
    EXPECT_THROW(compiler.compile(library), std::invalid_argument);
}

TEST_F(CompilerRegressionTest, MethodReceiverIsSelectedByKeyInDescriptionsAndPrompts)
{
    auto items = makeList();
    auto& call = ast.call(ast._("add"))(id.value, ast._(_1_))(id.self, ast._(items));
    auto& fn   = scope.add<Ast::Function>("use");
    compiler.compile(library);

    auto check = [&](CellI& op) {
        ASSERT_EQ(&op.__type__(), &std.op.Call);
        EXPECT_EQ(&op[id.parameters][id.self][id.value], &items);
        EXPECT_EQ(&op[id.parameters][id.value][id.value], &_1_);
        auto& method = static_cast<Map&>(items.__type__()[id.methods]).getValue(w.name("add"));
        EXPECT_EQ(&op[id.parameters].__type__(), &method[id.parametersType]);
    };
    check(compiler.compileAsDescription(call, fn));
    check(compiler.compileAsPrompt(call));
}

// Inspect the intermediate AST and isolate the lifetime of the compiler's tables.
class CompilerProbe : public Compiler
{
public:
    using Compiler::Compiler;
    using Compiler::instantiateAst;
    using Compiler::instantiateTemplateParamType;
    using Compiler::resolveTypesInScope;

    bool hasPendingTypes() const
    {
        return !m_unknownInstances.empty() || !m_unknownStructs.empty() || !m_structReferences.empty();
    }

    bool usesLibrary(Library& expected) const
    {
        return m_libraryPtr == &expected && m_toolFinderPtr == &expected.toolFinder()
            && m_scope == &expected.scope() && m_resolvedScope == &expected[id.resolvedScope];
    }

    void populateTables(Ast::Scope& scope, Ast::KVPair& entry)
    {
        m_scope         = &scope;
        m_resolvedScope = &scope;
        auto& key       = entry[id.key][id.name];
        m_earlyStructs.add(key, entry);
        m_earlyEnumValues.add(key, w.true_);
        registerEarlyStructs();
        m_structs.add(key, entry[id.value]);
        instantiateTemplateInstances();
        getOrCreateStructReference(key, m_unknownInstances, [&](CellI&) -> CellI& { return entry[id.value]; });
    }
};

TEST_F(CompilerRegressionTest, CompletedInstancesAreReusedAcrossCompilationPasses)
{
    declareBox();
    declareUseOfBox();
    scope.add<Ast::Function>("again")
        .parameters(ast.parameterDeclaration("arg", ast.templatedType("Box", "T", ast._(std.Number))))
        .instructions(ast.return_());
    CompilerProbe probe(w);
    probe.compile(library);
    EXPECT_FALSE(probe.hasPendingTypes());
    auto& key     = w.templateId("sample::Box", w.name("T"), std.Number);
    auto& box     = library.getStruct(key);
    auto& members = box[id.members];
    EXPECT_EQ(&library.getFunction("sample::use")[id.parameters][w.name("arg")][id.type], &box);
    EXPECT_EQ(&library.getFunction("sample::again")[id.parameters][w.name("arg")][id.type], &box);
    EXPECT_EQ(library.structs().size(), 1);

    auto& function = scope.getItem<Ast::Function>("use");
    EXPECT_EQ(&probe.compileAsDescription(ast._(_2_), function)[id.value], &_2_);
    EXPECT_EQ(&probe.compileAsPrompt(ast._(_1_))[id.value], &_1_);
    scope.add<Ast::Function>("more")
        .parameters(ast.parameterDeclaration("arg", ast.templatedType("Box", "T", ast._(std.Cell))))
        .instructions(ast.return_());
    probe.compile(library);

    EXPECT_FALSE(probe.hasPendingTypes());
    EXPECT_EQ(&library.getStruct(key), &box);
    EXPECT_EQ(&box[id.members], &members);
    EXPECT_EQ(library.structs().size(), 2);
    auto& other = library.getStruct(w.templateId("sample::Box", w.name("T"), std.Cell));
    EXPECT_NE(&other, &box);
    EXPECT_EQ(&static_cast<Map&>(other[id.members]).getValue(w.name("item"))[id.type], &std.Cell);
}

TEST_F(CompilerRegressionTest, LinkedTemplateDependenciesStayWithTheRequester)
{
    auto& other = root.add<Ast::Scope>("other");
    library.include(w.stdLib());
    auto& original = w.stdLib().scope().getItem<Ast::Scope>("std")[id.resolvedScope];
    scope.add<Ast::Struct>("Record");
    scope.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("records", ast.templatedType("std::List", "valueType", ast.typeName("Record"))))
        .instructions(ast.return_());
    compiler.compile(library);

    auto& record = library.getStruct("sample::Record");
    auto& local  = static_cast<Ast::Scope&>(scope[id.resolvedScope]);
    auto& sibling = static_cast<Ast::Scope&>(other[id.resolvedScope]);
    for (auto* name : { "List", "ListNode" }) {
        auto& key = w.templateId(name, id.valueType, record);
        EXPECT_TRUE(local.hasItem<Ast::Struct>(key));
        EXPECT_FALSE(sibling.hasItem<Ast::Struct>(key));
        EXPECT_FALSE(static_cast<Ast::Scope&>(original).hasItem<Ast::Struct>(key));
        EXPECT_FALSE(w.stdLib().structs().hasKey(w.templateId(std::string("std::") + name, id.valueType, record)));
    }
    EXPECT_FALSE(root.getItem<Ast::Scope>("std").has(id.resolvedScope));
    EXPECT_EQ(&w.stdLib().scope().getItem<Ast::Scope>("std")[id.resolvedScope], &original);
    auto& node = library.getStruct(w.templateId("std::ListNode", id.valueType, record));
    auto& members = static_cast<Map&>(node[id.members]);
    EXPECT_EQ(&members.getValue(id.next)[id.type], &node);
    EXPECT_EQ(&members.getValue(id.previous)[id.type], &node);
    EXPECT_EQ(&members.getValue(id.value)[id.type], &record);
}

TEST_F(CompilerRegressionTest, RecursiveResolutionRestoresBothScopes)
{
    CompilerProbe probe(w);
    probe.compile(library);
    Ast::Scope nested(w, "nested");
    nested.add<Ast::Scope>("first").add<Ast::Scope>("child");
    nested.add<Ast::Scope>("last");
    probe.resolveTypesInScope(nested);
    EXPECT_TRUE(probe.usesLibrary(library));
}

TEST_F(CompilerRegressionTest, FailedInstantiationDoesNotPoisonTheNextCompilation)
{
    CompilerProbe probe(w);
    probe.compile(library);
    Ast::Scope secondRoot(w, "secondRoot");
    auto& second = secondRoot.add<Ast::Scope>("second");
    Library next(w, secondRoot, "next");
    auto& outer = second.add<Ast::StructT>("Outer");
    outer.templateParams(ast.parameterDeclaration("T", ast._(std.Struct)));
    outer.addMember(ast.member("item", ast.templatedType("Inner", "T", ast.templateParam(w.name("T")))));
    second.add<Ast::Function>("use")
        .parameters(ast.parameterDeclaration("arg", ast.templatedType("Outer", "T", ast._(std.Number))))
        .instructions(ast.return_());

    EXPECT_THROW(probe.compile(next), std::string);
    EXPECT_TRUE(probe.usesLibrary(library));
    EXPECT_FALSE(probe.hasPendingTypes());
    EXPECT_EQ(&probe.compileAsPrompt(ast._(_1_))[id.value], &_1_);

    auto& inner = second.add<Ast::StructT>("Inner");
    inner.templateParams(ast.parameterDeclaration("T", ast._(std.Struct)));
    inner.addMember(ast.member("number", ast.templateParam(w.name("T"))));
    probe.compile(next);
    EXPECT_TRUE(probe.usesLibrary(next));
    EXPECT_FALSE(probe.hasPendingTypes());
    auto& outerType = next.getStruct(w.templateId("second::Outer", w.name("T"), std.Number));
    auto& innerType = next.getStruct(w.templateId("second::Inner", w.name("T"), std.Number));
    EXPECT_EQ(&static_cast<Map&>(outerType[id.members]).getValue(w.name("item"))[id.type], &innerType);
}

TEST_F(CompilerRegressionTest, InstantiationPreservesTypeName)
{
    CompilerProbe probe(w);
    Map arguments(w, std.Cell, std.Cell);
    auto& name = ast.typeName("std::Number");
    try {
        auto& copy = probe.instantiateAst(name, std.Cell, arguments);
        EXPECT_NE(&copy, &name);
        ASSERT_TRUE(copy.has(id.name));
        EXPECT_EQ(&copy[id.name], &w.name("Number"));
        ASSERT_TRUE(copy.has(id.scopes));
        EXPECT_EQ(&copy[id.scopes][id.first][id.value], &w.name("std"));
    } catch (const char* message) {
        FAIL() << "Copying the type name std::Number failed with " << message;
    }
}

TEST_F(CompilerRegressionTest, SubstitutionPreservesTemplateNamespace)
{
    CompilerProbe probe(w);
    Map arguments(w, std.Cell, std.Cell);
    arguments.add(w.name("T"), ast._(std.Number));
    auto& type = ast.templatedType("std::List", "valueType", ast.templateParam(w.name("T")));
    auto& copy = probe.instantiateTemplateParamType(type, std.Cell, arguments);

    EXPECT_NE(&copy, &type);
    EXPECT_NE(&copy[id.parameters], &type[id.parameters]);
    EXPECT_EQ(&type[id.parameters][id.first][id.value][id.type].__type__(), &std.ast.TemplateParam);
    EXPECT_EQ(&copy[id.id], &w.name("List"));
    EXPECT_EQ(&copy[id.parameters][id.first][id.value][id.type][id.value], &std.Number);
    ASSERT_TRUE(copy.has(id.scopes));
    EXPECT_EQ(&copy[id.scopes][id.first][id.value], &w.name("std"));
}

TEST_F(CompilerRegressionTest, SubstitutionPreservesNestedAndUnqualifiedNames)
{
    CompilerProbe probe(w);
    Map arguments(w, std.Cell, std.Cell);
    arguments.add(w.name("T"), ast._(std.Number));
    auto& plain = ast.typeName("Record");
    auto& copy  = probe.instantiateAst(plain, std.Cell, arguments);
    EXPECT_EQ(&copy[id.name], &plain[id.name]);
    EXPECT_FALSE(copy.has(id.scopes));

    auto& nested = ast.templatedType("lib::model::Entry", "value", ast.templateParam(w.name("T")));
    auto& outer  = ast.templatedType("Box", "item", nested);
    auto& result = probe.instantiateTemplateParamType(outer, std.Cell, arguments);
    EXPECT_FALSE(result.has(id.scopes));
    auto& item = result[id.parameters][id.first][id.value][id.type];
    EXPECT_EQ(&item[id.id], &nested[id.id]);
    EXPECT_EQ(&item[id.scopes][id.first][id.value], &w.name("lib"));
    EXPECT_EQ(&item[id.scopes][id.last][id.value], &w.name("model"));
    EXPECT_EQ(&item[id.parameters][id.first][id.value][id.type][id.value], &std.Number);
}

TEST_F(CompilerRegressionTest, DestroyingEmptyCompilerReleasesWorkingTables)
{
    {
        Compiler warmup(w);
    }
    const int before = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 100; ++i) {
        Compiler temporary(w);
    }
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
}

TEST_F(CompilerRegressionTest, PopulatedTablesReleaseOnlyBookkeepingOnUnwind)
{
    auto& entry = ast.kvPair(ast.typeName("Record"), std.Number);
    auto build = [&](bool fail) {
        CompilerProbe temporary(w);
        temporary.populateTables(scope, entry);
        if (fail) throw std::runtime_error("stop compilation");
    };
    build(false);
    const int before = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) {
        build(false);
        EXPECT_THROW(build(true), std::runtime_error);
    }
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
    EXPECT_EQ(&entry[id.value], &std.Number);
    EXPECT_EQ(&entry[id.key][id.name], &w.name("Record"));
}

} // namespace
} // namespace infocell::cells::test
