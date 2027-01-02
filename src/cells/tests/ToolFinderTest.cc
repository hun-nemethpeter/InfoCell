#include "cells/tests/CellTestBase.h"
#include "cells/ToolFinder.h"
#include "util/Panic.h"
#include <set>

#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_TRACE
#include "util/Log.h"

using namespace infocell;
using namespace infocell::cells;
using infocell::cells::test::CellTest;

static spdlog::logger* s_logger = nullptr;

namespace infocell {
class ToolFinderTest : public cells::test::CellTest,
                       public cells::ToolFinder
{
public:
    using ToolFinder::id;
    using ToolFinder::std;
    using ToolFinder::w;

    ToolFinderTest() :
        cells::ToolFinder(getWorld())
    {
    }

    void testPatternContinuation(std::vector<CellI*> items)
    {
        auto& toolFinder = w.stdLib().toolFinder();
        TrieMap origResults1(w, w.std.Cell, w.std.Cell);
        TrieMap origResults2(w, w.std.Cell, w.std.Cell);

        TrieMap* results1Ptr = &origResults1;
        TrieMap* results2Ptr = &origResults2;

        for (int i = 0; i < items.size() - 1; ++i) {
            CellI& conversionTools = toolFinder.findConversionTools(*items[i], *items[i + 1]);
            TrieMap& results1      = *results1Ptr;
            TrieMap& results2      = *results2Ptr;
            for (CellI& conversionToolKV : conversionTools) {
                CellI& serializedConversionTool = conversionToolKV[id.key];
                if (i == 0) {
                    results2.add(serializedConversionTool, conversionToolKV[id.value]);
                } else {
                    if (results1.hasKey(serializedConversionTool)) {
                        results2.add(serializedConversionTool, conversionToolKV[id.value]);
                    }
                }
            }
            results1.clear();
            results1Ptr = results2Ptr;
            results2Ptr = &results1;
        }
        if (origResults1.empty()) {
            std::cout << "Pattern: ";
            for (auto* cell : items) {
                std::cout << cell->label() << " ";
            }
            std::cout << " ... no result";
        }
        for (CellI& conversionToolKV : origResults1) {
            auto& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
//            printAs.value(conversionToolFn);
            conversionToolFn.createSelfStack({ "from", *items[items.size() - 1] });
            conversionToolFn();
            CellI& result = conversionToolFn[id.value];
            std::cout << "Pattern: ";
            for (auto* cell : items) {
                std::cout << cell->label() << " ";
            }
            std::cout << " ... ";
            std::cout << result.label() << " with tool ";
            for (auto& resultId : conversionToolKV[id.key]) {
                std::cout << resultId.label() << " ";
            }
            std::cout << std::endl;
        }
    }

    struct SetPairsHelper : public AstHelper
    {
        SetPairsHelper(World& w, Map& examplePairs, Map& testPairs) :
            AstHelper(w),
            m_examplePairs(examplePairs),
            m_testPairs(testPairs),
            m_localContext(w)
        {
            int i = 0;
            for (auto& pairKV : examplePairs) {
                CellI& from = pairKV[id.key];
                fillWithContainerValues(m_fromAsts, from);

                CellI& to = pairKV[id.value];
                fillWithContainerValues(m_toAsts, to);
            }
            for (auto& pairKV : testPairs) {
                // only the input is known in case of test pairs
                CellI& from = pairKV[id.key];
                fillWithContainerValues(m_fromAsts, from);
            }
            compile(m_fromAsts);
            compile(m_toAsts);
        }

        void fillWithContainerValues(std::vector<Base*>& asts, CellI& container)
        {
            auto& defaults = *new List(w, w.std.Cell);
            for (auto& itemKV : container) {
                auto& key = itemKV[id.key];
                defaults.add(w.ast._(key));
                asts.push_back(&equal(call(_(container), "contains")(id.value, _(key)), true_()));
            }
            Object& x = *new Object(w, std.Number, "X");
            asts.push_back(&w.ast.for_(w.ast.unknown_(x), defaults).in(_(container)));
        }

        void compile(std::vector<Base*>& asts)
        {
            Compiler compiler(w);
            for (auto& ast : asts) {
                auto& prompt = compiler.compileAsPrompt(*ast);
                m_localContext.addPrompt(prompt);
            }
        }

        Map& m_examplePairs;
        Map& m_testPairs;
        ToolFinder m_localContext;
        std::vector<Base*> m_fromAsts;
        std::vector<Base*> m_toAsts;
    };
};

} // namespace infocell

namespace {
std::vector<CellI*> tokens(CellI& list)
{
    std::vector<CellI*> result;
    for (auto& item : list) result.push_back(&item);
    return result;
}
}

TEST_F(ToolFinderTest, PrimitiveDescriptionInputsFollowSchemaOrder)
{
    auto& op = std.op;
    Object x(w, std.Number, "X");
    auto& unknown = w.op.unknown_(x);
    auto& one     = w.op.const_(_1_);
    auto& two     = w.op.const_(_2_);

    // These are the four distinct input layouts of the primitive tools.
    auto check = [&](CellI& type, CellI& first, CellI* second) {
        SCOPED_TRACE(type.label());
        Object expression(w, type);
        if (&type == &op.Set) expression.set(id.cell, unknown); // construct, not input
        if (second) expression.set(*second, two);
        for (auto* operand : std::vector<CellI*> { &one, &unknown, nullptr }) {
            std::vector<CellI*> expected { &id.op, &id.type, &type };
            if (operand) {
                expression.set(first, *operand);
                expected.insert(expected.end(), { &first, &id.op });
                if (operand == &one) expected.insert(expected.end(), { &id.value, &_1_ });
                else expected.push_back(&id.variable);
            } else {
                expression.erase(first);
            }
            if (second) expected.insert(expected.end(), { second, &id.op, &id.value, &_2_ });
            EXPECT_EQ(tokens(*descriptionKey(expression, KeyMode::pattern)), expected);
            EXPECT_EQ(checkUnknownsInTool(expression), operand == &unknown);
        }
    };
    for (auto* type : std::vector<CellI*> { &op.Add, &op.Subtract, &op.Multiply, &op.Divide,
             &op.And, &op.Or, &op.Equal, &op.NotEqual, &op.Same, &op.NotSame, &op.GreaterThan,
             &op.GreaterThanOrEqual, &op.LessThan, &op.LessThanOrEqual })
        check(*type, id.lhs, &id.rhs);
    for (auto* type : std::vector<CellI*> { &op.Get, &op.Has, &op.Missing, &op.Erase })
        check(*type, id.cell, &id.key);
    check(op.Not, id.input, nullptr);
    check(op.Delete, id.input, nullptr);
    check(op.Set, id.key, &id.value);
}

TEST_F(ToolFinderTest, SharedSubexpressionPopsOnlyBeforeNextField)
{
    Object pixel(w, w.arc.Color, "pixel");
    auto& get = w.op.get(w.op.const_(pixel), w.op.const_(id.green));
    auto& fact = w.op.equal(get, get);
    auto& expected = w.list(id.op, id.type, std.op.Equal,
        id.lhs, id.op, id.push, id.op, id.type, std.op.Get,
        id.cell, id.op, id.value, pixel, id.key, id.op, id.value, id.green, id.op, id.pop,
        id.rhs, id.op, id.push, id.op, id.type, std.op.Get,
        id.cell, id.op, id.value, pixel, id.key, id.op, id.value, id.green);

    auto key = descriptionKey(fact, KeyMode::pattern);
    EXPECT_EQ(tokens(*key), tokens(expected));
    addPrompt(fact);
    EXPECT_EQ(tokens((*this)[id.knowledge][id.first][id.value][id.key]), tokens(expected));
    ASSERT_EQ(matchEntries(fact, DescriptionKind::knowledge)->size(), 1);
}

TEST_F(ToolFinderTest, CallUsesMethodLiteralAndTypedParameters)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    auto& a = w.ast;
    auto& fact = compiler.compileAsPrompt(a.equal(a.call(a._(container), "contains")(id.value, a.unknown_(x)), a.true_()));
    auto& parameters = fact[id.lhs][id.parameters];
    auto& expected = w.list(id.op, id.type, std.op.Equal, id.lhs, id.op, id.push,
        id.op, id.type, std.op.Call, id.method, w.name("contains"),
        id.parameters, id.op, id.push, id.op, id.type, parameters.__type__(),
        id.self, id.op, id.value, container, id.value, id.op, id.variable,
        id.op, id.pop, id.op, id.pop, id.rhs, id.op, id.value, w.true_);

    EXPECT_TRUE(checkUnknownsInTool(fact));
    EXPECT_EQ(tokens(*descriptionKey(fact, KeyMode::pattern)), tokens(expected));
    parameters.set(id.value, w.op.const_(_3_));
    EXPECT_FALSE(checkUnknownsInTool(fact));
    addPrompt(fact);
    ASSERT_EQ(matchEntries(fact, DescriptionKind::knowledge)->size(), 1);
}

TEST_F(ToolFinderTest, CallWithParameterMapVisitsItsArguments)
{
    Object x(w, std.Number, "X");
    auto& method = w.name("contains");
    auto& fact = w.op.call(w.op.const_(_1_), w.op.const_(method))(id.value, w.op.unknown_(x));
    auto& expected = w.list(id.op, id.type, std.op.Call, id.method, method,
        id.parameters, id.op, id.push, id.op, id.type, fact[id.parameters].__type__(),
        id.self, id.op, id.value, _1_, id.value, id.op, id.variable);
    EXPECT_TRUE(checkUnknownsInTool(fact));
    EXPECT_EQ(tokens(*descriptionKey(fact, KeyMode::pattern)), tokens(expected));
    addPrompt(fact);
    auto& query = w.op.call(w.op.const_(_1_), w.op.const_(method))(id.value, w.op.const_(_2_));
    EXPECT_FALSE(checkUnknownsInTool(query));
    EXPECT_EQ(matchEntries(query, DescriptionKind::knowledge)->size(), 1);
    auto& other = w.op.call(w.op.const_(_2_), w.op.const_(method))(id.value, w.op.const_(_2_));
    EXPECT_EQ(matchEntries(other, DescriptionKind::knowledge)->size(), 0);

    // Follow a captured path back through a parameter map when building a tool.
    addPrompt(query);
    auto builders = findBuildersForDescription(fact, DescriptionKind::knowledge);
    ASSERT_EQ(builders->size(), 1);
    Object result(w, std.op.ConstVar);
    buildTool({ result, w.ast.member(id.value), fact, (*builders)[id.first][id.value] });
    EXPECT_EQ(&result[id.value][id.lhs][id.value], &x);
    EXPECT_EQ(&result[id.value][id.rhs][id.value], &_2_);
}

