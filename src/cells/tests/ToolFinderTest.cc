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