TEST_F(ToolFinderTest, WrappedAndDirectCallOperandsShareTheRegisteredKey)
{
    auto& receiver = w.op.const_(_1_);
    auto& method = w.op.const_(w.name("contains"));
    auto& value = w.op.const_(_2_);
    auto& wrapped = w.op.call(receiver, method)(id.value, value);
    Map arguments(w, std.Cell, std.op.Parameter);
    arguments.add(id.self, receiver);
    arguments.add(id.value, value);
    Object direct(w, std.op.Call);
    direct.set(id.method, method);
    direct.set(id.parameters, arguments);

    std::unique_ptr<List> serialized(&serializeEffect(wrapped));
    addPrompt(wrapped);
    auto& registered = (*this)[id.knowledge][id.first][id.value][id.key];
    EXPECT_EQ(tokens(*serialized), tokens(registered));
    EXPECT_EQ(tokens(*descriptionKey(direct, KeyMode::pattern)), tokens(registered));
    auto matches = matchEntries(direct, DescriptionKind::knowledge);
    ASSERT_EQ(matches->size(), 1);
    EXPECT_EQ(&(*matches)[id.first][id.value][id.effect], &wrapped);
}

TEST_F(ToolFinderTest, CyclicOperandIsRejectedWithoutChangingTheIndex)
{
    Object cycle(w, std.op.Not);
    cycle.set(id.input, cycle);
    auto& knowledge = (*this)[id.knowledge];
    EXPECT_THROW(addPrompt(cycle), const char*);
    EXPECT_FALSE(knowledge[id.rootNode].has(id.children));
    EXPECT_THROW(checkUnknownsInTool(cycle), const char*);
}

TEST_F(ToolFinderTest, MatchCanSkipAnEntireOperand)
{
    Object x(w, std.Number, "X");
    auto& pattern = w.op.equal(w.op.unknown_(x), w.op.const_(_2_));
    addPrompt(pattern);
    Object nested(w, std.op.Not);
    nested.set(id.input, nested);
    auto& query = w.op.equal(nested, w.op.const_(_2_));
    auto matches = matchEntries(query, DescriptionKind::knowledge);
    ASSERT_EQ(matches->size(), 1);
    EXPECT_EQ(&(*matches)[id.first][id.value][id.effect], &pattern);
}

TEST_F(ToolFinderTest, BuilderKeepsFirstParameterPathAndReturn)
{
    auto& bound = w.ast.parameter(id.key);
    bound.set(id.value, w.op.const_(_3_));
    Object get(w, std.op.Get);
    get.set(id.cell, w.ast.self());
    get.set(id.key, bound);
    auto& fact = w.op.equal(get, w.ast.return_());
    Map paths(w, std.Cell, std.Cell);
    auto key = descriptionKey(fact, KeyMode::pattern, &paths);
    auto& expected = w.list(id.op, id.type, std.op.Equal,
        id.lhs, id.op, id.push, id.op, id.type, std.op.Get,
        id.cell, id.op, id.variable, id.key, id.op, id.value, _3_, id.op, id.pop,
        id.rhs, id.op, id.variable);
    EXPECT_EQ(tokens(*key), tokens(expected));
    auto path = [&](CellI& slot) {
        std::vector<CellI*> keys;
        for (auto& step : paths.getValue(slot)) keys.push_back(&step[id.key]);
        return keys;
    };
    EXPECT_EQ(path(id.self), (std::vector<CellI*> { &id.lhs, &id.cell }));
    EXPECT_EQ(path(id.key), (std::vector<CellI*> { &id.lhs, &id.key }));
    EXPECT_EQ(path(id.return_), (std::vector<CellI*> { &id.rhs }));

    Map repeated(w, std.Cell, std.Cell);
    auto& both = w.op.equal(w.ast.member(id.key), w.ast.parameter(id.key));
    descriptionKey(both, KeyMode::pattern, &repeated);
    EXPECT_EQ(&repeated.getValue(id.key)[id.first][id.value][id.key], &id.lhs);
}

TEST_F(ToolFinderTest, ConstantFoldingUsesTheSameNestedInputs)
{
    Object x(w, std.Number, "X");
    auto& sum = w.op.add(w.op.const_(_1_), w.op.const_(_2_));
    auto& equation = w.op.equal(w.op.unknown_(x), sum);
    EXPECT_TRUE(isConstantFoldingPossible(equation));
    EXPECT_TRUE(sum.missing(id.value));
    EXPECT_EQ(&doConstantFolding(equation), &equation);
    EXPECT_EQ(&equation[id.rhs].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&equation[id.rhs][id.value], &_3_);
    EXPECT_FALSE(isConstantFoldingPossible(equation));
    EXPECT_EQ(&equation[id.lhs][id.value], &x);
}

TEST_F(ToolFinderTest, SolverAndPermutationRetainSlotIdentity)
{
    Object x(w, std.Number, "X");
    Object constant(w, std.op.ConstVar);
    auto& unknown = w.op.unknown_(x);
    auto& equation = w.op.equal(unknown, constant);
    auto& solverKey = w.list(id.op, id.type, std.op.Equal,
        id.lhs, id.op, id.push, id.op, id.type, std.op.UnknownVar, id.op, id.pop,
        id.rhs, id.op, id.push, id.op, id.type, std.op.ConstVar, id.op, id.pop);
    auto& permutationKey = w.list(id.op, id.type, std.op.Equal, id.lhs, unknown, id.rhs, constant);
    EXPECT_EQ(tokens(*descriptionKey(equation, KeyMode::solver)), tokens(solverKey));
    EXPECT_EQ(tokens(*descriptionKey(equation, KeyMode::permutation)), tokens(permutationKey));
    addSolver(equation, {});
    auto& query = w.op.equal(unknown, w.op.const_(_3_));
    EXPECT_EQ(matchEntries(query, DescriptionKind::solver)->size(), 1);
    auto& swapped = w.op.equal(w.op.const_(_3_), unknown);
    EXPECT_TRUE(matchEntries(swapped, DescriptionKind::solver)->empty());
}

TEST_F(ToolFinderTest, Serialize_ForLoopHeaderWithDefaultValues)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    CellI* defaultValues[] = { &_3_, &_1_, &_4_, &_2_ };
    auto& defaults         = *new List(w, w.std.Cell);
    for (auto* value : defaultValues) {
        defaults.add(w.ast._(*value));
    }

    auto& header = compiler.compileAsPrompt(w.ast.for_(w.ast.unknown_(x), defaults).in(w.ast._(container)));
    ASSERT_FALSE(header.has(id.statement));
    List& serialized  = serializeEffect(header);
    List& expectedIds = w.list(id.op, id.type, std.ast.For, id.container, container,
                               id.variable, id.op, id.value, _3_, id.op, id.next, _1_,
                               id.op, id.next, _4_, id.op, id.next, _2_);
    ASSERT_EQ(serialized.size(), expectedIds.size());
    auto token = serialized.begin();
    for (auto& expectedId : expectedIds) {
        EXPECT_EQ(&*token, &expectedId);
        ++token;
    }
}

TEST_F(ToolFinderTest, MatchForBodyWithTypedLocal)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    auto& a = w.ast;
    auto& header = compiler.compileAsPrompt(a.for_(a.var_("item", std.Number), w.list(a._(_1_))).in(a._(container)));
    addPrompt(header);
    auto& loop = compiler.compileAsPrompt(a.for_(a.var_("item", std.Number)).in(a._(container))(
        a.equal(a.call(a._(container), "contains")(id.value, a.var_("item", std.Number)), a.true_())));
    auto& body = loop[id.statement];
    auto& local = body[id.lhs][id.parameters][id.value];
    ASSERT_EQ(&local.__type__(), &std.op.Var);
    auto& fact = compiler.compileAsPrompt(a.equal(a.call(a._(container), "contains")(id.value, a._(_1_)), a.true_()));
    addPrompt(fact);
    EXPECT_NO_THROW(findBuildersForDescription(loop, DescriptionKind::knowledge));

    addPrompt(body);
    auto matches = matchEntries(body, DescriptionKind::knowledge);
    ASSERT_EQ(matches->size(), 1);
    EXPECT_EQ(&(*matches)[id.first][id.value][id.effect], &body);
    local.set(id.value, _2_);
    EXPECT_EQ(matchEntries(body, DescriptionKind::knowledge)->size(), 1);
    local.set(id.type, std.Boolean);
    EXPECT_TRUE(matchEntries(body, DescriptionKind::knowledge)->empty());
}

class ForMatchTest : public ToolFinderTest
{
protected:
    Compiler compiler{ w };
    Set source{ w, std.Number };
    Set target{ w, std.Number };
    Object capture{ w, std.Number, "x" };

    CellI& headerFor(CellI& container, std::initializer_list<CellI*> items)
    {
        auto& defaults = *new List(w, std.Cell);
        for (auto* item : items) defaults.add(w.ast._(*item));
        // As in SetPairsHelper, the producer and consumer are compiled independently.
        auto& result = compiler.compileAsPrompt(w.ast.for_(w.ast.unknown_(capture), defaults).in(w.ast._(container)));
        addPrompt(result);
        return result;
    }

    CellI& header(std::initializer_list<CellI*> items)
    {
        return headerFor(source, items);
    }

    CellI& pair(CellI& left, CellI& right)
    {
        auto& result = compiler.compileAsPrompt(w.ast.equal(w.ast._(left), w.ast._(right)));
        addPrompt(result);
        return result;
    }

    Ast::Base& contains(CellI& argument)
    {
        return w.ast.equal(w.ast.call(w.ast._(target), "contains")(id.value, argument), w.ast.true_());
    }

    void fact(CellI& item)
    {
        addPrompt(compiler.compileAsPrompt(contains(w.ast._(item))));
    }

    CellI& query()
    {
        return compiler.compileAsPrompt(w.ast.for_(w.ast.var_("x", std.Number)).in(w.ast._(source))(
            contains(w.ast.var_("x"))));
    }

    std::set<CellI*> matches(CellI& loop)
    {
        auto entries = matchEntries(loop, DescriptionKind::knowledge);
        std::set<CellI*> effects;
        for (auto& entry : *entries) {
            EXPECT_EQ(&entry.__type__(), &std.ToolEntry);
            EXPECT_TRUE(effects.insert(&entry[id.effect]).second);
        }
        return effects;
    }
};

TEST_F(ForMatchTest, ReturnsTheRegisteredHeaderOnceForAllValues)
{
    auto& registered = header({ &_3_, &_1_, &_3_, &_2_ });
    auto& loop = query();
    fact(_2_);
    fact(_3_);
    EXPECT_TRUE(matches(loop).empty());
    fact(_1_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &registered }));
    auto exact = matchEntries(registered, DescriptionKind::knowledge);
    auto result = matchEntries(loop, DescriptionKind::knowledge);
    ASSERT_EQ(result->size(), 1);
    EXPECT_EQ(&(*result)[id.first][id.value], &(*exact)[id.first][id.value]);
    EXPECT_TRUE(findBuildersForDescription(loop, DescriptionKind::knowledge)->empty());
}

TEST_F(ForMatchTest, PrefixesAndAlternativesAreIndependent)
{
    auto& prefix = header({ &_3_ });
    auto& longer = header({ &_3_, &_1_ });
    auto& reverse = header({ &_1_, &_3_ });
    header({ &_3_, &_2_ });
    auto& loop = query();
    fact(_3_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix }));
    fact(_1_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix, &longer, &reverse }));
}

TEST_F(ForMatchTest, EmptyHeaderIsDistinctFromMissingHeader)
{
    auto& loop = query();
    auto& other = compiler.compileAsPrompt(w.ast.for_("x", w.list(w.ast._(_1_))).in(w.ast._(target)));
    addPrompt(other);
    fact(_1_);
    EXPECT_TRUE(matches(loop).empty());
    auto& empty = header({});
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &empty }));
    auto& single = header({ &_1_ });
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &empty, &single }));
}

TEST_F(ForMatchTest, EveryOccurrenceUsesTheSameBinding)
{
    auto& a = w.ast;
    auto& registered = header({ &_1_, &_2_ });
    auto& loop = compiler.compileAsPrompt(a.for_("x").in(a._(source))(a.equal(a.var_("x"), a.var_("x"))));
    addPrompt(compiler.compileAsPrompt(a.equal(a._(_1_), a._(_1_))));
    addPrompt(compiler.compileAsPrompt(a.equal(a._(_2_), a._(_1_))));
    EXPECT_TRUE(matches(loop).empty());
    addPrompt(compiler.compileAsPrompt(a.equal(a._(_2_), a._(_2_))));
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &registered }));
}

TEST_F(ForMatchTest, MatchDoesNotWriteToThePromptOrKeepTemporaryCells)
{
    auto& registered = header({ &_3_, &_1_ });
    auto& loop = query();
    auto& reference = loop[id.statement][id.lhs][id.parameters][id.value];
    auto& symbol = loop[id.variable][id.symbol];
    auto& scope = loop[id.localScope];
    reference.set(id.value, _2_);
    fact(_3_);
    fact(_1_);
    auto& knowledge = (*this)[id.knowledge];
    const auto size = &knowledge[id.size];
    auto check = [&] {
        EXPECT_EQ(matches(loop), (std::set<CellI*> { &registered }));
        EXPECT_EQ(&reference[id.value], &_2_);
        EXPECT_EQ(&reference[id.state], &std.op.State.missingInput);
        EXPECT_EQ(&reference[id.symbol], &symbol);
        EXPECT_EQ(&symbol[id.scope], &scope);
        EXPECT_FALSE(symbol.has(id.value));
        EXPECT_FALSE(scope.has(id.localVars));
        EXPECT_FALSE(loop[id.variable].has(id.value));
        EXPECT_EQ(&knowledge[id.size], size);
    };
    check();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) check();
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
}

TEST_F(ForMatchTest, FramesUseSymbolIdentityAndFollowParentLinks)
{
    auto& outer = query();
    auto& inner = query();
    auto& first = outer[id.variable];
    auto& second = inner[id.variable];
    ASSERT_NE(&first[id.symbol], &second[id.symbol]);
    EXPECT_EQ(&w.stdLib().getStruct("std::MatchFrame"), &std.MatchFrame);
    auto parentVars = Index::createOwned(w);
    auto childVars = Index::createOwned(w);
    parentVars->set(first[id.symbol], _1_);
    childVars->set(second[id.symbol], _2_);
    Object parent(w, std.MatchFrame), child(w, std.MatchFrame);
    parent.set(id.localScope, outer[id.localScope]);
    parent.set(id.localVars, *parentVars);
    child.set(id.localScope, inner[id.localScope]);
    child.set(id.localVars, *childVars);
    child.set(id.parent, parent);

    std::set<CellI*> keys;
    for (auto& pair : child.membersList()) keys.insert(&pair[id.key]);
    EXPECT_TRUE(keys.contains(&id.localScope));
    EXPECT_TRUE(keys.contains(&id.localVars));
    EXPECT_TRUE(keys.contains(&id.parent));

    SolverState search(&(*this)[id.knowledge][id.rootNode], *this, inner[id.statement], DescriptionKind::knowledge);
    auto& root = search.startSolverNode();
    root.m_matchFrame = &parent;
    auto& branch = root.addChild();
    branch.m_matchFrame = &child;
    auto& next = branch.addChild();
    EXPECT_EQ(next.lookupLocal(first), &_1_);
    EXPECT_EQ(next.lookupLocal(second), &_2_);
    EXPECT_EQ(root.addChild().lookupLocal(second), nullptr);
}

TEST_F(ForMatchTest, DifferentSymbolWithTheSameLabelIsNotBound)
{
    auto& a = w.ast;
    auto& registered = header({ &_1_ });
    fact(_1_);
    auto& loop = query();
    auto& other = query();
    auto& argument = loop[id.statement][id.lhs][id.parameters][id.value];
    argument.set(id.symbol, other[id.variable][id.symbol]);
    EXPECT_TRUE(matches(loop).empty());
    // An unbound typed reference keeps its structural match.
    addPrompt(compiler.compileAsPrompt(contains(a.var_("other", std.Number))));
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &registered }));
    loop.set(id.localScope, other[id.localScope]);
    EXPECT_TRUE(matches(loop).empty());
}

TEST_F(ForMatchTest, EscapedLiteralsAndUnrelatedCaptures)
{
    auto& a = w.ast;
    auto& registered = header({ &id.__type__, &id.op, &id.type });
    auto& loop = compiler.compileAsPrompt(a.for_("x").in(a._(source))(
        a.equal(a.var_("x"), a.unknown_(capture))));
    for (auto* item : { &id.__type__, &id.type }) {
        addPrompt(compiler.compileAsPrompt(a.equal(a._(*item), a._(_1_))));
    }
    EXPECT_TRUE(matches(loop).empty());
    addPrompt(compiler.compileAsPrompt(a.equal(a._(id.op), a._(_1_))));
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &registered }));
}

TEST_F(ForMatchTest, UsesTheStoredKeyAndHonoursAnExplicitSequence)
{
    auto& a = w.ast;
    auto& first = header({ &_3_, &_1_ });
    auto& second = header({ &_1_, &_3_ });
    auto& loop = compiler.compileAsPrompt(a.for_("x", w.list(a._(_3_), a._(_1_))).in(a._(source))(
        contains(a.var_("x"))));
    first[id.values][id.first][id.value].set(id.value, _2_);
    fact(_3_);
    EXPECT_TRUE(matches(loop).empty());
    fact(_1_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &first }));
    EXPECT_EQ(matches(query()), (std::set<CellI*> { &first, &second }));
}

TEST_F(ForMatchTest, ExplicitEmptySequenceSkipsOtherRegisteredValues)
{
    auto& a = w.ast;
    auto& empty = header({});
    header({ &_1_ });
    fact(_1_);
    List noValues(w, std.Cell);
    auto& loop = compiler.compileAsPrompt(a.for_("x", noValues).in(a._(source))(contains(a.var_("x"))));
    // Reading this operand would throw. An empty loop never visits its body.
    loop[id.statement][id.lhs][id.parameters].set(id.value, source);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &empty }));
    loop.erase(id.values);
    EXPECT_THROW(matchEntries(loop, DescriptionKind::knowledge), const char*);
}

TEST_F(ForMatchTest, RegisteredWildcardDoesNotBypassTheLoopVariableType)
{
    auto& a = w.ast;
    auto& good = header({ &_1_ });
    header({ &_1_, &w.id.green });
    addPrompt(compiler.compileAsPrompt(contains(a.unknown_(capture))));
    EXPECT_EQ(matches(query()), (std::set<CellI*> { &good }));
}

TEST_F(ForMatchTest, DiscardsBindingsOnFailureAndException)
{
    header({ &_3_, &_1_ });
    auto& loop = query();
    auto& params = loop[id.statement][id.lhs][id.parameters];
    auto& original = params[id.value];
    fact(_3_);
    auto check = [&] {
        EXPECT_TRUE(matches(loop).empty());
        params.set(id.value, source);
        EXPECT_THROW(matchEntries(loop, DescriptionKind::knowledge), const char*);
        params.set(id.value, original);
    };
    check();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) check();
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    fact(_1_);
    EXPECT_EQ(matches(loop).size(), 1);
}

TEST_F(ForMatchTest, EveryBlockConditionMustHoldForEveryItem)
{
    auto& a = w.ast;
    auto& prefix = header({ &_1_ });
    auto& full = header({ &_1_, &_2_ });
    auto& x = a.var_("x");
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(
        a.block(contains(x), a.equal(x, a._(_3_)), a.equal(a._(_4_), x))));
    fact(_1_);
    fact(_2_);
    pair(_1_, _3_);
    pair(_4_, _1_);
    pair(_4_, _2_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix }));
    pair(_2_, _3_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix, &full }));
}

TEST_F(ForMatchTest, NestedLoopsCheckEveryPairAndReportOnlyTheOuterHeader)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_, &_2_ });
    headerFor(target, { &_3_, &_4_ });
    auto& loop = compiler.compileAsPrompt(a.for_("x").in(a._(source))(
        a.for_("y").in(a._(target))(a.equal(a.var_("x"), a.var_("y")))));
    pair(_1_, _3_);
    pair(_1_, _4_);
    pair(_2_, _4_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_2_, _3_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, InnerLoopShadowsAndRestoresTheOuterBinding)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_ });
    headerFor(target, { &_2_ });
    auto& x = a.var_("x");
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(a.block(
        a.equal(x, a._(_3_)),
        a.for_(x).in(a._(target))(a.equal(x, a._(_4_))),
        a.equal(x, a._(_5_)))));
    pair(_1_, _3_);
    pair(_1_, _4_);
    pair(_2_, _5_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_2_, _4_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_1_, _5_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
    EXPECT_FALSE(x.has(id.symbol));
}

TEST_F(ForMatchTest, InnerContainerIsResolvedBeforeTheNewBinding)
{
    auto& a = w.ast;
    Set other(w, std.Number);
    auto& outer = header({ &target, &other });
    headerFor(target, { &_2_ });
    auto& x = a.var_("x");
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(
        a.for_(a.var_("x", std.Number)).in(x)(contains(x))));
    fact(_2_);
    EXPECT_TRUE(matches(loop).empty());
    headerFor(other, { &_3_ });
    EXPECT_TRUE(matches(loop).empty());
    fact(_3_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, RootBlockReportsDistinctEntriesOnlyAfterCompleteSuccess)
{
    auto& a = w.ast;
    auto& first = pair(_1_, _2_);
    auto& outer = header({ &_3_ });
    auto& condition = a.equal(a._(_1_), a._(_2_));
    auto& block = compiler.compileAsPrompt(a.block(
        condition, a.block(a.for_("x").in(a._(source))(contains(a.var_("x"))), condition)));
    EXPECT_TRUE(matches(block).empty());
    fact(_3_);
    auto result = matchEntries(block, DescriptionKind::knowledge);
    ASSERT_EQ(result->size(), 2);
    EXPECT_EQ(&(*result)[id.first][id.value][id.effect], &first);
    EXPECT_EQ(&(*result)[id.last][id.value][id.effect], &outer);
    EXPECT_TRUE(findBuildersForDescription(block, DescriptionKind::knowledge)->empty());
}

TEST_F(ForMatchTest, ShadowingInitializerReadsTheEnclosingScope)
{
    auto& a = w.ast;
    auto& x = a.var_("x");
    auto& outer = header({ &_1_ });
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(a.block(
        a.block(a.let_("x", x), contains(x)),
        a.block(a.let_("x", a._(_2_)), a.equal(x, a._(_3_))),
        a.equal(x, a._(_4_)))));
    fact(_1_);
    pair(_2_, _3_);
    pair(_2_, _4_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_1_, _4_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, InnerAlternativesCannotCombinePartialSuccesses)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_, &_2_ });
    headerFor(target, { &_3_, &_4_ });
    headerFor(target, { &_4_, &_5_ });
    auto& loop = compiler.compileAsPrompt(a.for_("x").in(a._(source))(
        a.for_("y").in(a._(target))(a.equal(a.var_("x"), a.var_("y")))));
    pair(_1_, _3_);
    pair(_1_, _4_);
    pair(_2_, _3_);
    pair(_2_, _5_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_2_, _4_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, ExplicitInnerValuesReadTheOuterSymbol)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_, &_2_ });
    headerFor(target, { &_1_ });
    headerFor(target, { &_2_, &_1_ });
    auto& x = a.var_("x");
    auto& inner = a.for_(x, w.list(x)).in(a._(target))(contains(x));
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(inner));
    fact(_1_);
    fact(_2_);
    EXPECT_TRUE(matches(loop).empty());
    headerFor(target, { &_2_ });
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, SharedSiblingLoopsAndEmptyInnerHeader)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_ });
    auto& x = a.var_("x");
    auto& inner = a.for_(x).in(a._(target))(contains(x));
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(
        a.block(inner, a.equal(x, a._(_2_)), inner)));
    pair(_1_, _2_);
    EXPECT_TRUE(matches(loop).empty());
    headerFor(target, {});
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, DescriptionSharesDeclarationsButAnInnerBlockDoesNotLeak)
{
    auto& a = w.ast;
    Ast::Description description(w);
    description.addPrompt(w.list(
        a.let_("x", a._(_1_)),
        a.block(a.let_("x", a._(_2_)), a.equal(a.var_("x"), a._(_3_))),
        a.equal(a.var_("x"), a._(_4_))));
    auto& prompt = compiler.compileAsPrompt(description);
    auto& inner = pair(_2_, _3_);
    pair(_2_, _4_);
    EXPECT_TRUE(matches(prompt).empty());
    auto& outer = pair(_1_, _4_);
    EXPECT_EQ(matches(prompt), (std::set<CellI*> { &inner, &outer }));
}

TEST_F(ForMatchTest, BlockStopsOnFailureAndNeverActivatesInitializers)
{
    auto& a = w.ast;
    auto& block = compiler.compileAsPrompt(a.block(
        a.equal(a._(_1_), a._(_2_)), contains(a._(_3_))));
    auto& params = block[id.asts][id.last][id.value][id.lhs][id.parameters];
    fact(_3_); // Ensure the search can reach the deliberately invalid argument.
    params.set(id.value, source);
    EXPECT_TRUE(matches(block).empty());
    pair(_1_, _2_);
    EXPECT_THROW(matchEntries(block, DescriptionKind::knowledge), const char*);

    auto& declaration = compiler.compileAsPrompt(a.block(
        a.let_("x", a.add(a._(_1_), a._(_2_))), contains(a.var_("x"))));
    auto& initializer = declaration[id.asts][id.first][id.value][id.value];
    EXPECT_TRUE(matches(declaration).empty());
    EXPECT_FALSE(initializer.has(id.value));
}

TEST_F(ForMatchTest, SuspendedFramesAreReleasedOnFailureAndException)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_ });
    headerFor(target, { &_2_ });
    auto& loop = compiler.compileAsPrompt(a.for_("x").in(a._(source))(a.block(
        a.for_("y").in(a._(target))(a.block(
            a.equal(a.var_("x"), a.var_("y")), contains(a.var_("y")))),
        contains(a.var_("x")))));
    auto& body = loop[id.statement];
    auto& inner = body[id.asts][id.first][id.value];
    auto& original = inner[id.statement];
    pair(_1_, _2_);
    fact(_2_);
    auto check = [&] {
        EXPECT_TRUE(matches(loop).empty());
        inner.set(id.statement, body);
        EXPECT_THROW(matchEntries(loop, DescriptionKind::knowledge), const char*);
        inner.set(id.statement, original);
    };
    check();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) check();
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    fact(_1_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
    const auto complete = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) EXPECT_EQ(matches(loop).size(), 1);
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, complete);
}

TEST_F(ForMatchTest, UnknownMustAgreeAcrossSeparateExpressions)
{
    auto& a = w.ast;
    auto& first = pair(_1_, _3_);
    pair(_2_, _4_);
    auto& block = compiler.compileAsPrompt(a.block(
        a.equal(a._(_1_), a.unknown_(capture)),
        a.equal(a._(_2_), a.unknown_(capture))));
    EXPECT_TRUE(matches(block).empty());
    auto& second = pair(_2_, _3_);
    EXPECT_EQ(matches(block), (std::set<CellI*> { &first, &second }));
}

TEST_F(ForMatchTest, KeepsOnlyCompleteAlternativesInStatementOrder)
{
    auto& a = w.ast;
    auto& first = pair(_1_, _3_);
    auto& second = pair(_1_, _4_);
    pair(_1_, _5_);
    auto& third = pair(_3_, _2_);
    auto& fourth = pair(_4_, _2_);
    auto& x = a.unknown_(capture);
    auto& block = compiler.compileAsPrompt(a.block(
        a.equal(a._(_1_), x), a.equal(x, a._(_2_)), contains(x)));
    fact(_4_);
    auto result = matchEntries(block, DescriptionKind::knowledge);
    ASSERT_EQ(result->size(), 3);
    EXPECT_EQ(&(*result)[id.first][id.value][id.effect], &second);
    EXPECT_EQ(&(*result)[id.first][id.next][id.value][id.effect], &fourth);
    fact(_3_);
    result = matchEntries(block, DescriptionKind::knowledge);
    ASSERT_EQ(result->size(), 6);
    auto* node = &(*result)[id.first];
    for (auto group : { std::set<CellI*>{ &first, &second }, std::set<CellI*>{ &third, &fourth } }) {
        for (int i = 0; i < 2; ++i) {
            EXPECT_EQ(group.erase(&(*node)[id.value][id.effect]), 1);
            node = node->getNextOrNullptr();
        }
    }
}

TEST_F(ForMatchTest, MultipleUnknownsUseCellIdentityEvenWithinOneExpression)
{
    auto& a = w.ast;
    Object other(w, std.Number, "x");
    auto& x = a.unknown_(capture);
    auto& y = a.unknown_(other);
    auto& different = pair(_1_, _2_);
    auto& same = pair(_3_, _3_);
    auto& both = compiler.compileAsPrompt(a.equal(x, y));
    auto& repeated = compiler.compileAsPrompt(a.equal(x, a.unknown_(capture)));
    EXPECT_EQ(matches(both), (std::set<CellI*> { &different, &same }));
    EXPECT_EQ(matches(repeated), (std::set<CellI*> { &same }));
    auto& linked = compiler.compileAsPrompt(a.block(
        a.equal(x, y), a.equal(y, a._(_4_)), a.equal(x, a._(_5_))));
    auto& right = pair(_2_, _4_);
    pair(_3_, _5_);
    EXPECT_TRUE(matches(linked).empty());
    auto& left = pair(_1_, _5_);
    EXPECT_EQ(matches(linked), (std::set<CellI*> { &different, &right, &left }));
}

TEST_F(ForMatchTest, NestedBlocksShareUnknownsAcrossPromptEntries)
{
    auto& a = w.ast;
    Ast::Description description(w);
    description.addPrompt(w.list(
        a.equal(a._(_1_), a.unknown_(capture)),
        a.block(a.let_("x", a._(_2_)), a.equal(a.var_("x"), a.unknown_(capture))),
        contains(a.unknown_(capture))));
    auto& query = compiler.compileAsPrompt(description);
    pair(_1_, _3_);
    pair(_2_, _4_);
    fact(_3_);
    fact(_4_);
    EXPECT_TRUE(matches(query).empty());
    pair(_1_, _4_);
    EXPECT_EQ(matches(query).size(), 3);
}

TEST_F(ForMatchTest, UnknownMustAgreeAcrossIterationsAndExplicitValues)
{
    auto& a = w.ast;
    auto& prefix = header({ &_1_ });
    auto& full = header({ &_1_, &_2_ });
    auto& sibling = header({ &_2_ });
    auto& x = a.var_("x");
    auto& condition = a.equal(x, a.unknown_(capture));
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(condition));
    auto& exact = compiler.compileAsPrompt(a.for_(x, w.list(a._(_1_), a._(_2_))).in(a._(source))(condition));
    pair(_1_, _3_);
    pair(_2_, _4_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix, &sibling }));
    EXPECT_TRUE(matches(exact).empty());
    pair(_1_, _4_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &prefix, &full, &sibling }));
    EXPECT_EQ(matches(exact), (std::set<CellI*> { &full }));
}

TEST_F(ForMatchTest, InnerLoopAlternativesRemainAvailableToLaterConditions)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_ });
    headerFor(target, { &_2_ });
    headerFor(target, { &_3_ });
    auto& x = a.var_("x");
    auto& u = a.unknown_(capture);
    auto& inner = a.for_(x).in(a._(target))(a.equal(x, u));
    auto& loop = compiler.compileAsPrompt(a.for_(x).in(a._(source))(a.block(inner, a.equal(x, u))));
    pair(_2_, _4_);
    pair(_3_, _5_);
    pair(_1_, _6_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_1_, _5_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, ConditionsBeforeAndAfterALoopConstrainItsHeaders)
{
    auto& a = w.ast;
    header({ &_1_ });
    auto& valid = header({ &_2_ });
    auto& first = pair(_3_, _4_);
    pair(_3_, _5_);
    pair(_1_, _5_);
    pair(_2_, _4_);
    auto& last = pair(_4_, _6_);
    auto& x = a.unknown_(capture);
    auto& query = compiler.compileAsPrompt(a.block(
        a.equal(a._(_3_), x), a.for_("i").in(a._(source))(a.equal(a.var_("i"), x)),
        a.equal(x, a._(_6_))));
    EXPECT_EQ(matches(query), (std::set<CellI*> { &first, &valid, &last }));
}

TEST_F(ForMatchTest, UnknownsSurviveNestedOperandsAndLiteralEscaping)
{
    auto& a = w.ast;
    Object key(w, std.String, "key");
    auto& x = a.unknown_(key);
    auto& query = compiler.compileAsPrompt(a.block(
        a.equal(a.get(a._(source), x), a._(_1_)), a.equal(x, a._(id.op))));
    auto& get = compiler.compileAsPrompt(a.equal(a.get(a._(source), a._(id.__type__)), a._(_1_)));
    addPrompt(get);
    pair(id.type, id.op);
    pair(id.op, id.op);
    EXPECT_TRUE(matches(query).empty());
    auto& exact = pair(id.__type__, id.op);
    EXPECT_EQ(matches(query), (std::set<CellI*> { &get, &exact }));
}

TEST_F(ForMatchTest, BoundUnknownInitializesBranchLocalWithoutLosingEarlierLocals)
{
    auto& a = w.ast;
    auto& x = a.unknown_(capture);
    auto& query = compiler.compileAsPrompt(a.block(
        a.let_("before", a._(_1_)),
        a.equal(a.var_("before"), x),
        a.let_("x", x),
        a.equal(a.var_("x"), a.var_("before")),
        a.equal(x, a._(_4_))));
    auto& valid = pair(_1_, _2_);
    pair(_1_, _3_);
    auto& back = pair(_2_, _1_);
    pair(_3_, _4_);
    EXPECT_TRUE(matches(query).empty());
    auto& last = pair(_2_, _4_);
    EXPECT_EQ(matches(query), (std::set<CellI*> { &valid, &back, &last }));
}

TEST_F(ForMatchTest, EarlierCapturesSelectContainerAndExactLoopValues)
{
    auto& a = w.ast;
    Object container(w, std.Cell, "set");
    auto& which = a.unknown_(container);
    auto& x = a.unknown_(capture);
    auto& query = compiler.compileAsPrompt(a.block(
        a.equal(a._(_1_), which), a.equal(which, x),
        a.for_("i", w.list(x)).in(which)(contains(a.var_("i")))));
    auto& choose = pair(_1_, source);
    pair(_1_, target);
    auto& data = pair(source, _3_);
    pair(target, _4_);
    auto& selected = header({ &_3_ });
    headerFor(target, { &_3_ });
    fact(_4_);
    EXPECT_TRUE(matches(query).empty());
    fact(_3_);
    EXPECT_EQ(matches(query), (std::set<CellI*> { &choose, &data, &selected }));
}

TEST_F(ForMatchTest, WildcardsNeitherInventNorDiscardUnknownBindings)
{
    auto& a = w.ast;
    auto& headerEntry = header({ &_1_ });
    Object wildcard(w, std.Number, "any");
    auto& pattern = compiler.compileAsPrompt(a.equal(a._(_1_), a.unknown_(wildcard)));
    addPrompt(pattern);
    auto& x = a.unknown_(capture);
    auto& query = compiler.compileAsPrompt(a.block(
        a.for_("i").in(a._(source))(a.equal(a.var_("i"), x)),
        a.let_("copy", x), contains(a.var_("copy"))));
    fact(_2_);
    EXPECT_TRUE(matches(query).empty());
    pair(_1_, _2_);
    auto found = matches(query);
    EXPECT_EQ(found.size(), 2);
    EXPECT_TRUE(found.contains(&headerEntry));
    auto& other = pair(_3_, _4_);
    auto& bound = compiler.compileAsPrompt(a.block(a.equal(a._(_3_), x), a.equal(a._(_1_), x)));
    EXPECT_EQ(matches(bound), (std::set<CellI*> { &other, &pattern }));
}

TEST_F(ForMatchTest, EmptyInnerHeaderDoesNotHideAnotherHeaderWithACapture)
{
    auto& a = w.ast;
    auto& outer = header({ &_1_ });
    headerFor(target, {});
    headerFor(target, { &_2_ });
    auto& x = a.unknown_(capture);
    auto& loop = compiler.compileAsPrompt(a.for_("i").in(a._(source))(a.block(
        a.for_("j").in(a._(target))(a.equal(a.var_("j"), x)),
        a.let_("copy", x), contains(a.var_("copy")))));
    fact(_3_);
    EXPECT_TRUE(matches(loop).empty());
    pair(_2_, _3_);
    EXPECT_EQ(matches(loop), (std::set<CellI*> { &outer }));
}

TEST_F(ForMatchTest, EquivalentBindingsKeepEveryWitnessAndDiscardFailedPrefixes)
{
    auto& a = w.ast;
    auto& first = pair(_1_, _3_);
    pair(_1_, _4_);
    auto& second = pair(_2_, _3_);
    Object any(w, std.Number, "any");
    auto& wildcard = compiler.compileAsPrompt(a.equal(a._(_2_), a.unknown_(any)));
    addPrompt(wildcard);
    auto& prefix = header({ &_2_ });
    auto& extended = header({ &_2_, &_2_ });
    auto& x = a.unknown_(capture);
    auto& condition = a.equal(a._(_2_), x);
    auto& loop = a.for_("i").in(a._(source))(a.equal(a.var_("i"), x));
    auto& block = compiler.compileAsPrompt(a.block(
        a.equal(a._(_1_), x), condition, loop, condition, a.equal(x, a._(_5_))));
    EXPECT_TRUE(matches(block).empty());
    auto& last = pair(_3_, _5_);
    EXPECT_EQ(matches(block), (std::set<CellI*> { &first, &second, &wildcard, &prefix, &extended, &last }));
}

TEST_F(ForMatchTest, FailedAndExceptionalCapturesLeaveTheQueryUnchanged)
{
    auto& a = w.ast;
    auto& x = a.unknown_(capture);
    auto& block = compiler.compileAsPrompt(a.block(a.equal(a._(_1_), x), contains(x)));
    auto& unknown = block[id.asts][id.first][id.value][id.rhs];
    auto& params = block[id.asts][id.last][id.value][id.lhs][id.parameters];
    auto& original = params[id.value];
    pair(_1_, _2_);
    pair(_1_, _3_);
    fact(_4_);
    auto check = [&] {
        EXPECT_TRUE(matches(block).empty());
        params.set(id.value, source);
        EXPECT_THROW(matchEntries(block, DescriptionKind::knowledge), const char*);
        params.set(id.value, original);
        EXPECT_EQ(&unknown[id.value], &capture);
        EXPECT_EQ(&unknown[id.state], &std.op.State.missingInput);
        EXPECT_FALSE(capture.has(id.value));
    };
    check();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) check();
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    fact(_3_);
    EXPECT_EQ(matches(block).size(), 2);
    fact(_2_);
    EXPECT_EQ(matches(block).size(), 4);
    const auto complete = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) EXPECT_EQ(matches(block).size(), 4);
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, complete);
}

class MatchResultTest : public ForMatchTest
{
protected:
    using Values = std::map<CellI*, CellI*>;
    using Facts = std::set<CellI*>;
    using Solutions = std::map<Values, Facts>;

    Solutions read(CellI& query)
    {
        auto matched = match(query);
        Solutions solutions;
        Facts projected;
        for (auto& result : *matched.results) {
            EXPECT_EQ(&result.__type__(), &std.MatchResult);
            EXPECT_EQ(&result[id.input], &query);
            Values bindings;
            for (auto& pair : result[id.bindings]) {
                EXPECT_EQ(&pair.__type__(), &std.KVPair);
                EXPECT_TRUE(bindings.emplace(&pair[id.key], &pair[id.value]).second);
            }
            Facts entries;
            for (auto& entry : result[id.entries]) {
                EXPECT_EQ(&entry.__type__(), &std.ToolEntry);
                EXPECT_TRUE(entries.insert(&entry[id.effect]).second);
                projected.insert(&entry);
            }
            EXPECT_TRUE(solutions.emplace(bindings, entries).second);
        }
        EXPECT_EQ(matched.entries->size(), projected.size());
        for (auto& entry : *matched.entries) EXPECT_EQ(projected.erase(&entry), 1);
        EXPECT_TRUE(projected.empty());
        return solutions;
    }
};

TEST_F(MatchResultTest, TypedGraphLinksTheOriginalInputKeyValueAndEntry)
{
    auto& fact = pair(_1_, _3_);
    auto& query = w.op.equal(w.op.const_(_1_), w.op.unknown_(capture));
    auto results = matchResults(query);
    ASSERT_EQ(results->size(), 1);
    EXPECT_EQ(&results->__type__(), &w.ListOf(std.MatchResult));
    auto& result = (*results)[id.first][id.value];
    EXPECT_EQ(&result.__type__(), &w.stdLib().getStruct("std::MatchResult"));
    std::set<CellI*> keys;
    for (auto& member : result.membersList()) {
        auto& key = member[id.key];
        EXPECT_TRUE(result.has(key));
        keys.insert(&key);
    }
    EXPECT_EQ(keys, (std::set<CellI*> { &id.input, &id.entries, &id.bindings }));
    EXPECT_EQ(&result[id.input], &query);
    EXPECT_EQ(&result[id.bindings].__type__(), &w.ListOf(std.KVPair));
    EXPECT_EQ(&result[id.entries].__type__(), &w.ListOf(std.ToolEntry));
    auto& binding = result[id.bindings][id.first][id.value];
    EXPECT_EQ(&binding[id.key], &query[id.rhs][id.value]);
    EXPECT_EQ(&binding[id.value], &_3_);
    auto flat = matchEntries(query, DescriptionKind::knowledge);
    auto& entry = result[id.entries][id.first][id.value];
    EXPECT_EQ(&entry, &(*flat)[id.first][id.value]);
    EXPECT_EQ(&entry[id.effect], &fact);
    EXPECT_FALSE(capture.has(id.value));
}

TEST_F(MatchResultTest, KeepsAllValuesAndOnlyTheirOwnCompleteProofs)
{
    auto& a = w.ast;
    auto& first = pair(_1_, _3_);
    auto& second = pair(_1_, _4_);
    pair(_1_, _5_);
    auto& third = pair(_3_, _2_);
    auto& fourth = pair(_4_, _2_);
    auto& x = a.unknown_(capture);
    auto& block = compiler.compileAsPrompt(a.block(a.equal(a._(_1_), x), a.equal(x, a._(_2_))));
    EXPECT_EQ(read(block), (Solutions {
        { { { &capture, &_3_ } }, { &first, &third } },
        { { { &capture, &_4_ } }, { &second, &fourth } } }));
    auto results = matchResults(block);
    for (auto& result : *results) {
        auto& entries = result[id.entries];
        EXPECT_EQ(&entries[id.first][id.value][id.effect][id.lhs][id.value], &_1_);
        EXPECT_EQ(&entries[id.last][id.value][id.effect][id.rhs][id.value], &_2_);
    }
}

TEST_F(MatchResultTest, TwoSameNamedUnknownsPreserveCorrelatedPairs)
{
    Object other(w, std.Number, "x");
    auto& first = pair(_1_, _2_);
    auto& second = pair(_2_, _1_);
    auto& query = w.op.equal(w.op.unknown_(capture), w.op.unknown_(other));
    EXPECT_EQ(read(query), (Solutions {
        { { { &capture, &_1_ }, { &other, &_2_ } }, { &first } },
        { { { &capture, &_2_ }, { &other, &_1_ } }, { &second } } }));
    auto& repeated = w.op.equal(w.op.unknown_(capture), w.op.unknown_(capture));
    EXPECT_TRUE(read(repeated).empty());
    auto& same = pair(_2_, _2_);
    EXPECT_EQ(read(repeated), (Solutions { { { { &capture, &_2_ } }, { &same } } }));
}

TEST_F(MatchResultTest, ExactAndWildcardMatchesDoNotInventBindings)
{
    auto& fact = pair(_1_, _2_);
    EXPECT_EQ(read(fact), (Solutions { { {}, { &fact } } }));
    Object any(w, std.Number, "any");
    auto& pattern = w.op.equal(w.op.const_(_1_), w.op.unknown_(any));
    addPrompt(pattern);
    auto& query = w.op.equal(w.op.const_(_1_), w.op.unknown_(capture));
    EXPECT_EQ(read(query), (Solutions {
        { {}, { &pattern } }, { { { &capture, &_2_ } }, { &fact } } }));
    EXPECT_TRUE(read(w.op.equal(w.op.const_(_3_), w.op.unknown_(capture))).empty());
}

TEST_F(MatchResultTest, ConvergingProofsShareOneAssignmentAndKeepDistinctEntries)
{
    auto& a = w.ast;
    Object any(w, std.Number, "any");
    auto& pattern = compiler.compileAsPrompt(a.equal(a._(_1_), a.unknown_(any)));
    addPrompt(pattern);
    auto& first = pair(_1_, _3_);
    auto& last = pair(_2_, _3_);
    auto& x = a.unknown_(capture);
    auto& condition = a.equal(a._(_2_), x);
    auto& block = compiler.compileAsPrompt(a.block(a.equal(a._(_1_), x), condition, condition));
    EXPECT_EQ(read(block), (Solutions { { { { &capture, &_3_ } }, { &pattern, &first, &last } } }));
}

TEST_F(MatchResultTest, AHeaderCanProveMultipleSolutionsWithoutLeakingLocals)
{
    auto& a = w.ast;
    auto& one = header({ &_1_ });
    auto& both = header({ &_1_, &_2_ });
    auto& inner = headerFor(target, { &_3_ });
    pair(_1_, _4_);
    pair(_1_, _5_);
    pair(_2_, _5_);
    pair(_3_, _4_);
    pair(_3_, _5_);
    auto& x = a.var_("x");
    auto& unknown = a.unknown_(capture);
    auto& query = compiler.compileAsPrompt(a.for_(x).in(a._(source))(a.block(
        a.for_(x).in(a._(target))(a.equal(x, unknown)), a.equal(x, unknown))));
    EXPECT_EQ(read(query), (Solutions {
        { { { &capture, &_4_ } }, { &one } },
        { { { &capture, &_5_ } }, { &one, &both } } }));
    EXPECT_EQ(read(inner), (Solutions { { {}, { &inner } } }));
    EXPECT_FALSE(capture.has(id.value));
}

TEST_F(MatchResultTest, ReservedTokensCanBeBindingKeysAndValues)
{
    auto& first = pair(id.op, id.type);
    auto& second = pair(id.__type__, id.type);
    auto& query = w.op.equal(w.op.unknown_(id.__type__), w.op.const_(id.type));
    EXPECT_EQ(read(query), (Solutions {
        { { { &id.__type__, &id.op } }, { &first } },
        { { { &id.__type__, &id.__type__ } }, { &second } } }));
}

TEST_F(MatchResultTest, RepeatedSearchesOwnOnlyResultCellsAndReleaseThem)
{
    auto& first = pair(_1_, _2_);
    auto& query = w.op.equal(w.op.const_(_1_), w.op.unknown_(capture));
    auto earlier = matchResults(query);
    pair(_1_, _3_);
    auto check = [&] {
        auto current = match(query);
        EXPECT_EQ(current.results->size(), 2);
        EXPECT_EQ(current.entries->size(), 2);
        EXPECT_NE(&(*earlier)[id.first][id.value], &(*current.results)[id.first][id.value]);
    };
    check();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) check();
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    EXPECT_EQ(earlier->size(), 1);
    EXPECT_EQ(&(*earlier)[id.first][id.value][id.bindings][id.first][id.value][id.value], &_2_);
    earlier.reset();
    EXPECT_EQ(matches(first), (Facts { &first }));
    EXPECT_EQ(&query[id.rhs][id.value], &capture);
}

TEST_F(ToolFinderTest, SerializeUsesRegisteredKnowledgeKey)
{
    Object x(w, std.Number, "X");
    auto& fact = w.op.equal(w.op.unknown_(x), w.op.const_(id.op));
    addPrompt(fact);
    auto& stored = (*this)[id.knowledge][id.first][id.value][id.key];
    auto& expected = w.list(id.op, id.type, std.op.Equal, id.lhs, id.op, id.variable,
        id.rhs, id.op, id.value, id.op, id.op);
    std::unique_ptr<List> serialized(&serializeEffect(fact));
    for (auto* key : { &stored, static_cast<CellI*>(serialized.get()) }) {
        ASSERT_EQ(&(*key)[id.size], &expected[id.size]);
        auto actual = key->begin();
        for (auto& token : expected) {
            EXPECT_EQ(&*actual, &token);
            ++actual;
        }
    }
}

TEST_F(ToolFinderTest, BoundParameterSerializesAsRegisteredValue)
{
    auto& parameter = w.ast.parameter(id.lhs);
    parameter.set(id.value, w.op.const_(_3_));
    auto& fact = w.op.equal(parameter, w.op.const_(_1_));
    auto& expected = w.list(id.op, id.type, std.op.Equal, id.lhs, id.op, id.value, _3_,
        id.rhs, id.op, id.value, _1_);

    std::unique_ptr<List> serialized(&serializeEffect(fact));
    addPrompt(fact);
    auto& knowledge = static_cast<TrieMap&>((*this)[id.knowledge]);
    ASSERT_TRUE(knowledge.hasKey(expected));
    ASSERT_TRUE(knowledge.hasKey(*serialized));
    EXPECT_EQ(&knowledge.getValue(*serialized)[id.effect], &fact);
}

TEST_F(ToolFinderTest, LibraryIndexesAreTraversableCells)
{
    auto& library = w.stdLib();
    bool declaresFinder = false;
    for (auto& field : library.membersList()) {
        if (&field[id.key] == &id.toolFinder) {
            declaresFinder = true;
        }
    }
    ASSERT_TRUE(declaresFinder);
    ASSERT_TRUE(library.has(id.toolFinder));
    CellI& finder = library[id.toolFinder];
    EXPECT_EQ(&finder, &library.toolFinder());
    EXPECT_EQ(&finder.__type__(), &std.ToolFinder);
    ASSERT_TRUE(finder.has(id.tools));
    EXPECT_TRUE(finder[id.tools].has(id.first));

    int indexes = 0;
    for (auto& field : finder.membersList()) {
        auto& name = field[id.key];
        if (&name == &id.tools) {
            continue;
        }
        SCOPED_TRACE(name.label());
        auto kind = DescriptionKind::consequence;
        if (&name == &id.selfBuilders) {
            kind = DescriptionKind::selfBuilder;
        } else if (&name == &id.solvers) {
            kind = DescriptionKind::solver;
        } else if (&name == &id.knowledge) {
            kind = DescriptionKind::knowledge;
        }
        ASSERT_TRUE(finder.has(name));
        auto& index = finder[name];
        ASSERT_TRUE(index.isA(std.TrieMap));
        ASSERT_TRUE(index.has(id.rootNode));
        ASSERT_TRUE(index[id.list].isA(std.List));
        auto& root = index[id.rootNode];
        EXPECT_FALSE(root.has(id.parent));
        std::vector<CellI*> pending { &root };
        int terminals = 0;
        while (!pending.empty()) {
            auto* node = pending.back();
            pending.pop_back();
            ASSERT_EQ(&node->__type__(), &std.TrieMapNode);
            if (node->has(id.children)) {
                auto& children = (*node)[id.children];
                for (auto& member : children.membersList()) {
                    auto& key = member[id.key];
                    ASSERT_TRUE(children.has(key));
                    auto& child = children[key];
                    ASSERT_TRUE(child.has(id.parent));
                    EXPECT_EQ(&child[id.parent], node);
                    pending.push_back(&child);
                }
            }
            if (node->missing(id.data)) {
                continue;
            }
            auto& data = (*node)[id.data];
            ASSERT_TRUE(data.isA(std.ListNode));
            auto& pair = data[id.value];
            auto& entry = pair[id.value];
            ASSERT_EQ(&entry.__type__(), &std.ToolEntry);
            ASSERT_TRUE(entry.has(id.effect));
            std::unique_ptr<List> serialized(&library.toolFinder().serializeEffect(entry[id.effect], kind));
            ASSERT_EQ(&(*serialized)[id.size], &pair[id.key][id.size]);
            auto tokenIt = serialized->begin();
            auto* replay = &root;
            for (auto& token : pair[id.key]) {
                ASSERT_EQ(&*tokenIt, &token);
                ++tokenIt;
                ASSERT_TRUE(replay->has(id.children));
                auto& children = (*replay)[id.children];
                ASSERT_TRUE(children.has(token));
                replay = &children[token];
            }
            EXPECT_EQ(replay, node);
            if (&name == &id.solvers) {
                ASSERT_TRUE(entry.has(id.solver));
                EXPECT_TRUE(entry[id.solver].has(id.first));
                for (auto& step : entry[id.solver]) {
                    EXPECT_TRUE(step.isA(std.List) || step.isA(std.op.BuilderNode));
                }
            } else if (&name != &id.knowledge) {
                ASSERT_TRUE(entry.has(id.tool));
                auto matches = library.toolFinder().matchEntries(entry[id.effect], kind);
                bool found = false;
                for (auto& match : *matches) {
                    if (&match == &entry) {
                        found = true;
                    }
                }
                EXPECT_TRUE(found) << entry[id.tool].label();
                ASSERT_TRUE(entry.has(id.builders));
                EXPECT_TRUE(entry[id.builders].has(id.first));
            }
            ++terminals;
        }
        if (&name != &id.knowledge) {
            EXPECT_GT(terminals, 0);
        }
        EXPECT_EQ(&index[id.size], &w.pools.numbers.get(terminals));
        EXPECT_EQ(&index[id.size], &index[id.list][id.size]);
        ++indexes;
    }
    EXPECT_EQ(indexes, 4);
}

TEST_F(ToolFinderTest, MatchReturnsRegisteredCellsWithoutActivation)
{
    auto& pixel = *new Object(w, w.arc.Color, "pixel");
    auto& get = w.op.get(w.op.unknown_(pixel), w.op.const_(id.green));
    auto& request = w.op.equal(get, w.op.const_(_5_));
    EXPECT_TRUE(matchEntries(request, DescriptionKind::consequence)->empty());
    add(std.op.Set);
    auto matches = matchEntries(request, DescriptionKind::consequence);
    ASSERT_EQ(matches->size(), 1);
    auto& entry = (*matches)[id.first][id.value];
    EXPECT_EQ(&entry[id.tool], &std.op.Set);
    EXPECT_TRUE(pixel.missing(id.green));
    auto same = matchEntries(entry[id.effect], DescriptionKind::consequence);
    ASSERT_EQ(same->size(), 1);
    EXPECT_EQ(&(*same)[id.first][id.value], &entry);

    auto& shared = std.op.Get[id.selfBuilders];
    add(std.op.Get);
    EXPECT_EQ(&std.op.Get[id.selfBuilders], &shared);
    auto builders = matchEntries(get, DescriptionKind::selfBuilder);
    ASSERT_EQ(builders->size(), 1);
    EXPECT_EQ(&(*builders)[id.first][id.value][id.tool], &std.op.Get);
}

TEST_F(ToolFinderTest, MatchIncludesExactFactsAndCapturesWithoutGrowingTheIndex)
{
    Object x(w, std.Number, "X");
    Object pixel(w, w.arc.Color, "pixel");
    auto& get = w.op.get(w.op.const_(pixel), w.op.const_(id.green));
    auto& first = w.op.equal(get, w.op.const_(_3_));
    auto& second = w.op.equal(get, w.op.const_(_5_));
    auto& query = w.op.equal(get, w.op.unknown_(x));
    addPrompt(first);
    addPrompt(second);
    auto one = matchEntries(first, DescriptionKind::knowledge);
    ASSERT_EQ(one->size(), 1);
    EXPECT_EQ(&(*one)[id.first][id.value][id.effect], &first);
    auto match = [&] {
        auto entries = matchEntries(query, DescriptionKind::knowledge);
        ASSERT_EQ(entries->size(), 2);
        std::set<CellI*> facts;
        for (auto& entry : *entries) {
            facts.insert(&entry[id.effect]);
        }
        EXPECT_EQ(facts, (std::set<CellI*> { &first, &second }));
    };
    match();
    const auto live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) {
        match();
    }
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    EXPECT_EQ(&(*this)[id.knowledge][id.size], &_2_);
}

TEST_F(ToolFinderTest, KnowledgeRetainsBothAPrefixAndItsExtension)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    auto header = [&](List& values) -> CellI& {
        return compiler.compileAsPrompt(w.ast.for_(w.ast.unknown_(x), values).in(w.ast._(container)));
    };
    auto& prefix = header(w.list(w.ast._(_3_)));
    auto& extended = header(w.list(w.ast._(_3_), w.ast._(_1_)));
    auto& prefixKey = serializeEffect(prefix);
    auto& extendedKey = serializeEffect(extended);
    auto& knowledge = static_cast<TrieMap&>((*this)[id.knowledge]);
    addPrompt(prefix);
    ASSERT_TRUE(knowledge.hasKey(prefixKey));
    auto& entry = knowledge.getValue(prefixKey);
    addPrompt(extended);
    addPrompt(prefix);
    ASSERT_EQ(knowledge.size(), 2);
    ASSERT_TRUE(knowledge.hasKey(extendedKey));
    EXPECT_EQ(&knowledge.getValue(prefixKey), &entry);
    EXPECT_EQ(&entry[id.effect], &prefix);
    EXPECT_EQ(&knowledge.getValue(extendedKey)[id.effect], &extended);
    auto prefixMatches = matchEntries(prefix, DescriptionKind::knowledge);
    ASSERT_EQ(prefixMatches->size(), 1);
    EXPECT_EQ(&(*prefixMatches)[id.first][id.value], &entry);
    auto& reordered = header(w.list(w.ast._(_1_), w.ast._(_3_)));
    EXPECT_TRUE(matchEntries(reordered, DescriptionKind::knowledge)->empty());
    CellI* node = &knowledge[id.rootNode];
    for (auto& token : prefixKey) {
        node = &(*node)[id.children][token];
    }
    EXPECT_TRUE(node->has(id.children));
    EXPECT_EQ(&(*node)[id.data][id.value][id.value], &entry);
}

TEST_F(ToolFinderTest, KnowledgeCapturesLiteralsThroughTrieChildren)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    auto& a = w.ast;
    auto contains = [&](CellI& item) -> CellI& {
        return compiler.compileAsPrompt(a.equal(a.call(a._(container), "contains")(id.value, item), a.true_()));
    };
    auto& query = contains(a.unknown_(x));
    EXPECT_TRUE(findBuildersForDescription(query, DescriptionKind::knowledge)->empty());
    addPrompt(contains(a._(_3_)));
    addPrompt(contains(a._(_1_)));
    addPrompt(contains(a._(_3_)));
    auto builders = findBuildersForDescription(query, DescriptionKind::knowledge);
    ASSERT_EQ(builders->size(), 2);
    std::set<CellI*> captures;
    for (auto& builder : *builders) {
        captures.insert(&builder[id.last][id.value][id.value]);
    }
    EXPECT_EQ(captures, (std::set<CellI*> { &_3_, &_1_ }));
    EXPECT_EQ(&(*this)[id.knowledge][id.size], &_2_);
}

TEST_F(ToolFinderTest, KnowledgeDistinguishesEscapedLiterals)
{
    Object x(w, std.String, "X");
    auto& query = w.op.equal(w.op.unknown_(x), w.op.const_(id.op));
    for (CellI* literal : { &id.op, &id.__type__, &id.type }) {
        addPrompt(w.op.equal(w.op.const_(*literal), w.op.const_(id.op)));
    }
    auto builders = findBuildersForDescription(query, DescriptionKind::knowledge);
    ASSERT_EQ(builders->size(), 3);
    std::set<CellI*> captures;
    for (auto& builder : *builders) {
        captures.insert(&builder[id.last][id.value][id.value]);
    }
    EXPECT_EQ(captures, (std::set<CellI*> { &id.op, &id.__type__, &id.type }));
}

TEST_F(ToolFinderTest, TemporaryKnowledgeReleasesIndexCells)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    auto& defaults = w.list(w.ast._(_3_), w.ast._(_1_));
    auto& header = compiler.compileAsPrompt(w.ast.for_(w.ast.unknown_(x), defaults).in(w.ast._(container)));
    auto useIndex = [&]() {
        ToolFinder local(w);
        local.addPrompt(header);
        local.addPrompt(header);
    };
    useIndex();
    const int live = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) {
        useIndex();
    }
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
}

TEST_F(ToolFinderTest, FailedPromptLeavesNoPartialPath)
{
    Compiler compiler(w);
    Set container(w, std.Number);
    Object x(w, std.Number, "X");
    auto& defaults = w.list(w.ast._(_3_), w.ast._(_1_));
    auto& header = compiler.compileAsPrompt(w.ast.for_(w.ast.unknown_(x), defaults).in(w.ast._(container)));
    header[id.values][id.last][id.value].erase(id.value);

    auto& knowledge = (*this)[id.knowledge];
    const int live = CellI::s_constructed - CellI::s_destructed;
    EXPECT_THROW(addPrompt(header), const char*);
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, live);
    EXPECT_EQ(&knowledge[id.size], &_0_);
    EXPECT_FALSE(knowledge[id.rootNode].has(id.children));
}

TEST_F(ToolFinderTest, DISABLED_FindConversionToolsFrom_set_To_set_equal)
{
    Set& exampleFrom1 = *new Set(w, w.std.Number, "exampleFrom1");
    exampleFrom1.add(_1_);
    exampleFrom1.add(_2_);
    exampleFrom1.add(_3_);

    Set& exampleTo1 = *new Set(w, w.std.Number, "exampleTo1");
    exampleTo1.add(_1_);
    exampleTo1.add(_2_);
    exampleTo1.add(_3_);

    Set& exampleFrom2 = *new Set(w, w.std.Number, "exampleFrom2");
    exampleFrom2.add(_1_);
    exampleFrom2.add(_3_);
    exampleFrom2.add(_6_);
    exampleFrom2.add(_7_);

    Set& exampleTo2 = *new Set(w, w.std.Number, "exampleTo2");
    exampleTo2.add(_1_);
    exampleTo2.add(_3_);
    exampleTo2.add(_6_);
    exampleTo2.add(_7_);

    Set& exampleFrom3 = *new Set(w, w.std.Number, "exampleFrom3");
    exampleFrom3.add(_0_);
    exampleFrom3.add(_4_);
    exampleFrom3.add(_1_);
    exampleFrom3.add(_8_);

    Set& exampleTo3 = *new Set(w, w.std.Number, "exampleTo3");
    exampleTo3.add(_0_);
    exampleTo3.add(_4_);
    exampleTo3.add(_1_);
    exampleTo3.add(_8_);

    Map& examplePairs = *new Map(w, w.std.Cell, w.std.Cell, "examplePairs");
    examplePairs.add(exampleFrom1, exampleTo1);
    examplePairs.add(exampleFrom2, exampleTo2);
    examplePairs.add(exampleFrom3, exampleTo3);

    Set& testFrom1 = *new Set(w, w.std.Number, "testFrom1");
    testFrom1.add(_0_);
    testFrom1.add(_2_);
    testFrom1.add(_4_);
    testFrom1.add(_6_);

    Set& testTo1 = *new Set(w, w.std.Number, "testTo1");
    testTo1.add(_0_);
    testTo1.add(_2_);
    testTo1.add(_4_);
    testTo1.add(_6_);

    Map& testPairs = *new Map(w, w.std.Cell, w.std.Cell, "testPairs");
    testPairs.add(exampleFrom1, exampleTo1);

    SetPairsHelper setPairsHelper(w, examplePairs, testPairs);
    List result(w, w.std.Cell);
//    spdlog::get("toolFinderConversion")->set_level(spdlog::level::trace);
    w.stdLib().toolFinder().findConversionToolsByContainer2(setPairsHelper.m_localContext, setPairsHelper.m_examplePairs, result);

    CellI& conversionTools = w.stdLib().toolFinder().findConversionTools(exampleFrom1, exampleTo1);
    EXPECT_EQ(&conversionTools[id.size], &_1_);
    for (CellI& conversionToolKV : conversionTools) {
        Object& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
        conversionToolFn.createSelfStack({ "exampleFrom1", exampleFrom1 });
        conversionToolFn();
        CellI& result = conversionToolFn[id.value];
        if (&result != &exampleTo1) {
            printAs.value(conversionToolFn);
        }
        EXPECT_EQ(&result, &exampleTo1);
    }
}

TEST_F(ToolFinderTest, DISABLED_FindConversionToolsFrom_set_To_set_plus_one)
{
    Set& exampleFrom1 = *new Set(w, w.std.Number, "exampleFrom1");
    exampleFrom1.add(_1_);
    exampleFrom1.add(_2_);
    exampleFrom1.add(_3_);

    Set& exampleTo1 = *new Set(w, w.std.Number, "exampleTo1");
    exampleTo1.add(_2_);
    exampleTo1.add(_3_);
    exampleTo1.add(_4_);

    Set& exampleFrom2 = *new Set(w, w.std.Number, "exampleFrom2");
    exampleFrom2.add(_1_);
    exampleFrom2.add(_3_);
    exampleFrom2.add(_6_);
    exampleFrom2.add(_7_);

    Set& exampleTo2 = *new Set(w, w.std.Number, "exampleTo2");
    exampleTo2.add(_2_);
    exampleTo2.add(_4_);
    exampleTo2.add(_7_);
    exampleTo2.add(_8_);

    Set& exampleFrom3 = *new Set(w, w.std.Number, "exampleFrom3");
    exampleFrom3.add(_0_);
    exampleFrom3.add(_4_);
    exampleFrom3.add(_1_);
    exampleFrom3.add(_8_);

    Set& exampleTo3 = *new Set(w, w.std.Number, "exampleTo3");
    exampleTo3.add(_1_);
    exampleTo3.add(_5_);
    exampleTo3.add(_2_);
    exampleTo3.add(_9_);

    Map& examplePairs = *new Map(w, w.std.Cell, w.std.Cell, "examplePairs");
    examplePairs.add(exampleFrom1, exampleTo1);
    examplePairs.add(exampleFrom2, exampleTo2);
    examplePairs.add(exampleFrom3, exampleTo3);

    Set& testFrom1 = *new Set(w, w.std.Number, "testFrom1");
    testFrom1.add(_0_);
    testFrom1.add(_2_);
    testFrom1.add(_4_);
    testFrom1.add(_6_);

    Set& testTo1 = *new Set(w, w.std.Number, "testTo1");
    testTo1.add(_1_);
    testTo1.add(_3_);
    testTo1.add(_5_);
    testTo1.add(_7_);

    Map& testPairs = *new Map(w, w.std.Cell, w.std.Cell, "testPairs");
    testPairs.add(exampleFrom1, exampleTo1);

    SetPairsHelper setPairsHelper(w, examplePairs, testPairs);
    List result(w, w.std.Cell);
    w.stdLib().toolFinder().findConversionToolsByContainer2(setPairsHelper.m_localContext, setPairsHelper.m_examplePairs, result);

    CellI& conversionTools = w.stdLib().toolFinder().findConversionTools(exampleFrom1, exampleTo1);
    EXPECT_EQ(&conversionTools[id.size], &_1_);
    for (CellI& conversionToolKV : conversionTools) {
        Object& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
        conversionToolFn.createSelfStack({ "exampleFrom1", exampleFrom1 });
        conversionToolFn();
        CellI& result = conversionToolFn[id.value];
        if (&result != &exampleTo1) {
            printAs.value(conversionToolFn);
        }
        EXPECT_EQ(&result, &exampleTo1);
    }
    std::cout << "";
}

TEST_F(ToolFinderTest, FindConversionToolsFrom_2_To_4_)
{
    CellI& from = _2_;
    CellI& to   = _4_;

    CellI& conversionTools = w.stdLib().toolFinder().findConversionTools(from, to);
    EXPECT_EQ(&conversionTools[id.size], &_7_);
    for (CellI& conversionToolKV : conversionTools)
    {
        Object& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
        conversionToolFn.createSelfStack({ "from", from });
        conversionToolFn();
        CellI& result = conversionToolFn[id.value];
        if (&result != &to) {
            std::cerr << "ERROR" << std::endl;
            printAs.value(conversionToolFn);
        }
        EXPECT_EQ(&result, &to);
    }
}

TEST_F(ToolFinderTest, FindConversionToolsFrom_false_To_true)
{
    CellI& from = false_;
    CellI& to   = true_;

    CellI& conversionTools = w.stdLib().toolFinder().findConversionTools(from, to);
    EXPECT_EQ(&conversionTools[id.size], &_3_);
    for (CellI& conversionToolKV : conversionTools) {
        Object& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
        conversionToolFn.createSelfStack({ "from", from });
        conversionToolFn();
        CellI& result = conversionToolFn[id.value];
        if (&result != &to) {
            printAs.value(conversionToolFn);
        }
        EXPECT_EQ(&result, &to);
    }
}

TEST_F(ToolFinderTest, FindConversionToolsFrom_true_To_false)
{
    CellI& from = true_;
    CellI& to   = false_;

    CellI& conversionTools = w.stdLib().toolFinder().findConversionTools(from, to);
    EXPECT_EQ(&conversionTools[id.size], &_3_);
    for (CellI& conversionToolKV : conversionTools) {
        Object& conversionToolFn = static_cast<Object&>(conversionToolKV[id.value]);
        conversionToolFn.createSelfStack({ "from", from });
        conversionToolFn();
        CellI& result = conversionToolFn[id.value];
        if (&result != &to) {
            printAs.value(conversionToolFn);
        }
        EXPECT_EQ(&result, &to);
    }
}

TEST_F(ToolFinderTest, FindPatternContinuations)
{
    spdlog::get("toolFinder")->set_level(spdlog::level::off);
    spdlog::get("toolFinderConversion")->set_level(spdlog::level::off);
    spdlog::get("toolFinderLookup")->set_level(spdlog::level::off);
    spdlog::get("toolFinderExplore")->set_level(spdlog::level::off);
    spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::off);

    testPatternContinuation({ &_1_, &_2_, &_3_ });
    testPatternContinuation({ &_1_, &_2_, &_4_ });
    testPatternContinuation({ &_8_, &_4_, &_2_ });
    testPatternContinuation({ &_1_, &_3_, &_9_ });
    testPatternContinuation({ &_1_, &_3_, &_5_ });
    testPatternContinuation({ &_4_, &_4_, &_4_ });
    testPatternContinuation({ &_1_, &_2_, &_1_, &_2_ });
    std::cout << "";
}

#ifdef _WIN32
#include "Windows.h"
#endif

int main(int argc, char** argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    CellTest::createWorld([]() {
        World::Logger::createLogger("edge");
        World::Logger::createLogger("shapeCorners");
        World::Logger::createLogger("shapeRelations");
        World::Logger::createLogger("shapeIdGrid");
        World::Logger::createLogger("grid");

        spdlog::get("cells")->set_level(spdlog::level::trace);
        spdlog::get("compileStruct")->set_level(spdlog::level::off);
        spdlog::get("compiledSymbols")->set_level(spdlog::level::off);
        spdlog::get("toolFinder")->set_level(spdlog::level::trace);
        spdlog::get("toolFinderConversion")->set_level(spdlog::level::debug);
        spdlog::get("toolFinderLookup")->set_level(spdlog::level::off);
        spdlog::get("toolFinderExplore")->set_level(spdlog::level::debug);
        spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::off);
        spdlog::get("edge")->set_level(spdlog::level::off);
        spdlog::get("shapeCorners")->set_level(spdlog::level::off);
        spdlog::get("shapeIdGrid")->set_level(spdlog::level::off);
        spdlog::get("grid")->set_level(spdlog::level::trace);
        spdlog::get("shapeRelations")->set_level(spdlog::level::off);
    });
    ::testing::InitGoogleTest(&argc, argv);
    int ret = RUN_ALL_TESTS();
    DEBUG(cells, "Constructed: {}, destructed: {}, live: {}", CellI::s_constructed, CellI::s_destructed, CellI::s_constructed - CellI::s_destructed);
    CellTest::freeWorld();

    return ret;
}
