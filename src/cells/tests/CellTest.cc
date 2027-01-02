#include "CellTestBase.h"

#include <fstream>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "Config.h"
#include "arc/Grid.h"
#include "arc/Task.h"
#include "arc/hybridcells/Grid.h"
#include "cells/Cells.h"
#include "cells/Compiler.h"
#include "cells/OpActivator.h"
#include "cells/OpTraversal.h"
#include "tui/App.h"

#define SPDLOG_ACTIVE_LEVEL SPDLOG_LEVEL_TRACE
#include "util/Log.h"

namespace fs = std::filesystem;
using nlohmann::json;
using namespace infocell;
using namespace infocell::cells;

using infocell::cells::test::CellTest;
namespace nativearc = infocell::arc::native;
namespace hybridarc = infocell::cells::arc;

// TODO
// inline methods
// type checking
// remove .label() from CellI

TEST_F(CellTest, Traits)
{
    auto& ListOfNumbers = getStruct(w.templateId("std::List", id.valueType, std.Number));
    Object listOfNumbers(w, ListOfNumbers, w.name("constructor"), "listOfNumbers");
    listOfNumbers.method(w.name("add"), { id.value, _1_ });
    listOfNumbers.method(w.name("add"), { id.value, _2_ });
    listOfNumbers.method(w.name("add"), { id.value, _3_ });

    Object& iterator = static_cast<Object&>(listOfNumbers.method(w.name("iterator")));
    EXPECT_TRUE(iterator.has(id.list));
    EXPECT_FALSE(iterator.has("node"));

    EXPECT_EQ(&iterator.method(w.name("isContainerEmpty")), &std.Boolean.false_);
    EXPECT_TRUE(iterator.has(id.list));
    EXPECT_FALSE(iterator.has("node"));

    iterator.method(w.name("goToFirstNode"));
    EXPECT_TRUE(iterator.has("node"));
    EXPECT_EQ(&iterator["node"], &listOfNumbers[id.first]);

    EXPECT_EQ(&iterator.method(w.name("getCurrentNodeValue")), &_1_);
    EXPECT_EQ(&iterator.method(w.name("hasNextNode")), &std.Boolean.true_);
    iterator.method(w.name("goToNextNode"));
    EXPECT_EQ(&iterator["node"], &listOfNumbers[id.first][id.next]);

    EXPECT_EQ(&iterator.method(w.name("getCurrentNodeValue")), &_2_);
    EXPECT_EQ(&iterator.method(w.name("hasNextNode")), &std.Boolean.true_);
    iterator.method(w.name("goToNextNode"));
    EXPECT_EQ(&iterator["node"], &listOfNumbers[id.first][id.next][id.next]);

    EXPECT_EQ(&iterator.method(w.name("getCurrentNodeValue")), &_3_);
    EXPECT_EQ(&iterator.method(w.name("hasNextNode")), &std.Boolean.false_);
}

TEST_F(CellTest, TraitsInLoop)
{
    auto& ListOfNumbers = getStruct(w.templateId("std::List", id.valueType, std.Number));
    Object listOfNumbers(w, ListOfNumbers, w.name("constructor"), "listOfNumbers");
    listOfNumbers.method(w.name("add"), { id.value, _1_ });
    listOfNumbers.method(w.name("add"), { id.value, _2_ });
    listOfNumbers.method(w.name("add"), { id.value, _3_ });

    Object& iterator = static_cast<Object&>(listOfNumbers.method(w.name("iterator")));

    int i = 1;
    if (&iterator.method(w.name("isContainerEmpty")) == &std.Boolean.false_) {
        iterator.method(w.name("goToFirstNode"));
        do {
            Object& value = static_cast<Object&>(iterator.method(w.name("getCurrentNodeValue")));
            EXPECT_EQ(&value, &toCellNumber(i));
            if (&iterator.method(w.name("hasNextNode")) == &std.Boolean.true_) {
                iterator.method(w.name("goToNextNode"));
                i++;
            } else {
                break;
            }
        } while (true);
    }
}

TEST_F(CellTest, ForLoop)
{
    Object colorObj(w, test.Color);
    auto& listOfStrings = getStruct(w.templateId("std::List", id.valueType, std.Number));
    Object membersNames(w, listOfStrings, w.name("constructor"), "listOfStrings");
    membersNames.method(w.name("add"), { id.value, w.name("red") });
    membersNames.method(w.name("add"), { id.value, w.name("green") });
    membersNames.method(w.name("add"), { id.value, w.name("blue") });

    class ForLoopAst : public AstHelper
    {
    public:
        Base* astPtr = nullptr;
        ForLoopAst(World& w, Object& colorObj, Object& membersNames) :
            AstHelper(w)
        {
            astPtr = &for_("memberName").in(_(membersNames))(set(_(colorObj), *var_("memberName"), _(_1_)));
        }
    } forLoopAst(w, colorObj, membersNames);

    class ForLoopTestLib : public Library
    {
    public:
        ForLoopTestLib(World& w, Ast::Scope& parentScope, Ast::Base& forLoop) :
            Library(w, parentScope, "forLoopTest")
        {
            auto& forLoopTestScope = parentScope.add<Ast::Scope>("forLoopTest");
            auto& forLoopTestFunction = forLoopTestScope.add<Ast::Function>("forLoopTestFunction");
            forLoopTestFunction.instructions(forLoop);
        }
    };

    Ast::Scope rootScope(w, "root");
    Compiler compiler(w);

    ForLoopTestLib forLoopTestLib(w, rootScope, *forLoopAst.astPtr);
    forLoopTestLib.include(testLib);

    compiler.compile(forLoopTestLib);

    auto& forLoopTestFn = forLoopTestLib.getFunction("forLoopTest::forLoopTestFunction");
    forLoopTestFn.createSelfStack();

    EXPECT_FALSE(colorObj.has("red"));
    EXPECT_FALSE(colorObj.has("green"));
    EXPECT_FALSE(colorObj.has("blue"));

    printAs.value(forLoopTestFn);

    forLoopTestFn();

    EXPECT_TRUE(colorObj.has("red"));
    EXPECT_TRUE(colorObj.has("green"));
    EXPECT_TRUE(colorObj.has("blue"));
    Object::clearStack(forLoopTestFn);
}

TEST_F(CellTest, CompilerSmokeTest)
{
    TRACE(compiledSymbols, "All compiled symbols:");

    TRACE(compiledSymbols, "  structs:");
    for (CellI& kv : testLib.structs()[id.list]) {
        TRACE(compiledSymbols, "    {}", kv[id.key].label());
    }

    TRACE(compiledSymbols, "  functions:");
    for (CellI& kv : testLib.functions()[id.list]) {
        TRACE(compiledSymbols, "    {} : {}", kv[id.key].label(), kv[id.value].label());
    }

    TRACE(compiledSymbols, "  variables:");
    for (CellI& kv : testLib.variables()[id.list]) {
        TRACE(compiledSymbols, "    {} : {}", kv[id.key].label(), kv[id.value].label());
    }

    Object testStruct(w, w.getStruct("std::Struct"), w.name("constructor"), "testStruct");
    Object testRecursiveStruct(w, w.getStruct("std::Struct"), w.name("constructorWithRecursiveType"), "testRecursiveStruct");

    Object testIndex(w, w.getStruct("std::Index"), w.name("constructor"), "testIndex");
    testIndex.method(w.name("insert"), { "key", _1_ }, { "value", _2_ });
}

TEST_F(CellTest, StringSplit)
{
    const std::string inputStr = "std::Cell";
    std::vector<std::string> sliced;
    splitNamespacedString(sliced, inputStr);
    EXPECT_EQ(sliced.size(), 2);
    EXPECT_EQ(sliced[0], "std");
    EXPECT_EQ(sliced[1], "Cell");
}

TEST_F(CellTest, StringSplitWithExtraPostfix)
{
    const std::string inputStr = "std::Cell::";
    std::vector<std::string> sliced;
    splitNamespacedString(sliced, inputStr);
    EXPECT_EQ(sliced.size(), 3);
    EXPECT_EQ(sliced[0], "std");
    EXPECT_EQ(sliced[1], "Cell");
    EXPECT_EQ(sliced[2], "");
}

TEST_F(CellTest, StringSplitWithExtraPrefix)
{
    const std::string inputStr = "::std::Cell";
    std::vector<std::string> sliced;
    splitNamespacedString(sliced, inputStr);
    EXPECT_EQ(sliced.size(), 3);
    EXPECT_EQ(sliced[0], "");
    EXPECT_EQ(sliced[1], "std");
    EXPECT_EQ(sliced[2], "Cell");
}

TEST_F(CellTest, StringSplitWithExtraChar)
{
    const std::string inputStr = ":::std::Cell";
    std::vector<std::string> sliced;
    splitNamespacedString(sliced, inputStr);
    EXPECT_EQ(sliced.size(), 3);
    EXPECT_EQ(sliced[0], "");
    EXPECT_EQ(sliced[1], ":std");
    EXPECT_EQ(sliced[2], "Cell");
}

// Given:   empty pixel
// Request: get(pixel, green) == 5
// Result:  set(pixel, green, 5)
TEST_F(CellTest, ToolFinderTestForSet)
{
    ToolFinder& toolFinder = *w.globalScope.m_toolFinder;
    Object& pixel          = *new Object(w, test.Color, "pixel");

    CellI& requestForSetGet = *new Object(w, std.op.Get);
    requestForSetGet.set(id.cell, op.unknown_(pixel));
    requestForSetGet.set(id.key, op.const_(id.green));

    CellI& requestForSet = *new Object(w, std.op.Equal, "pixel.get(green) == 5");
    requestForSet.set(id.lhs, requestForSetGet);
    requestForSet.set(id.rhs, op.const_(5));

    List& serializedEffect = toolFinder.serializeEffect(requestForSet);
    List& expectedIds = w.list(id.op, id.type, std.op.Equal,
                               id.lhs, id.op, id.push, id.op, id.type, std.op.Get,
                               id.cell, id.op, id.variable,
                               id.key, id.op, id.value, id.green, id.op, id.pop,
                               id.rhs, id.op, id.value, _5_);
    EXPECT_EQ(serializedEffect.size(), expectedIds.size());
    auto* expectedIdNodePtr = &expectedIds[id.first];
    for (auto& resultId : serializedEffect) {
        EXPECT_TRUE(expectedIdNodePtr != nullptr);
        if (expectedIdNodePtr) {
            auto& expectedId = (*expectedIdNodePtr)[id.value];
            EXPECT_EQ(&resultId, &expectedId);
            expectedIdNodePtr = expectedIdNodePtr->getNextOrNullptr();
        }
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;

    List& resultTools = toolFinder.findToolsByDescription(requestForSet, ToolFinder::DescriptionKind::consequence);

    EXPECT_EQ(resultTools.size(), 1);

    printAs.value(requestForSet, "request");
    if (resultTools.size() != 1) {
        for (auto& resultTool : resultTools) {
            if (&resultTool.__type__() == &std.op.Set) {
                printAs.value(resultTool, " result");
            }
        }
        return;
    }
    Object& resultTool = static_cast<Object&>(resultTools[id.first][id.value]);

    EXPECT_EQ(&resultTool.__type__(), &std.op.Set);
    EXPECT_EQ(&resultTool[id.state], &w.std.op.State.ready);
    EXPECT_EQ(&resultTool[id.cell].__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&resultTool[id.cell][id.value], &pixel);
    EXPECT_EQ(&resultTool[id.key].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.key][id.value], &id.green);
    EXPECT_EQ(&resultTool[id.value].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.value], &w._5_);

    EXPECT_TRUE(pixel.missing(id.green));
    resultTool();
    EXPECT_EQ(&pixel[id.green], &w._5_);
}

// Given:   pixel.color = 5
// Request: get(pixel, green)
// Result:  5, so we expect constant folding here
TEST_F(CellTest, ToolFinderTestForGet)
{
    ToolFinder& toolFinder = *w.globalScope.m_toolFinder;
    Object& pixel          = *new Object(w, test.Color, "pixel");
    pixel.set(id.green, w._5_);

    // test the get(pixel, green)
    CellI& requestForGet = *new Object(w, std.op.Get);
    requestForGet.set(id.cell, op.const_(pixel));
    requestForGet.set(id.key, op.const_(id.green));

    List& serializedEffect = toolFinder.serializeEffect(requestForGet);
    List& expectedIds = w.list(id.op, id.type, std.op.Get,
                               id.cell, id.op, id.value, pixel,
                               id.key, id.op, id.value, id.green);
    EXPECT_EQ(serializedEffect.size(), expectedIds.size());
    auto* expectedIdNodePtr = &expectedIds[id.first];
    for (auto& resultId : serializedEffect) {
        EXPECT_TRUE(expectedIdNodePtr != nullptr);
        if (expectedIdNodePtr) {
            auto& expectedId = (*expectedIdNodePtr)[id.value];
            EXPECT_EQ(&resultId, &expectedId);
            expectedIdNodePtr = expectedIdNodePtr->getNextOrNullptr();
        }
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;

    List& resultTools = toolFinder.findToolsByDescription(requestForGet, ToolFinder::DescriptionKind::selfBuilder);

    EXPECT_EQ(resultTools.size(), 1);

    if (resultTools.size() != 1) {
        return;
    }
    Object& resultTool = static_cast<Object&>(resultTools[id.first][id.value]);

    EXPECT_EQ(&resultTool.__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.state], &w.std.op.State.ready);
    EXPECT_EQ(&resultTool[id.value], &w._5_);
    EXPECT_EQ(&resultTool[id.type], &w._5_.__type__());
    std::cout << "";
}

// Given:   empty pixel
//          theme.color = green
// Request: get(pixel, theme.color) == 5
// Result:  set(pixel, theme.color, 5)
TEST_F(CellTest, ToolFinderTestForGetInGet)
{
    ToolFinder& toolFinder = *w.globalScope.m_toolFinder;

    Object& pixel = *new Object(w, test.Color, "pixel");
    Index theme(w, "theme");
    theme.set(id.color, id.green);

    struct TestPrompt : public AstHelper
    {
        Base* astPtr = nullptr;
        TestPrompt(World& w, TestSyms& test, CellI& pixel, CellI& theme) :
            AstHelper(w)
        {
            astPtr = &equal(get(unknown_(pixel), const_(theme) / const_(id.color)), const_(5));
        }
    } testPrompt(w, test, pixel, theme);

    struct TestResponse : public AstHelper
    {
        Base* astPtr = nullptr;
        TestResponse(World& w, CellI& pixel, CellI& theme) :
            AstHelper(w)
        {
            astPtr = &set(var_(pixel), const_(theme) / const_(id.color), const_(5));
        }
    } testResponse(w, pixel, theme);

    LibraryTester libraryTester(w, testLib);
    auto& prompt = libraryTester.compileAsPrompt(*testPrompt.astPtr);
    //    auto& testResponseFn = libraryTester.compile("getInGet", "response", *testResponse.astPtr);
    //    printAs.value(testRequestFn);

    List& serializedEffect = toolFinder.serializeEffect(prompt);
    List& expectedIds = w.list(id.op, id.type, std.op.Equal,
                               id.lhs, id.op, id.push, id.op, id.type, std.op.Get,
                               id.cell, id.op, id.variable,
                               id.key, id.op, id.push, id.op, id.type, std.op.Get,
                               id.cell, id.op, id.value, theme,
                               id.key, id.op, id.value, id.color, id.op, id.pop, id.op, id.pop,
                               id.rhs, id.op, id.value, _5_);
    EXPECT_EQ(serializedEffect.size(), expectedIds.size());
    auto* expectedIdNodePtr = &expectedIds[id.first];
    for (auto& resultId : serializedEffect) {
        EXPECT_TRUE(expectedIdNodePtr != nullptr);
        if (expectedIdNodePtr) {
            auto& expectedId = (*expectedIdNodePtr)[id.value];
            EXPECT_EQ(&resultId, &expectedId);
            expectedIdNodePtr = expectedIdNodePtr->getNextOrNullptr();
        }
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;

    List& resultTools = toolFinder.findToolsByDescription(prompt, ToolFinder::DescriptionKind::consequence);

    EXPECT_EQ(resultTools.size(), 1);

    printAs.value(prompt, "prompt");
    if (resultTools.size() != 1) {
        for (auto& resultTool : resultTools) {
            if (&resultTool.__type__() == &std.op.Set) {
                printAs.value(resultTool, " result");
            }
        }
        return;
    }
    Object& resultTool = static_cast<Object&>(resultTools[id.first][id.value]);

    EXPECT_EQ(&resultTool.__type__(), &std.op.Set);
    EXPECT_EQ(&resultTool[id.state], &w.std.op.State.ready);
    EXPECT_EQ(&resultTool[id.cell].__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&resultTool[id.cell][id.value], &pixel);
    EXPECT_EQ(&resultTool[id.key].__type__(), &std.op.Get);
    EXPECT_EQ(&resultTool[id.key][id.cell].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.key][id.cell][id.value], &theme);
    EXPECT_EQ(&resultTool[id.key][id.key].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.key][id.key][id.value], &id.color);
    EXPECT_EQ(&resultTool[id.value].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.value], &w._5_);

    EXPECT_TRUE(pixel.missing(id.green));
    resultTool();
    EXPECT_EQ(&pixel[id.green], &w._5_);

    std::cout << "";
}


TEST_F(CellTest, ToolFinderTestForMathAdd)
{
    ToolFinder& toolFinder = *w.globalScope.m_toolFinder;

    struct RequestHelper : public AstHelper { RequestHelper(World& w) : AstHelper(w) { }

        Object& x = *new Object(w, std.Number, "X");
        // test x + 2 = 4
        Base& ast = equal(add(unknown_(x) / const_(id.value), const_(_2_)), const_(_4_));

    } testRequest(w);

    LibraryTester libraryTester(w, testLib);
    auto& testRequestFn = libraryTester.compileAsPrompt(testRequest.ast);

    List& serializedEffect   = toolFinder.serializeEffect(testRequestFn);
    List& expectedIds = w.list(id.op, id.type, std.op.Equal,
                               id.lhs, id.op, id.push, id.op, id.type, std.op.Add,
                               id.lhs, id.op, id.push, id.op, id.type, std.op.Get,
                               id.cell, id.op, id.variable,
                               id.key, id.op, id.value, id.value, id.op, id.pop,
                               id.rhs, id.op, id.value, _2_, id.op, id.pop,
                               id.rhs, id.op, id.value, _4_);
    EXPECT_EQ(serializedEffect.size(), expectedIds.size());
    auto* expectedIdNodePtr = &expectedIds[id.first];
    for (auto& resultId : serializedEffect) {
        EXPECT_TRUE(expectedIdNodePtr != nullptr);
        if (expectedIdNodePtr) {
            auto& expectedId = (*expectedIdNodePtr)[id.value];
            EXPECT_EQ(&resultId, &expectedId);
            expectedIdNodePtr = expectedIdNodePtr->getNextOrNullptr();
        }
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;
//    EXPECT_EQ(ss.str(), "op type op::Call method op::Equal self op push op type op::Call method op::Add self op push op type op::Call method op::Get self op variable key value op pop other 2 op pop other 4 ");

    List* simplifiedFormsPtr = toolFinder.solve(testRequestFn);

    EXPECT_NE(simplifiedFormsPtr, nullptr);
    if (!simplifiedFormsPtr) {
        return;
    }

    CellI& simplifiedForm = (*simplifiedFormsPtr)[id.first][id.value];
    List& resultTools = toolFinder.findToolsByDescription(simplifiedForm, ToolFinder::DescriptionKind::consequence);

    EXPECT_EQ(resultTools.size(), 1);

    if (resultTools.size() != 1) {
        return;
    }
    CellI& resultTool = resultTools[id.first][id.value];

    // set(_(x), _(id.value), subtract(_(4), _(2)))
    EXPECT_EQ(&resultTool.__type__(), &std.op.Set);
    EXPECT_EQ(&resultTool[id.cell].__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&resultTool[id.cell][id.value], &testRequest.x);
    EXPECT_EQ(&resultTool[id.key].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.key][id.value], &id.value);
    EXPECT_EQ(&resultTool[id.value].__type__(), &std.op.Subtract);
    EXPECT_EQ(&resultTool[id.value][id.lhs].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.lhs][id.value], &_4_);
    EXPECT_EQ(&resultTool[id.value][id.rhs].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.rhs][id.value], &_2_);
}

// same as ToolFinderTestForMathAdd but testing  2 + x = 4 instead of x + 2 = 4
TEST_F(CellTest, ToolFinderTestForMathAddSymmetry)
{
    ToolFinder& toolFinder = *w.globalScope.m_toolFinder;


    struct RequestHelper : public AstHelper
    {
        RequestHelper(World& w) : AstHelper(w) { }

        Object& x = *new Object(w, std.Number, "X");
        // 2 + x = 4
        Base& ast = equal(add(const_(_2_), unknown_(x) / const_(id.value)), const_(_4_));

    } testRequest(w);

    LibraryTester libraryTester(w, testLib);
    auto& testRequestFn = libraryTester.compileAsPrompt(testRequest.ast);

    List& serializedEffect = toolFinder.serializeEffect(testRequestFn);
    List& expectedIds = w.list(id.op, id.type, std.op.Equal,
                               id.lhs, id.op, id.push, id.op, id.type, std.op.Add,
                               id.lhs, id.op, id.value, _2_,
                               id.rhs, id.op, id.push, id.op, id.type, std.op.Get,
                               id.cell, id.op, id.variable,
                               id.key, id.op, id.value, id.value, id.op, id.pop, id.op, id.pop,
                               id.rhs, id.op, id.value, _4_);
    EXPECT_EQ(serializedEffect.size(), expectedIds.size());
    auto* expectedIdNodePtr = &expectedIds[id.first];
    for (auto& resultId : serializedEffect) {
        EXPECT_TRUE(expectedIdNodePtr != nullptr);
        if (expectedIdNodePtr) {
            auto& expectedId = (*expectedIdNodePtr)[id.value];
            EXPECT_EQ(&resultId, &expectedId);
            expectedIdNodePtr = expectedIdNodePtr->getNextOrNullptr();
        }
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;
    List* simplifiedFormsPtr = toolFinder.solve(testRequestFn);

    EXPECT_NE(simplifiedFormsPtr, nullptr);
    if (!simplifiedFormsPtr) {
        return;
    }

    CellI& simplifiedForm = (*simplifiedFormsPtr)[id.first][id.value];
    List& resultTools = toolFinder.findToolsByDescription(simplifiedForm, ToolFinder::DescriptionKind::consequence);

    EXPECT_EQ(resultTools.size(), 1);

    if (resultTools.size() != 1) {
        return;
    }
    CellI& resultTool = resultTools[id.first][id.value];

    // set(_(x), _(id.value), subtract(_(4), _(2)))
    EXPECT_EQ(&resultTool.__type__(), &std.op.Set);
    EXPECT_EQ(&resultTool[id.cell].__type__(), &std.op.UnknownVar);
    EXPECT_EQ(&resultTool[id.cell][id.value], &testRequest.x);
    EXPECT_EQ(&resultTool[id.key].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.key][id.value], &id.value);
    EXPECT_EQ(&resultTool[id.value].__type__(), &std.op.Subtract);
    EXPECT_EQ(&resultTool[id.value][id.lhs].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.lhs][id.value], &_4_);
    EXPECT_EQ(&resultTool[id.value][id.rhs].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.value][id.rhs][id.value], &_2_);
    resultTool();
    std::cout << "";
}

// map<String, Number>.getValue("key1") == 111
//
// Given:   map: std::Map<String, Number> which is constructed and empty
// Request: map.getValue("key1") == 111
// Result:  map.add("key1", 111)
TEST_F(CellTest, ToolFinderTestForMap)
{
    ToolFinder& toolFinder = testLib.toolFinder();
    CellI& MapStruct       = getStruct(w.templateId("std::Map", id.keyType, std.String, id.valueType, std.Number));
    Object& mapObj         = *new Object(w, MapStruct, w.name("constructor"), "mapObj");
    Map& methodsMap        = static_cast<Map&>(MapStruct[id.methods]);
    Object& addFn          = static_cast<Object&>(methodsMap.getValue(w.name("add")));
    CellI& addFnParameters = addFn[id.parametersType];

    struct RequestHelper : public AstHelper
    {
        RequestHelper(World& w, CellI& mapObj) : AstHelper(w)
        {
            astPtr = &equal(call(_(mapObj), "getValue")(id.key, _("key1")), _(111));
        }

        Base* astPtr = nullptr;

    } testRequest(w, mapObj);

    LibraryTester libraryTester(w, testLib);
    auto& testRequestFn = libraryTester.compileAsPrompt(*testRequest.astPtr);
#if 0
    spdlog::get("toolFinder")->set_level(spdlog::level::trace);
    spdlog::get("toolFinderLookup")->set_level(spdlog::level::trace);
    spdlog::get("toolFinderExplore")->set_level(spdlog::level::trace);
    spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::trace);
    std::cout << toolFinder.printConsequenceNodesAsGrapviz() << std::endl;
#endif

    List& resultTools      = toolFinder.findToolsByDescription(testRequestFn, ToolFinder::DescriptionKind::consequence);
    List& serializedEffect = toolFinder.serializeEffect(testRequestFn);
    for (auto& resultId : serializedEffect) {
        std::cout << resultId.label() << " ";
    }
    std::cout << std::endl;
    CellI& resultTool = resultTools[id.first][id.value];
    printAs.value(resultTool);

#if 0
    spdlog::get("toolFinder")->set_level(spdlog::level::off);
    spdlog::get("toolFinderLookup")->set_level(spdlog::level::off);
    spdlog::get("toolFinderExplore")->set_level(spdlog::level::debug);
    spdlog::get("toolFinderGraphviz")->set_level(spdlog::level::off);
#endif

    EXPECT_EQ(resultTools.size(), 1);
    EXPECT_EQ(&resultTool.__type__(), &std.op.Call);
    EXPECT_EQ(&resultTool[id.method].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.method][id.value], &addFn);
    EXPECT_TRUE(resultTool.has(id.parameters));
    EXPECT_TRUE(resultTool[id.parameters].has(id.self));
    EXPECT_EQ(&resultTool[id.parameters][id.self].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.parameters][id.self][id.value], &mapObj);
    EXPECT_TRUE(resultTool[id.parameters].has(id.key));
    EXPECT_EQ(&resultTool[id.parameters][id.key].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.parameters][id.key][id.value], &w.name("key1"));
    EXPECT_TRUE(resultTool[id.parameters].has(id.value));
    EXPECT_EQ(&resultTool[id.parameters][id.value].__type__(), &std.op.ConstVar);
    EXPECT_EQ(&resultTool[id.parameters][id.value][id.value], &w.pools.numbers.get(111));
    addFn.createSelfStack();
    resultTool.set(id.parentFunction, addFn); // TODO HACK

    // actually use the generated tool
    resultTool();
    Object::clearStack(addFn);

    // test the tool usage effect
    CellI& result = mapObj.method(w.name("getValue"), { id.key, w.name("key1") });
    EXPECT_EQ(&result, &w.pools.numbers.get(111));
    std::cout << "";
}

TEST_F(CellTest, Numbers)
{
    CellI& digit_0 = w.std.Digit.from(0);
    CellI& digit_1 = w.std.Digit.from(1);
    CellI& digit_2 = w.std.Digit.from(2);
    CellI& digit_3 = w.std.Digit.from(3);
    CellI& digit_4 = w.std.Digit.from(4);
    CellI& digit_5 = w.std.Digit.from(5);
    CellI& digit_6 = w.std.Digit.from(6);
    CellI& digit_7 = w.std.Digit.from(7);
    CellI& digit_8 = w.std.Digit.from(8);
    CellI& digit_9 = w.std.Digit.from(9);

    CellI& number_123 = toCellNumber(1234567890);
    EXPECT_EQ(&number_123[id.sign], &std.NumberSign.positive);
    List& number_123_digits = static_cast<List&>(number_123[id.value]);
    EXPECT_EQ(number_123_digits.size(), 10);
    EXPECT_EQ(&number_123_digits["first"]["value"], &digit_1);
    EXPECT_EQ(&number_123_digits["first"]["next"]["value"], &digit_2);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["value"], &digit_3);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["value"], &digit_4);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["value"], &digit_5);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["next"]["value"], &digit_6);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["next"]["next"]["value"], &digit_7);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["value"], &digit_8);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["value"], &digit_9);
    EXPECT_EQ(&number_123_digits["first"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["next"]["value"], &digit_0);

    CellI& number_minus_123 = toCellNumber(-123);
    EXPECT_EQ(&number_minus_123[id.sign], &std.NumberSign.negative);
    List& number_minus_123_digits = static_cast<List&>(number_123[id.value]);
    // TODO
}

TEST_F(CellTest, PrintStdCodes)
{
#if 1
    auto& ListNodeStruct = getStruct(w.templateId("std::ListNode", id.valueType, std.Number));
    auto& ListStruct     = getStruct(w.templateId("std::List", id.valueType, std.Number));
    auto& MapStruct      = getStruct(w.templateId("std::Map", id.keyType, std.Cell, id.valueType, std.op.Member));
    auto& TrieMapStruct  = getStruct(w.templateId("std::TrieMap", id.keyType, std.Number, id.valueType, test.Color));
    auto& SetStruct      = getStruct(w.templateId("std::Set", id.valueType, std.Number));
    auto& IndexStruct    = getStruct("std::Index");
    auto& Struct         = getStruct("std::Struct");

    EXPECT_EQ(&Struct, &std.Struct);

    printAs.value(ListNodeStruct);
    printMethodInType(ListNodeStruct, "constructor");

    printAs.value(ListStruct);
    printMethodInType(ListStruct, "constructor");
    printMethodInType(ListStruct, "add");
    printMethodInType(ListStruct, "remove");
    printMethodInType(ListStruct, "size");
    printMethodInType(ListStruct, "empty");

    printAs.value(MapStruct);
    printMethodInType(MapStruct, "constructor");
    printMethodInType(MapStruct, "constructorWithIndexType");
    printMethodInType(MapStruct, "add");
    printMethodInType(MapStruct, "empty");
    printMethodInType(MapStruct, "getValue");
    printMethodInType(MapStruct, "hasKey");
    printMethodInType(MapStruct, "remove");
    printMethodInType(MapStruct, "size");

    printAs.value(TrieMapStruct);
    printMethodInType(TrieMapStruct, "constructor");
    printMethodInType(TrieMapStruct, "add");
    printMethodInType(TrieMapStruct, "empty");
    printMethodInType(TrieMapStruct, "getValue");
    printMethodInType(TrieMapStruct, "hasKey");
    printMethodInType(TrieMapStruct, "remove");
    printMethodInType(TrieMapStruct, "size");

    printAs.value(SetStruct);
    printMethodInType(SetStruct, "constructor");
    printMethodInType(SetStruct, "add");
    printMethodInType(SetStruct, "contains");
    printMethodInType(SetStruct, "remove");
    printMethodInType(SetStruct, "size");
    printMethodInType(SetStruct, "first");
    printMethodInType(SetStruct, "empty");

    printAs.value(Struct);
    printMethodInType(Struct, "constructor");
    printMethodInType(Struct, "constructorWithRecursiveType");
    printMethodInType(Struct, "addMembership");
    printMethodInType(Struct, "addMember");
    printMethodInType(Struct, "addMembers");
    printMethodInType(Struct, "addTypeAlias");
    printMethodInType(Struct, "hasMember");
    printMethodInType(Struct, "removeMember");

    printAs.value(IndexStruct);
    printMethodInType(IndexStruct, "constructor");
    printMethodInType(IndexStruct, "constructorWithSelfType");
    printMethodInType(IndexStruct, "insert");
    printMethodInType(IndexStruct, "empty");
    printMethodInType(IndexStruct, "remove");
    printMethodInType(IndexStruct, "size");
#endif
}

TEST_F(CellTest, PrintTestCodes)
{
    auto& TestStruct = getStruct("test::TestStruct");
    printMethodInType(TestStruct, "factorial");
    printMethodInType(TestStruct, "testCreateNewListOfNumbers");
}

TEST_F(CellTest, PrintArcCodes)
{
    printMethodInType(arc.Vector, "rotate");

    printAs.value(arc.RenderedShape);
    printMethodInType(arc.RenderedShape, "constructor");

    printAs.value(arc.Shape);

    printAs.value(arc.Frame);
    printMethodInType(arc.Frame, "constructor");
    printMethodInType(arc.Frame, "processInputPixels");
    printMethodInType(arc.Frame, "process");
    printMethodInType(arc.Frame, "processPixel");
    printMethodInType(arc.Frame, "processAdjacentPixel");
}

TEST_F(CellTest, IndirectRecursiveCall)
{
    // A calls B once. B calls A again, this time taking the base case.
    Object a(w, std.op.Function), b(w, std.op.Function);
    Object refA(w, std.op.ConstVar), refB(w, std.op.ConstVar);
    Object callA(w, std.op.Call), callB(w, std.op.Call);
    Object branch(w, std.op.If), condition(w, std.op.Var);
    for (auto* op : { &a, &b, &callA, &callB, &branch }) {
        op->set(id.state, std.op.State.ready);
    }
    refA.set(id.value, a);
    refB.set(id.value, b);
    callA.set(id.method, refA);
    callA.set(id.parentFunction, b);
    callB.set(id.method, refB);
    callB.set(id.parentFunction, a);
    branch.set(id.condition, condition);
    branch.set(id.then, callB);
    a.set(id.op, branch);
    b.set(id.op, callA);

    const int before = CellI::s_constructed - CellI::s_destructed;
    a.createSelfStack();
    auto& outer = a[id.stack];
    for (int i = 0; i < 2; ++i) {
        condition.set(id.value, w.true_);
        OpActivator runner(a);
        auto advanceTo = [&](CellI& target) {
            for (int step = 0; step < 32 && !runner.finished(); ++step) {
                runner.step();
                if (&runner.current() == &target) return true;
            }
            return false;
        };

        ASSERT_TRUE(advanceTo(b));
        auto& middle = b[id.stack];
        EXPECT_EQ(&middle[id.previous], &outer);
        EXPECT_EQ(&outer[id.next], &middle);
        condition.set(id.value, w.false_);

        ASSERT_TRUE(advanceTo(a));
        auto& inner = a[id.stack];
        ASSERT_NE(&inner, &outer);
        EXPECT_EQ(&inner[id.previous], &middle);
        EXPECT_EQ(&middle[id.next], &inner);
        EXPECT_EQ(&inner[id.value][id.method], &a);

        // A2 has returned to B. The caller still owns the live outer chain.
        ASSERT_TRUE(advanceTo(callA));
        EXPECT_FALSE(a.has(id.stack));
        EXPECT_EQ(&b[id.stack], &middle);
        EXPECT_FALSE(middle.has(id.next));
        EXPECT_EQ(&outer[id.next], &middle);

        // B has returned to A1. Its original root must still be usable.
        ASSERT_TRUE(advanceTo(callB));
        EXPECT_FALSE(b.has(id.stack));
        EXPECT_EQ(&a[id.stack], &outer);
        EXPECT_FALSE(outer.has(id.next));
        ASSERT_TRUE(advanceTo(id.emptyObject));
        EXPECT_TRUE(runner.finished());
        EXPECT_EQ(&a[id.stack], &outer);
    }
    Object::clearStack(a);
    EXPECT_FALSE(a.has(id.stack));
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
}

TEST_F(CellTest, OperandCursorSeparatesConstructionFromDescription)
{
    using View = OperandCursor::View;
    Object op(w, std.op.Set), target(w, std.op.Var), key(w, std.op.Var), value(w, std.op.Var);
    op.set(id.value, value);
    op.set(id.cell, target);
    op.set(id.key, key);
    op.set(id.state, std.op.Set.State.activateValue);
    op.set(id.previous, id.emptyObject);

    std::vector<CellI*> inputs, phases;
    EXPECT_TRUE(visitOperands(op, View::Description, [&](const OperandCursor& cursor) {
        inputs.push_back(&cursor.operand());
        return true;
    }));
    EXPECT_EQ(inputs, (std::vector<CellI*> { &key, &value }));

    auto& state = std.op.Set.State;
    inputs.clear();
    EXPECT_TRUE(visitOperands(op, View::Activation, [&](const OperandCursor& cursor) {
        inputs.push_back(&cursor.operand());
        phases.push_back(cursor.activationState());
        return true;
    }));
    EXPECT_EQ(inputs, (std::vector<CellI*> { &target, &key, &value }));
    EXPECT_EQ(phases, (std::vector<CellI*> { &state.activateCell, &state.activateKey, &state.activateValue }));

    CellI* position = nullptr;
    EXPECT_FALSE(visitOperands(op, View::Description, [&](const OperandCursor& cursor) {
        position = cursor.node();
        return false;
    }));
    ASSERT_NE(position, nullptr);
    OperandCursor resumed(op, View::Description, position);
    EXPECT_EQ(&resumed.key(), &id.key);
    ASSERT_TRUE(resumed.next());
    EXPECT_EQ(&resumed.key(), &id.value);
    EXPECT_FALSE(resumed.next());
    EXPECT_FALSE(resumed.next());
    op.erase(id.key);
    ASSERT_TRUE(resumed.first());
    EXPECT_EQ(&resumed.operand(), &value);
}

TEST_F(CellTest, CallArgumentsUseSchemaOrMapOrder)
{
    auto& method = static_cast<Map&>(getStruct("test::TestStruct")[id.methods]).getValue(w.name("firstArg"));
    auto& a = w.name("a");
    auto& b = w.name("b");
    Object type(w, std.Struct);
    type.set(id.fullyQualifiedName, w.name("NamedParameters"));
    type.set(id.members, method[id.parametersType][id.members]);
    Object args(w, type);
    Object self(w, std.op.Var), left(w, std.op.Var), right(w, std.op.Var);
    args.set(b, right);
    args.set(id.self, self);
    args.set(a, left);
    CallArguments typed(args);
    EXPECT_EQ(&typed.receiver(), &self);
    ASSERT_TRUE(typed.first());
    EXPECT_EQ(&typed.key(), &id.self);
    ASSERT_TRUE(typed.next());
    EXPECT_EQ(&typed.operand(), &left);
    EXPECT_EQ(&typed.find(a), &left);
    args.erase(b);
    ASSERT_TRUE(typed.next());
    EXPECT_THROW(typed.operand(), const char*);
    EXPECT_THROW(typed.find(b), const char*);

    Map map(w, std.Cell, std.Cell);
    map.add(b, right);
    map.add(id.self, w.ast.parameterInit(id.self, self));
    map.add(a, w.ast.parameterInit(a, left));
    CallArguments mapped(map);
    EXPECT_EQ(&mapped.receiver(), &self);
    ASSERT_TRUE(mapped.next());
    EXPECT_EQ(&mapped.operand(), &right);
    CallArguments resumed(map, mapped.node());
    ASSERT_TRUE(resumed.next());
    EXPECT_EQ(&resumed.operand(), &self);
    ASSERT_TRUE(resumed.next());
    EXPECT_EQ(&resumed.operand(), &mapped.find(a));
    EXPECT_EQ(&resumed.operand(), &left);
    EXPECT_FALSE(resumed.next());
}

TEST_F(CellTest, WrappedCallArgumentsActivateTheOperand)
{
    Object caller(w, std.op.Function);
    Object receiver(w, getStruct("test::TestStruct"));
    auto& sum = w.op.add(w.op.const_(_1_), w.op.const_(_2_));
    auto& call = w.op.call(w.op.const_(receiver), w.op.const_(w.name("firstArg")))
                     (w.name("a"), sum)(w.name("b"), w.op.const_(_4_));
    call.set(id.parentFunction, caller);

    // Op::call stores ast::Parameter initializers in the argument map.
    auto& wrapper = static_cast<Map&>(call[id.parameters]).getValue(w.name("a"));
    ASSERT_EQ(&wrapper.__type__(), &std.ast.Parameter);
    for (int i = 0; i < 2; ++i) {
        sum.erase(id.value);
        ASSERT_NO_THROW(call.runAsCall());
        EXPECT_EQ(&sum[id.value], &_3_);
        EXPECT_EQ(&call[id.value], &_3_);
        EXPECT_EQ(&wrapper[id.value], &sum);
        EXPECT_FALSE(caller.has(id.stack));
    }
}

TEST_F(CellTest, StandaloneCallStack)
{
    Object caller(w, std.op.Function), callee(w, std.op.Function);
    Object call(w, std.op.Call), ref(w, std.op.ConstVar), body(w, std.op.Same);
    ref.set(id.value, callee);
    call.set(id.method, ref);
    call.set(id.parentFunction, caller);
    body.set(id.state, std.op.State.ready);
    body.set(id.lhs, ref);
    body.set(id.rhs, ref);
    callee.set(id.op, body);

    const int before = CellI::s_constructed - CellI::s_destructed;
    call.runAsCall();
    EXPECT_FALSE(caller.has(id.stack));
    EXPECT_FALSE(callee.has(id.stack));
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);

    caller.createSelfStack();
    auto& root = caller[id.stack];
    call.runAsCall();
    EXPECT_EQ(&caller[id.stack], &root);
    EXPECT_FALSE(root.has(id.next));
    Object::clearStack(caller);

    // Interrupt the call after push, before the callee can run.
    callee.erase(id.op);
    EXPECT_THROW(call.runAsCall(), const char*);
    EXPECT_FALSE(caller.has(id.stack));
    EXPECT_FALSE(callee.has(id.stack));
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
}

TEST_F(CellTest, StackStorageLifetime)
{
    Object fn(w, std.op.Function);
    auto& methods = getStruct("test::TestStruct")[id.methods][id.index];
    auto& schema = methods[w.name("factorial")][id.value][id.value][id.parametersType];
    Object vars(w, schema);
    fn.set(id.localVars, vars);
    for (bool typed : { false, true }) {
        if (typed) fn.set(id.parametersType, schema);
        const int before = CellI::s_constructed - CellI::s_destructed;
        for (int i = 0; i < 10; ++i) {
            fn.createSelfStack();
            auto& frame = fn[id.stack][id.value];
            EXPECT_THROW(fn.createSelfStack(), const char*);
            EXPECT_EQ(&fn[id.stack][id.value], &frame);
            EXPECT_EQ(&frame[id.localVars][id.input].__type__(), &std.op.Var);
            auto& input = frame[id.input];
            input.set(id.input, _1_);
            input.erase(id.input);
            input.set(id.input, _2_);
            Object::clearStack(fn);
            EXPECT_FALSE(fn.has(id.stack));
            Object::clearStack(fn);
        }
        EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
    }
}

TEST_F(CellTest, MethodReleasesStackOnParameterError)
{
    Object receiver(w, getStruct("test::TestStruct"));
    auto& name = w.name("factorial");
    auto& fn = receiver.__type__()[id.methods][id.index][name][id.value][id.value];
    auto& missing = w.name("notAParameter");
    const int before = CellI::s_constructed - CellI::s_destructed;
    EXPECT_THROW(receiver.method(name, { missing, _1_ }), const char*);
    EXPECT_FALSE(fn.has(id.stack));
    EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
    EXPECT_EQ(&receiver.method(name, { id.input, _3_ }), &_6_);
}

namespace {
struct StateProbe : OpActivator
{
    using OpActivator::OpActivator;
    using OpActivator::loadOpState;
    using OpActivator::saveOpState;
};
} // namespace

TEST_F(CellTest, SuspendedOperandsByPhase)
{
    auto& ops = std.op;
    auto check = [&](CellI& type, CellI& phase, CellI& firstKey, CellI& secondKey, int completed) {
        SCOPED_TRACE(phase.label());
        Object op(w, type), first(w, ops.Var), second(w, ops.Var);
        op.set(id.state, phase);
        op.set(firstKey, first);
        op.set(secondKey, second);
        // An operand can still have a cached value from an earlier invocation.
        first.set(id.value, _1_);
        second.set(id.value, _2_);
        StateProbe probe(op);
        List records(w, ops.SavedState);
        probe.saveOpState(records, op);
        op.set(id.state, ops.State.ready);
        op.set(id.previous, id.emptyObject);
        first.set(id.value, _3_);
        second.set(id.value, _4_);
        int count = 0;
        for (auto& saved : records) {
            EXPECT_EQ(&saved.__type__(), &ops.SavedState);
            probe.loadOpState(saved);
            delete &saved;
            ++count;
        }
        records.clear();
        EXPECT_EQ(count, 2 + completed);
        EXPECT_EQ(&op[id.state], &phase);
        EXPECT_FALSE(op.has(id.previous));
        EXPECT_EQ(&first[id.value], completed >= 1 ? &_1_ : &_3_);
        EXPECT_EQ(&second[id.value], completed >= 2 ? &_2_ : &_4_);
    };
    auto binary = [&](auto& type) {
        check(type, type.State.activateLhs, id.lhs, id.rhs, 0);
        check(type, type.State.activateRhs, id.lhs, id.rhs, 1);
    };
    binary(ops.Add);
    binary(ops.Subtract);
    binary(ops.Multiply);
    binary(ops.Divide);
    binary(ops.And);
    binary(ops.Or);
    binary(ops.Same);
    binary(ops.NotSame);
    binary(ops.Equal);
    binary(ops.NotEqual);
    binary(ops.LessThan);
    binary(ops.LessThanOrEqual);
    binary(ops.GreaterThan);
    binary(ops.GreaterThanOrEqual);

    // A type sharing the schema must work without its own activator branch.
    Object customType(w, std.Struct);
    customType.set(id.members, ops.Multiply[id.members]);
    check(customType, ops.Multiply.State.activateRhs, id.lhs, id.rhs, 1);

    auto access = [&](auto& type) {
        check(type, type.State.activateCell, id.cell, id.key, 0);
        check(type, type.State.activateKey, id.cell, id.key, 1);
    };
    access(ops.Get);
    access(ops.Set);
    access(ops.Has);
    access(ops.Missing);
    access(ops.Erase);
    check(ops.Set, ops.Set.State.activateValue, id.cell, id.key, 2);
}

TEST_F(CellTest, SuspendedCallArguments)
{
    auto& ops = std.op;
    auto& firstArg = static_cast<Map&>(getStruct("test::TestStruct")[id.methods]).getValue(w.name("firstArg"));
    Object args(w, firstArg[id.parametersType]);
    Object call(w, ops.Call), method(w, ops.Var), receiver(w, ops.Var), a(w, ops.Var), b(w, ops.Var);
    args.set(id.self, receiver);
    args.set(w.name("a"), a);
    args.set(w.name("b"), b);
    Map wrapped(w, std.Cell, std.Cell);
    wrapped.add(id.self, w.ast.parameterInit(id.self, receiver));
    wrapped.add(w.name("a"), w.ast.parameterInit(w.name("a"), a));
    wrapped.add(w.name("b"), w.ast.parameterInit(w.name("b"), b));
    call.set(id.method, method);
    StateProbe probe(call);
    auto suspend = [&](CellI& phase) {
        call.set(id.state, phase);
        method.set(id.value, w.name("firstArg"));
        receiver.set(id.value, _1_);
        a.set(id.value, _2_);
        b.set(id.value, _3_);
        List records(w, ops.SavedState);
        probe.saveOpState(records, call);
        call.erase(id.currentParam);
        method.erase(id.value);
        receiver.erase(id.value);
        a.erase(id.value);
        b.set(id.value, _4_);
        for (auto& saved : records) {
            probe.loadOpState(saved);
            delete &saved;
        }
        records.clear();
    };

    auto check = [&](CellI& parameters, CellI& cursor) {
        ASSERT_EQ(&cursor[id.value][id.key], &w.name("b"));
        call.set(id.parameters, parameters);
        // During method evaluation there is no argument cursor yet.
        suspend(ops.Call.State.activateParameters);
        EXPECT_FALSE(method.has(id.value));
        EXPECT_FALSE(receiver.has(id.value));
        call.set(id.currentParam, cursor);
        suspend(ops.Call.State.activateParameters);
        EXPECT_EQ(&call[id.currentParam], &cursor);
        EXPECT_EQ(&method[id.value], &w.name("firstArg"));
        EXPECT_EQ(&receiver[id.value], &_1_);
        EXPECT_EQ(&a[id.value], &_2_);
        EXPECT_EQ(&b[id.value], &_4_);

        // Only the method and receiver are needed to resolve a named call on return.
        call.erase(id.currentParam);
        suspend(ops.Call.State.stackPop);
        EXPECT_EQ(&method[id.value], &w.name("firstArg"));
        EXPECT_EQ(&receiver[id.value], &_1_);
        EXPECT_FALSE(a.has(id.value));
        EXPECT_EQ(&b[id.value], &_4_);
    };
    check(args, args.membersList()[id.last]);
    check(wrapped, wrapped[id.list][id.last]);
}

TEST_F(CellTest, SuspendedCallStepAndActivate)
{
    Object receiver(w, getStruct("test::TestStruct"));
    auto& methods = static_cast<Map&>(receiver.__type__()[id.methods]);
    auto compare = [&](const char* name, CellI& expected, bool nestedArgument) {
        SCOPED_TRACE(name);
        auto& fn = static_cast<Object&>(methods.getValue(w.name(name)));
        auto prepare = [&] {
            fn.createSelfStack();
            auto& args = fn[id.stack][id.value][id.input];
            args.set(id.self, receiver);
            args.set(id.input, _3_);
        };
        prepare();
        auto& root = fn[id.stack];
        OpActivator runner(fn);
        int steps = 0;
        bool sawFrame = false, sawCursor = false;
        while (!runner.finished() && steps < 2000) {
            runner.step();
            ++steps;
            // Inspect the new frame on entry, before the function body runs.
            if (&runner.current() != &fn || &runner.previous().__type__() != &std.op.Call) continue;
            auto& frame = fn[id.stack][id.value];
            EXPECT_TRUE(frame.has(id.ops));
            for (auto& record : frame[id.ops]) {
                EXPECT_EQ(&record.__type__(), &std.op.SavedState);
                auto& target = record[id.target];
                auto& key = record[id.key];
                if (&key == &id.state) EXPECT_EQ(&target[id.state], &std.op.State.ready);
                if (&key == &id.currentParam) {
                    EXPECT_FALSE(target.has(id.currentParam));
                    if (record.has(id.value)) {
                        EXPECT_EQ(&record[id.value][id.value][id.key], &w.name("b"));
                        sawCursor = true;
                    }
                }
            }
            sawFrame = true;
        }
        ASSERT_TRUE(runner.finished());
        EXPECT_TRUE(sawFrame);
        EXPECT_EQ(sawCursor, nestedArgument);
        EXPECT_EQ(&fn[id.stack], &root);
        EXPECT_FALSE(root.has(id.next));
        EXPECT_EQ(&fn[id.value], &expected);
        Object::clearStack(fn);

        const int before = CellI::s_constructed - CellI::s_destructed;
        for (int i = 0; i < 3; ++i) {
            prepare();
            auto start = w.ap.m_time.value();
            fn();
            EXPECT_EQ(w.ap.m_time.value() - start, steps);
            EXPECT_EQ(&fn[id.value], &expected);
            Object::clearStack(fn);
            EXPECT_FALSE(fn.has(id.stack));
        }
        EXPECT_EQ(CellI::s_constructed - CellI::s_destructed, before);
    };
    compare("factorialLeft", _6_, false);
    compare("nestedArg", _3_, true);
}

TEST_F(CellTest, RecursiveCallInLeftOperand)
{
    Object receiver(w, getStruct("test::TestStruct"), "receiver");
    auto& method = w.name("factorialLeft");
    // The suspended multiply has no left result until this call returns.
    EXPECT_EQ(&receiver.method(method, { id.input, _3_ }), &_6_);
    EXPECT_EQ(&receiver.method(method, { id.input, _5_ }), &w.pools.numbers.get(120));
    EXPECT_FALSE(static_cast<Map&>(receiver.__type__()[id.methods]).getValue(method).has(id.stack));
}

TEST_F(CellTest, RecursiveCallInLaterArgument)
{
    Object receiver(w, getStruct("test::TestStruct"), "receiver");
    auto& method = w.name("nestedArg");
    // firstArg(n, nestedArg(n - 1)) must receive this invocation's n.
    EXPECT_EQ(&receiver.method(method, { id.input, _2_ }), &_2_);
    EXPECT_EQ(&receiver.method(method, { id.input, _4_ }), &_4_);
    EXPECT_FALSE(static_cast<Map&>(receiver.__type__()[id.methods]).getValue(method).has(id.stack));
}

TEST_F(CellTest, RecursiveCall)
{
    auto& TestStruct = getStruct("test::TestStruct");
    Object testNumber(w, TestStruct, "testNumber");
    CellI& TestStructMethodsIndex = testNumber.__type__()[id.methods][id.index];
    CellI& factorialMethod        = TestStructMethodsIndex[w.name("factorial")][id.value][id.value];

    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _0_ }), &_1_);
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _1_ }), &_1_);
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _2_ }), &_2_);
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _3_ }), &_6_);
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _4_ }), &w.pools.numbers.get(24));
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _5_ }), &w.pools.numbers.get(120));
    // intentionally repeat the exact previous
    EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _5_ }), &w.pools.numbers.get(120));

    int liveCells = CellI::s_constructed - CellI::s_destructed;
    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(&testNumber.method(w.name("factorial"), { id.input, _5_ }), &w.pools.numbers.get(120));
        EXPECT_FALSE(factorialMethod.has(id.stack));
    }
    liveCells = CellI::s_constructed - CellI::s_destructed - liveCells;
    EXPECT_EQ(liveCells, 0);
    std::cout << "extra cells: " << liveCells << std::endl;
    std::cout << "";
}

TEST_F(CellTest, List)
{
    auto& ListStruct = getStruct(w.templateId("std::List", id.valueType, std.Number));
    Object list(w, ListStruct, w.name("constructor"));

    printAs.value(list);
    printAs.cell(list);
    EXPECT_EQ(&list[id.size], &_0_);
    EXPECT_EQ(&list.method(w.name("size")), &_0_);
    auto& aaaa = list.method(w.name("empty"));
    EXPECT_EQ(&list.method(w.name("empty")), &true_);
    EXPECT_EQ(&list.__type__()[id.typeAliases][id.index][id.valueType][id.value][id.value], &std.Number);
    EXPECT_FALSE(list.has(id.first));
    EXPECT_FALSE(list.has(id.last));

    list.method(w.name("add"), { id.value, _1_ });
    EXPECT_EQ(&list[id.size], &_1_);
    EXPECT_EQ(&list.method(w.name("size")), &_1_);
    EXPECT_EQ(&list.method(w.name("empty")), &false_);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));

    CellI& firstNode = list[id.first];
    EXPECT_EQ(&firstNode, &list[id.last]);
    EXPECT_FALSE(firstNode.has(id.previous));
    EXPECT_FALSE(firstNode.has(id.next));
    EXPECT_EQ(&firstNode[id.value], &_1_);
    printAs.value(list);

    list.method(w.name("add"), { id.value, w.pools.numbers.get(2) });
    EXPECT_EQ(&list[id.size], &_2_);
    EXPECT_EQ(&list.method(w.name("size")), &_2_);
    EXPECT_EQ(&list.method(w.name("empty")), &false_);

    CellI& secondNode = list[id.last];
    EXPECT_EQ(&firstNode, &list[id.first]);
    EXPECT_NE(&firstNode, &list[id.last]);

    EXPECT_EQ(firstNode.has(id.previous), false);
    EXPECT_EQ(&firstNode[id.next], &secondNode);
    EXPECT_EQ(&firstNode[id.value], &_1_);

    EXPECT_EQ(&secondNode[id.previous], &firstNode);
    EXPECT_EQ(secondNode.has(id.next), false);
    EXPECT_EQ(&secondNode[id.value], &_2_);
    printAs.value(list);

    list.method(w.name("add"), { id.value, _3_ });
    EXPECT_EQ(&list[id.size], &_3_);
    EXPECT_EQ(&list.method(w.name("size")), &_3_);
    EXPECT_EQ(&list.method(w.name("empty")), &false_);

    CellI& thirdNode = list[id.last];
    EXPECT_EQ(&firstNode, &list[id.first]);
    EXPECT_NE(&firstNode, &list[id.last]);

    EXPECT_EQ(firstNode.has(id.previous), false);
    EXPECT_EQ(&firstNode[id.next], &secondNode);
    EXPECT_EQ(&firstNode[id.value], &_1_);

    EXPECT_EQ(&secondNode[id.previous], &firstNode);
    EXPECT_EQ(&secondNode[id.next], &thirdNode);
    EXPECT_EQ(&secondNode[id.value], &_2_);

    EXPECT_EQ(&thirdNode[id.previous], &secondNode);
    EXPECT_EQ(thirdNode.has(id.next), false);
    EXPECT_EQ(&thirdNode[id.value], &_3_);
    printAs.value(list);

    list.method(w.name("remove"), { id.node, thirdNode });
    EXPECT_EQ(&list[id.size], &_2_);
    EXPECT_EQ(&list.method(w.name("size")), &_2_);
    EXPECT_EQ(&list.method(w.name("empty")), &false_);
    {
        CellI& secondNode = list[id.last];
        EXPECT_EQ(&firstNode, &list[id.first]);
        EXPECT_NE(&firstNode, &list[id.last]);

        EXPECT_EQ(firstNode.has(id.previous), false);
        EXPECT_EQ(&firstNode[id.next], &secondNode);
        EXPECT_EQ(&firstNode[id.value], &_1_);

        EXPECT_EQ(&secondNode[id.previous], &firstNode);
        EXPECT_EQ(secondNode.has(id.next), false);
        EXPECT_EQ(&secondNode[id.value], &_2_);
    }
    printAs.value(list);

    list.method(w.name("remove"), { id.node, secondNode });
    EXPECT_EQ(&list[id.size], &_1_);
    EXPECT_EQ(&list.method(w.name("size")), &_1_);
    EXPECT_EQ(&list.method(w.name("empty")), &false_);
    {
        CellI& firstNode = list[id.first];
        EXPECT_EQ(&firstNode, &list[id.last]);
        EXPECT_EQ(firstNode.has(id.previous), false);
        EXPECT_EQ(firstNode.has(id.next), false);
        EXPECT_EQ(&firstNode[id.value], &_1_);
    }
    printAs.value(list);

    list.method(w.name("remove"), { id.node, firstNode });
    EXPECT_EQ(&list[id.size], &_0_);
    EXPECT_EQ(&list.method(w.name("size")), &_0_);
    EXPECT_EQ(&list.method(w.name("empty")), &true_);
    EXPECT_EQ(&list.__type__()[id.typeAliases][id.index][id.valueType][id.value][id.value], &std.Number);
    EXPECT_FALSE(list.has(id.first));
    EXPECT_FALSE(list.has(id.last));
    printAs.value(list);

    CellI& size = list.method(w.name("size"));
    printAs.value(size);
}

TEST_F(CellTest, Map)
{
    auto& MapStruct = getStruct(w.templateId("std::Map", id.keyType, std.Cell, id.valueType, std.op.Member));
    Object map(w, MapStruct, w.name("constructor"));

    printAs.value(map);
    printAs.cell(map);
    EXPECT_EQ(&map[id.size], &_0_);
    EXPECT_EQ(&map.method(w.name("size")), &_0_);
    EXPECT_EQ(&map.method(w.name("empty")), &true_);
    EXPECT_EQ(&map.__type__()[id.typeAliases][id.index][id.keyType][id.value][id.value], &std.Cell);
    EXPECT_EQ(&map.__type__()[id.typeAliases][id.index][id.valueType][id.value][id.value], &std.op.Member);

    map.method(w.name("add"), { id.key, _1_ }, { id.value, id.red });
    printAs.value(map);
    printAs.cell(map);
    EXPECT_EQ(&map[id.size], &_1_);
    EXPECT_EQ(&map.method(w.name("size")), &_1_);
    EXPECT_EQ(&map[id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.list][id.first][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.list][id.first], &map[id.list][id.last]);
    EXPECT_TRUE(map[id.index].has(_1_));
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map.method(w.name("empty")), &false_);
    EXPECT_TRUE(map[id.index][id.__type__][id.memberOf][id.index].has(std.Index));

    map.method(w.name("add"), { id.key, _2_ }, { id.value, id.green });
    map.method(w.name("add"), { id.key, _3_ }, { id.value, id.blue });
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.index][_2_][id.value][id.value], &id.green);
    EXPECT_EQ(&map[id.index][_3_][id.value][id.value], &id.blue);
    printAs.value(map);
    printAs.cell(map);
}

TEST_F(CellTest, MapTypes)
{
    auto& MapStruct = getStruct(w.templateId("std::Map", id.keyType, std.Cell, id.valueType, std.op.Member));
    Object map(w, MapStruct, w.name("constructor"));

    printAs.value(map.__type__());
    printAs.value(map[id.list].__type__());
    printAs.value(map[id.index], "map[id.index]");
    printAs.value(map[id.index].__type__(), "map[id.index].__type__()");
    map.method(w.name("add"), { id.key, _1_ }, { id.value, id.red });
    printAs.value(map[id.index], "map[id.index]");
    printAs.value(map[id.index].__type__(), "map[id.index].__type__()");
    printAs.cell(map[id.index].__type__()[id.members], "map[id.index].__type__()[id.members]");
    printAs.cell(map[id.index].__type__()[id.members][id.index], "map[id.index].__type__()[id.members][id.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index], "map[id.index].__type__()[id.members][id.index]");
}

TEST_F(CellTest, BuiltInType)
{
    std::string testTypeName = "Test1234";
    Struct type(w, testTypeName);

    EXPECT_EQ(&type[id.__type__], &std.Struct);
    EXPECT_EQ(&type[id.name], &w.name(testTypeName));
    EXPECT_EQ(&type[id.name], &w.name(testTypeName)); // query twice to trigger cache
}

TEST_F(CellTest, BuiltInMap)
{
    Map map(w, std.Number, test.Color);

    auto& ListNodeKVPair = getStruct(w.templateId("std::ListNode", id.valueType, std.KVPair));

    printAs.value(map.__type__());
    printAs.value(map[id.list].__type__());
    printAs.cell(map[id.index], "map[ids.index]");
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");
    map.add(_1_, id.red);
    printAs.value(map, "map");
    printAs.cell(map[id.index], "map[ids.index]");
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");
    printAs.cell(map[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots]");
    EXPECT_EQ(&map[id.index][_1_], &map[id.list][id.first]);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index][_1_][id.value][id.key], &_1_);
    auto& debug = map[id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.type];
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.type], &ListNodeKVPair);

    EXPECT_TRUE(map[id.index].__type__().has(id.members));
    EXPECT_TRUE(map[id.index].__type__()[id.members].has(id.index));
    EXPECT_TRUE(map[id.index].__type__()[id.members][id.index].has(id.__type__));
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__(), &map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index].__type__());

    EXPECT_TRUE(map[id.index].__type__()[id.members][id.index].__type__().has(id.members));
    printAs.cell(map[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots][]");
    printAs.cell(map[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__(), "map[ids.index].struct_()[ids.slots][ids.index].struct_()");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots]");
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index][_1_][id.value][id.key], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.type], &ListNodeKVPair);
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index].__type__(), "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots][ids.index].struct_()");

    map.remove(_1_);
    printAs.value(map, "map");
}

TEST_F(CellTest, MapTemplateTypes)
{
    auto& MapNumberToColor = getStruct(w.templateId("std::Map", id.keyType, std.Number, id.valueType, test.Color));
    Object map(w, MapNumberToColor, w.name("constructor"));

    printAs.value(map.__type__());
    printAs.value(map[id.list].__type__());
    printAs.cell(map[id.index], "map[ids.index]");
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");
    map.method(w.name("add"), { id.key, _1_ }, { id.value, id.red });
    printAs.value(map, "map");
    printAs.cell(map[id.index], "map[ids.index]");
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");
    printAs.cell(map[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots]");
    EXPECT_EQ(&map[id.index][_1_], &map[id.list][id.first]);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.name], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.type], &std.op.Member);

    EXPECT_TRUE(map[id.index].__type__().has(id.members));
    EXPECT_TRUE(map[id.index].__type__()[id.members].has(id.index));
    EXPECT_TRUE(map[id.index].__type__()[id.members][id.index].has(id.__type__));
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__(), &map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index].__type__());

    EXPECT_TRUE(map[id.index].__type__()[id.members][id.index].__type__().has(id.members));
    printAs.cell(map[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots][]");
    printAs.cell(map[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__(), "map[ids.index].struct_()[ids.slots][ids.index].struct_()");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots]");
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.size], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index][_1_][id.value][id.key], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.name], &_1_);
    EXPECT_EQ(&map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index][_1_][id.value][id.value][id.type], &std.op.Member);
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index].__type__()[id.members][id.index].__type__(), "map[ids.index].struct_()[ids.slots][ids.index].struct_()[ids.slots][ids.index].struct_()");
}

TEST_F(CellTest, MapNumberToColor)
{
    auto& MapNumberToColor = getStruct(w.templateId("std::Map", id.keyType, std.Number, id.valueType, test.Color));
    Object map(w, MapNumberToColor, w.name("constructor"));

    EXPECT_EQ(&map.__type__()[id.typeAliases][id.index][id.keyType][id.value][id.value], &std.Number);
    EXPECT_EQ(&map.__type__()[id.typeAliases][id.index][id.valueType][id.value][id.value], &test.Color);

    printAs.value(map);
    printAs.cell(map);
    EXPECT_EQ(&map[id.size], &_0_);
    EXPECT_EQ(&map.method(w.name("size")), &_0_);
    EXPECT_EQ(&map.method(w.name("empty")), &true_);

    map.method(w.name("add"), { id.key, _1_}, { id.value, id.red });
    printAs.value(map);
    printAs.cell(map);
    EXPECT_EQ(&map[id.size], &_1_);
    EXPECT_EQ(&map.method(w.name("size")), &_1_);
    EXPECT_EQ(&map[id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.list][id.first][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.list][id.first], &map[id.list][id.last]);
    EXPECT_TRUE(map[id.index].has(_1_));
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map.method(w.name("empty")), &false_);
    EXPECT_TRUE(map[id.index][id.__type__][id.memberOf][id.index].has(std.Index));

    map.method(w.name("add"), { id.key, _2_ }, { id.value, id.green });
    map.method(w.name("add"), { id.key, _3_ }, { id.value, id.blue });
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.index][_2_][id.value][id.value], &id.green);
    EXPECT_EQ(&map[id.index][_3_][id.value][id.value], &id.blue);
    printAs.value(map);
    printAs.cell(map);
}

TEST_F(CellTest, ListNode)
{
    auto& ListNodeStruct = getStruct(w.templateId("std::ListNode", id.valueType, test.Color));
    Object listNode(w, ListNodeStruct, w.name("constructor"), { id.value, id.green });

    EXPECT_EQ(&listNode[id.value], &id.green);

    EXPECT_EQ(&listNode.__type__()[id.memberOf][id.size], &_1_);
    EXPECT_TRUE(listNode.__type__()[id.memberOf][id.index].has(std.ListNode));

    EXPECT_EQ(&listNode.__type__()[id.members][id.size], &_3_);
    EXPECT_TRUE(listNode.__type__()[id.members][id.index].has(id.previous));
    EXPECT_TRUE(listNode.__type__()[id.members][id.index].has(id.next));
    EXPECT_TRUE(listNode.__type__()[id.members][id.index].has(id.value));

    EXPECT_TRUE(listNode.__type__()[id.methods][id.index].has(w.name("constructor")));
}

TEST_F(CellTest, ListNodeTemplate)
{
    auto& ListNodeNumber  = getStruct(w.templateId("std::ListNode", id.valueType, std.Number));
    Object listNodeNumber(w, ListNodeNumber, w.name("constructor"), { id.value, _1_ });

    EXPECT_EQ(&listNodeNumber[id.value], &_1_);

    printAs.value(std.ListNode, "type.ListNode");
    printAs.value(ListNodeNumber, "listNodeNumber");
    printAs.value(std.ListNode[id.members][id.list], "type.ListNode[slots]");
    printAs.value(ListNodeNumber[id.members][id.list], "listNodeNumber[slots]");

    EXPECT_EQ(&ListNodeNumber[id.memberOf][id.size], &_1_);
    EXPECT_TRUE(ListNodeNumber[id.memberOf][id.index].has(std.ListNode));

    EXPECT_EQ(&ListNodeNumber[id.members][id.size], &_3_);
    EXPECT_TRUE(ListNodeNumber[id.members][id.index].has(id.previous));
    EXPECT_TRUE(ListNodeNumber[id.members][id.index].has(id.next));
    EXPECT_TRUE(ListNodeNumber[id.members][id.index].has(id.value));

    EXPECT_TRUE(ListNodeNumber.has(id.methods));
}

TEST_F(CellTest, ListTemplate)
{
    auto& ListOfNumbers = getStruct(w.templateId("std::List", id.valueType, std.Number));

    auto& typeAliasesMap = static_cast<Map&>(ListOfNumbers[id.typeAliases]);
    EXPECT_EQ(typeAliasesMap.size(), 2);
    EXPECT_TRUE(typeAliasesMap.hasKey(id.valueType));
    EXPECT_EQ(&typeAliasesMap.getValue(id.valueType), &std.Number);
    EXPECT_TRUE(typeAliasesMap.hasKey(id.nodeType));
    CellI& ListNodeType = typeAliasesMap.getValue(id.nodeType);

    auto& ListNodeTypeSlotsMap = static_cast<Map&>(ListNodeType[id.members]);
    EXPECT_EQ(&ListNodeTypeSlotsMap.getValue(id.value)[id.type], &std.Number);

    EXPECT_NE(&ListNodeType, &std.ListNode);

    auto& ListNodeTypeMemberOfMap = static_cast<Map&>(ListNodeType[id.memberOf]);
    EXPECT_EQ(ListNodeTypeMemberOfMap.size(), 1);
    EXPECT_TRUE(ListNodeTypeMemberOfMap.hasKey(std.ListNode));

    EXPECT_EQ(ListNodeTypeSlotsMap.size(), 3);
    EXPECT_TRUE(ListNodeTypeSlotsMap.hasKey(id.previous));
    EXPECT_TRUE(ListNodeTypeSlotsMap.hasKey(id.next));
    EXPECT_TRUE(ListNodeTypeSlotsMap.hasKey(id.value));

    auto& ListOfNumbersSlotsMap = static_cast<Map&>(ListOfNumbers[id.members]);
    EXPECT_EQ(ListOfNumbersSlotsMap.size(), 3);
    EXPECT_TRUE(ListOfNumbersSlotsMap.hasKey(id.first));
    EXPECT_EQ(&ListOfNumbersSlotsMap.getValue(id.first)[id.type], &ListNodeType);

    EXPECT_TRUE(ListOfNumbersSlotsMap.hasKey(id.last));
    EXPECT_EQ(&ListOfNumbersSlotsMap.getValue(id.last)[id.type], &ListNodeType);

    EXPECT_TRUE(ListOfNumbersSlotsMap.hasKey(id.size));
    EXPECT_EQ(&ListOfNumbersSlotsMap.getValue(id.size)[id.type], &std.Number);

    auto& ListOfNumbersMemberOfMap = static_cast<Map&>(ListOfNumbers[id.memberOf]);
    EXPECT_EQ(ListOfNumbersMemberOfMap.size(), 2);
    EXPECT_TRUE(ListOfNumbersMemberOfMap.hasKey(std.Container));
    EXPECT_TRUE(ListOfNumbersMemberOfMap.hasKey(std.List));

    printAs.value(std.List, "type.List");
    printAs.value(ListOfNumbers, "ListOfNumbers");
}

TEST_F(CellTest, FunctionTypes)
{
    CellI& function = static_cast<Map&>(std.Struct[id.methods]).getValue(w.name("addMember"));
    printAs.cell(function.__type__(), "function");
    printAs.cell(function[id.localVars], "function[ids.localVars]");
    printAs.value(function[id.localVars], "function[ids.localVars]");
}

TEST_F(CellTest, HybridGrid)
{
    nativearc::Grid inputGrid("input");
    inputGrid.loadFromJsonArray("[[0, 7, 0], [7, 7, 7], [0, 7, 0]]");
    hybridarc::Grid grid(w, inputGrid);

    printAs.value(grid[id.pixels]);

    EXPECT_EQ(&grid[id.__type__], &arc.Grid);
    EXPECT_EQ(&grid[id.width], &w.pools.numbers.get(3));
    EXPECT_EQ(&grid[id.height], &w.pools.numbers.get(3));
    EXPECT_EQ(&grid[id.pixels][id.__type__], &w.ListOf(arc.Pixel));

    auto& ListOfPixels  = getStruct(w.templateId("std::List", id.valueType, arc.Pixel));
    Object listOfPixels(w, ListOfPixels, w.name("constructor"), "listOfPixels");
    listOfPixels.method(w.name("add"), { id.value, grid[id.pixels][id.first][id.value] });
    listOfPixels.method(w.name("add"), { id.value, grid[id.pixels][id.first][id.next][id.value] });
    printAs.value(listOfPixels);
}

TEST_F(CellTest, BasicObjectTest)
{
    auto& Struct = getStruct("std::Struct");
    auto& List = getStruct(w.templateId("std::List", id.valueType, std.Cell));
    Object testStruct(w, Struct, "Test");
    Object emptyList(w, List, w.name("constructor"));

    testStruct.method(w.name("addMembers"), { id.list, emptyList });

    testStruct.method(w.name("addMembers"), { id.list, w.list(
        op.member(id.result, std.Digit),
        op.member(id.value, std.Number)) }); // TODO implement type checking

    Object object(w, testStruct, "testObject");

    EXPECT_EQ(object.label(), "testObject");
    EXPECT_EQ(&object.__type__(), &testStruct);

    EXPECT_ANY_THROW(&object[id.value]);
    EXPECT_NO_THROW(object.set(id.value, w.pools.numbers.get(42)));
    printAs.value(object[id.value]);
    EXPECT_ANY_THROW(object.set(id.argument, w.pools.numbers.get(42)));
}

TEST_F(CellTest, BasicControlOpTest)
{
    Object& testValue1 = op.const_(std.Char);
    Object& testValue2 = op.const_(arc.Color);

    Object sameOpEq(w, std.op.Same, "sameOpEq");
    sameOpEq.set(id.state, std.op.State.ready);
    sameOpEq.set(id.lhs, testValue1);
    sameOpEq.set(id.rhs, testValue1);

    Object sameOpNe(w, std.op.Same, "sameOpNe");
    sameOpNe.set(id.state, std.op.State.ready);
    sameOpNe.set(id.lhs, testValue1);
    sameOpNe.set(id.rhs, testValue2);

    sameOpEq();
    sameOpNe();

    printAs.value(sameOpEq[id.value], "testValue1 == testValue1");
    printAs.value(sameOpNe[id.value], "testValue1 != testValue1");

    EXPECT_EQ(&sameOpEq[id.value], &true_);
    EXPECT_EQ(&sameOpNe[id.value], &false_);
}

TEST_F(CellTest, BasicControlAddTest)
{
    Object add10(w, std.op.Add, "add10");
    add10.set(id.state, std.op.State.ready);
    add10.set(id.lhs, op.const_(42));
    add10.set(id.rhs, op.const_(10));
    add10();
    std::cout << "42 + 10 = ";
    printAs.value(add10[id.value]);

    EXPECT_EQ(&add10[id.value], &w.pools.numbers.get(52));
}

TEST_F(CellTest, CreatingCustomType)
{
    Object colorRed(w, std.Cell, "red");
    Object colorGreen(w, std.Cell, "green");
    Object colorBlue(w, std.Cell, "blue");

    Object Color(w, std.Struct, "Color");

    Color.method(w.name("addMembers"), { id.list, w.list(op.member(colorRed, std.Number), op.member(colorGreen, std.Number), op.member(colorBlue, std.Number)) });

    Object redColor(w, Color, "redColor");
    redColor.set(colorRed, w.pools.numbers.get(255));
    redColor.set(colorGreen, w.pools.numbers.get(0));
    redColor.set(colorBlue, w.pools.numbers.get(0));

    printAs.value(Color, "Color:");
    printAs.value(Color[id.members][id.list], "Color::slots");
    printAs.value(Color[id.members][id.index][colorRed]);

    EXPECT_TRUE(Color[id.members][id.index].has(colorRed));
    EXPECT_TRUE(Color[id.members][id.index].has(colorGreen));
    EXPECT_TRUE(Color[id.members][id.index].has(colorBlue));
    printAs.value(Color[id.members][id.index][colorRed][id.value][id.__type__], "Color slot of colorRed");
    EXPECT_EQ(&Color[id.members][id.index][colorRed][id.value][id.value][id.__type__], &std.op.Member);
    EXPECT_EQ(&Color[id.members][id.index][colorGreen][id.value][id.value][id.__type__], &std.op.Member);
    EXPECT_EQ(&Color[id.members][id.index][colorBlue][id.value][id.value][id.__type__], &std.op.Member);
    printAs.value(redColor);

    printAs.cell(redColor);
    printAs.cell(Color[id.members][id.index][colorRed][id.value][id.value], "Color[ids.slots][ids.index][colorRed][ids.value][ids.value]");
    printAs.cell(Color[id.members][id.index], "Color[ids.slots][ids.index]");

    printAs.value(Color[id.members][id.index], "Color[ids.slots][ids.index]");
    printAs.value(Color[id.members][id.index][id.__type__], "Color[ids.slots][ids.index][ids.type]");
    printAs.value(Color[id.members][id.index][id.__type__][id.members], "Color[ids.slots][ids.index][ids.type][ids.slots]");
    printAs.value(Color[id.members][id.index][id.__type__][id.members][id.index], "Color[ids.slots][ids.index][ids.type][ids.slots][ids.index]");
    printAs.cell(Color);
}

TEST_F(CellTest, CreatingNumber)
{
    Number& number_0   = w.pools.numbers.get(0);
    Number& number_255 = w.pools.numbers.get(255);

    printAs.value(number_255);
    printAs.value(number_255[id.value][id.first][id.value]);

    printAs.cell(number_255);
    printAs.cell(number_255[id.sign]);
    printAs.cell(number_255[id.value]);
    printAs.cell(number_255[id.value][id.first]);
    printAs.cell(number_255[id.value][id.first][id.value]);
    printAs.cell(number_255[id.value][id.last]);
    printAs.cell(number_255[id.value][id.size]);
}

TEST_F(CellTest, NextgenList)
{
    List list(w, std.Number);
    EXPECT_FALSE(list.has(id.first));
    EXPECT_FALSE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_0_);
    EXPECT_TRUE(list.empty());
    printAs.value(list);

    auto& node1 = *list.add(_1_);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_1_);
    EXPECT_FALSE(list.empty());

    EXPECT_EQ(&node1, &list[id.first]);
    EXPECT_EQ(&node1, &list[id.last]);
    EXPECT_FALSE(node1.has(id.previous));
    EXPECT_FALSE(node1.has(id.next));
    EXPECT_EQ(&node1[id.value], &_1_);
    printAs.value(list);

    auto& node2 = *list.add(_2_);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_2_);
    EXPECT_FALSE(list.empty());

    EXPECT_EQ(&node1, &list[id.first]);
    EXPECT_EQ(&node2, &list[id.last]);
    EXPECT_FALSE(node1.has(id.previous));
    EXPECT_TRUE(node1.has(id.next));
    EXPECT_TRUE(node2.has(id.previous));
    EXPECT_FALSE(node2.has(id.next));
    EXPECT_EQ(&node1[id.value], &_1_);
    EXPECT_EQ(&node2[id.value], &_2_);
    printAs.value(list);

    auto& node3 = *list.add(_3_);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_3_);
    EXPECT_FALSE(list.empty());
    printAs.value(list);

    list.remove(&node2);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_2_);
    EXPECT_FALSE(list.empty());
    printAs.value(list);

    list.remove(&node1);
    EXPECT_TRUE(list.has(id.first));
    EXPECT_TRUE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_1_);
    EXPECT_FALSE(list.empty());
    printAs.value(list);

    list.remove(&node3);
    EXPECT_FALSE(list.has(id.first));
    EXPECT_FALSE(list.has(id.last));
    EXPECT_EQ(&list[id.size], &_0_);
    EXPECT_TRUE(list.empty());
    printAs.value(list);
}


TEST_F(CellTest, NextgenType)
{
    Map map(w, std.Number, test.Color);
    map.add(_1_, id.blue);
    printAs.value(map, "Map<Number, Color>");

    printAs.value(map[id.index][id.__type__][id.members][id.list], "map[ids.index][ids.type][ids.slots][ids.list]");
    printAs.value(map[id.index][id.__type__][id.members][id.index], "map[ids.index][ids.type][ids.slots][ids.list]");
    printAs.value(map[id.index][id.__type__][id.members][id.index][id.__type__][id.members][id.list], "map[ids.index][ids.type][ids.slots][ids.index][ids.type][ids.slots][ids.list]");
    printAs.value(map[id.index][id.__type__][id.members][id.index][id.__type__][id.members][id.index], "map[ids.index][ids.type][ids.slots][ids.index][ids.type][ids.slots][ids.index]");
    EXPECT_EQ(&map[id.index][id.__type__], &map[id.index][id.__type__][id.members][id.index][id.__type__]);

    Index index(w);
    index.set(std.Number, test.Color);
    printAs.value(index, "Index");

    Struct __type__(w, "__type__");
    __type__.addMember(_1_, op.member(_1_, std.Number));
    printAs.value(__type__);

    Set set(w, std.Number);
    EXPECT_EQ(&set[id.size], &_0_);
    set.add(_1_);
    EXPECT_EQ(&set[id.size], &_1_);
    printAs.value(set[id.index], "set.index");
    set.add(_2_);
    EXPECT_EQ(&set[id.size], &_2_);
    printAs.value(set[id.index], "set.index");
    set.remove(_1_);
    EXPECT_EQ(&set[id.size], &_1_);
    printAs.value(set[id.index], "set.index");
    set.remove(_2_);
    EXPECT_EQ(&set[id.size], &_0_);
    printAs.value(set[id.index], "set.index");
}

TEST_F(CellTest, NextgenBrainType)
{
    auto& MapNumberToColor = getStruct(w.templateId("std::Map", id.keyType, std.Number, id.valueType, test.Color));
    Object map(w, MapNumberToColor, w.name("constructor"));

    EXPECT_EQ(&map[id.size], &_0_);
    EXPECT_EQ(&map.method(w.name("size")), &_0_);
    EXPECT_EQ(&map.method(w.name("empty")), &true_);
    printAs.value(map.__type__());
    printAs.value(map[id.list].__type__());
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");

    map.method(w.name("add"), { id.key, _1_ }, { id.value, id.red });
    printAs.value(map[id.index], "map[ids.index]");
    printAs.value(map[id.index].__type__(), "map[ids.index].struct_()");
    printAs.cell(map[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots]");
    printAs.cell(map[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(map[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    EXPECT_EQ(&map[id.size], &_1_);
    EXPECT_EQ(&map.method(w.name("size")), &_1_);
    EXPECT_EQ(&map[id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.list][id.first][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.list][id.first], &map[id.list][id.last]);
    EXPECT_TRUE(map[id.index].has(_1_));
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map.method(w.name("empty")), &false_);
    EXPECT_TRUE(map[id.index][id.__type__][id.memberOf][id.index].has(std.Index));

    map.method(w.name("add"), { id.key, _2_ }, { id.value, id.green });
    map.method(w.name("add"), { id.key, _3_ }, { id.value, id.blue });
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.index][_2_][id.value][id.value], &id.green);
    EXPECT_EQ(&map[id.index][_3_][id.value][id.value], &id.blue);
    printAs.value(map);
    printAs.cell(map);

    map.method(w.name("remove"), { id.key, _3_ });
    map.method(w.name("remove"), { id.key, _2_ });

    EXPECT_EQ(&map[id.size], &_1_);
    EXPECT_EQ(&map.method(w.name("size")), &_1_);
    EXPECT_EQ(&map[id.list][id.size], &_1_);
    EXPECT_EQ(&map[id.list][id.first][id.value][id.value], &id.red);
    EXPECT_EQ(&map[id.list][id.first], &map[id.list][id.last]);
    EXPECT_TRUE(map[id.index].has(_1_));
    EXPECT_EQ(&map[id.index][_1_][id.value][id.value], &id.red);
    EXPECT_EQ(&map.method(w.name("empty")), &false_);
    EXPECT_TRUE(map[id.index][id.__type__][id.memberOf][id.index].has(std.Index));
}


TEST_F(CellTest, TrieMap)
{
    auto& MapNumberToColor = getStruct(w.templateId("std::TrieMap", id.keyType, std.Number, id.valueType, test.Color));
    Object trieMap(w, MapNumberToColor, w.name("constructor"));

    EXPECT_EQ(&trieMap[id.size], &_0_);
    EXPECT_EQ(&trieMap.method(w.name("size")), &_0_);
    EXPECT_EQ(&trieMap.method(w.name("empty")), &true_);
    printAs.value(trieMap.__type__());
    printAs.value(trieMap[id.list].__type__());

    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_1_, _1_, _1_, _1_) }), &false_);
    trieMap.method(w.name("add"), { id.key, w.list(_1_, _1_, _1_, _1_) }, { id.value, id.red });
    EXPECT_EQ(&trieMap[id.size], &_1_);
    EXPECT_EQ(&trieMap.method(w.name("size")), &_1_);
    EXPECT_EQ(&trieMap[id.list][id.size], &_1_);
    EXPECT_EQ(&trieMap.method(w.name("empty")), &false_);
    CellI& test = trieMap.method(w.name("hasKey"), { id.key, w.list(_1_, _1_, _1_, _1_) });
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_1_, _1_, _1_, _1_) }), &true_);
    EXPECT_EQ(&trieMap.method(w.name("getValue"), { id.key, w.list(_1_, _1_, _1_, _1_) }), &id.red);

    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_2_, _2_, _2_, _2_) }), &false_);
    trieMap.method(w.name("add"), { id.key, w.list(_2_, _2_, _2_, _2_) }, { id.value, id.green });
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_2_, _2_, _2_, _2_) }), &true_);

    trieMap.method(w.name("add"), { id.key, w.list(_3_, _3_, _3_, _3_) }, { id.value, id.blue });
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_3_, _3_, _3_, _3_) }), &true_);
    printAs.value(trieMap);
    printAs.cell(trieMap);

    trieMap.method(w.name("remove"), { id.key, w.list(_3_, _3_, _3_, _3_) });
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_1_, _1_, _1_, _1_) }), &true_);
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_2_, _2_, _2_, _2_) }), &true_);
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_3_, _3_, _3_, _3_) }), &false_);
    trieMap.method(w.name("remove"), { id.key, w.list(_2_, _2_, _2_, _2_) });
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_1_, _1_, _1_, _1_) }), &true_);
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_2_, _2_, _2_, _2_) }), &false_);
    EXPECT_EQ(&trieMap.method(w.name("hasKey"), { id.key, w.list(_3_, _3_, _3_, _3_) }), &false_);

    EXPECT_EQ(&trieMap[id.size], &_1_);
    EXPECT_EQ(&trieMap.method(w.name("size")), &_1_);
    EXPECT_EQ(&trieMap[id.list][id.size], &_1_);
    EXPECT_EQ(&trieMap.method(w.name("empty")), &false_);

    trieMap.method(w.name("remove"), { id.key, w.list(_1_, _1_, _1_, _1_) });

    EXPECT_EQ(&trieMap[id.size], &_0_);
    EXPECT_EQ(&trieMap.method(w.name("size")), &_0_);
    EXPECT_EQ(&trieMap[id.list][id.size], &_0_);
    EXPECT_EQ(&trieMap.method(w.name("empty")), &true_);
}

TEST_F(CellTest, Set)
{
    auto& SetOfNumbers = getStruct(w.templateId("std::Set", id.valueType, std.Number));
    Object set(w, SetOfNumbers, w.name("constructor"));

    EXPECT_EQ(&set[id.size], &_0_);
    EXPECT_EQ(&set.method(w.name("size")), &_0_);
    EXPECT_EQ(&set.method(w.name("empty")), &true_);
    printAs.value(set.__type__());
    printAs.value(set[id.index], "map[ids.index]");
    printAs.value(set[id.index].__type__(), "map[ids.index].struct_()");

    set.method(w.name("add"), { id.value, _1_ });
    printAs.value(set[id.index], "map[ids.index]");
    printAs.value(set[id.index].__type__(), "map[ids.index].struct_()");
    printAs.cell(set[id.index].__type__()[id.members], "map[ids.index].struct_()[ids.slots]");
    printAs.cell(set[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    printAs.value(set[id.index].__type__()[id.members][id.index], "map[ids.index].struct_()[ids.slots][ids.index]");
    EXPECT_EQ(&set[id.size], &_1_);
    EXPECT_EQ(&set.method(w.name("size")), &_1_);
    EXPECT_TRUE(set[id.index].has(_1_));
    EXPECT_EQ(&set[id.index][_1_], &_1_);
    EXPECT_EQ(&set.method(w.name("empty")), &false_);
    EXPECT_EQ(&set.method(w.name("contains"), { "value", _1_ }), &true_);
    EXPECT_TRUE(set[id.index][id.__type__][id.memberOf][id.index].has(std.Index));

    set.method(w.name("add"), { id.value, _2_ });
    set.method(w.name("add"), { id.value, _3_ });
    EXPECT_EQ(&set[id.index][_1_], &_1_);
    EXPECT_EQ(&set[id.index][_2_], &_2_);
    EXPECT_EQ(&set[id.index][_3_], &_3_);
    printAs.value(set);
    printAs.cell(set);

    set.method(w.name("remove"), { id.value, _3_ });
    set.method(w.name("remove"), { id.value, _2_ });

    EXPECT_EQ(&set[id.size], &_1_);
    EXPECT_EQ(&set.method(w.name("size")), &_1_);
    EXPECT_TRUE(set[id.index].has(_1_));
    EXPECT_EQ(&set[id.index][_1_], &_1_);
    EXPECT_EQ(&set.method(w.name("empty")), &false_);
    EXPECT_TRUE(set[id.index][id.__type__][id.memberOf][id.index].has(std.Index));
}

////////////
// Proof of concept trie class
class Trie
{
    struct Node
    {
        Node() = default;
        ~Node();

        char m_data = 0;
        std::map<char, Node*> m_children;
        int m_isLeaf = false;
    };

public:
    Trie();
    bool empty();
    void insert(const std::string& word);
    int search(const std::string& word);
    void remove(const std::string& word);
    void print();

private:
    void printCb(Node* node);
    void removeCb(Node& node, const std::string& key, int depth);

    std::unique_ptr<Node> m_root;
};

Trie::Node::~Node()
{
    for (auto& pair : m_children) {
        delete pair.second;
    }
}

Trie::Trie()
{
    m_root = std::make_unique<Node>();
}

bool Trie::empty()
{
    return m_root->m_children.empty();
}

void Trie::insert(const std::string& word)
{
    Node* currentNode = m_root.get();
    char lastChar     = 0;

    for (char ch : word) {
        Node*& children = currentNode->m_children[ch];
        if (children == nullptr) {
            children = new Node();
        }
        currentNode = children;
        lastChar    = ch;
    }
    // At the end of the word, mark this node as the leaf node
    currentNode->m_isLeaf = 1;
    currentNode->m_data   = lastChar;
}

int Trie::search(const std::string& word)
{
    // Searches for word in the Trie
    Node* currentNode = m_root.get();

    for (char ch : word) {
        auto chFindIt = currentNode->m_children.find(ch);
        if (chFindIt == currentNode->m_children.end())
            return 0;
        currentNode = chFindIt->second;
    }
    if (currentNode->m_isLeaf == 1)
        return 1;

    return 0;
}
void Trie::remove(const std::string& word)
{
    removeCb(*m_root, word, 0);
}

void Trie::removeCb(Node& node, const std::string& key, int depth)
{
    if (depth == key.length()) {
        node.m_isLeaf = false;
        return;
    }

    char ch       = key[depth];
    auto chFindIt = node.m_children.find(ch);
    if (chFindIt == node.m_children.end()) {
        return;
    }
    Node& child = *chFindIt->second;

    removeCb(child, key, depth + 1);

    if (!child.m_isLeaf) {
        if (child.m_children.empty()) {
            delete &child;
            node.m_children.erase(chFindIt);
        }
    }
}

void Trie::print()
{
    // FIXME: this is a terrible and buggy print implementation! But actually it is not used in real code base this is just a proof of concept something don't build on this algo
    if (empty())
        return;
    printCb(m_root.get());
}

void Trie::printCb(Node* node)
{
    if (node->m_data) {
        printf("!");
    }

    for (auto& it : node->m_children) {
        printf("%c -> ", it.first);
        printCb(it.second);
    }
}

void print_search_new(Trie& trie, const std::string& word)
{
    std::cout << fmt::format("Searching for {}:", word);
    if (trie.search(word) == 0)
        std::cout << "Not Found\n";
    else
        std::cout << "Found!\n";
}
////////////

TEST_F(CellTest, TrieTest)
{
    Trie trie;
    trie.insert("hello");
    trie.insert("hi");
    trie.insert("teabag");
    trie.insert("teacan");
    print_search_new(trie, "tea");
    print_search_new(trie, "teabag");
    print_search_new(trie, "teacan");
    print_search_new(trie, "hi");
    print_search_new(trie, "hey");
    print_search_new(trie, "hello");
    trie.print();
    printf("\n");
    trie.remove("hello");
    printf("After deleting 'hello'...\n");
    trie.print();
    printf("\n");
    trie.remove("teacan");
    printf("After deleting 'teacan'...\n");
    trie.print();
    printf("\n");
}

TEST_F(CellTest, TrieMapTest)
{
    TrieMap trieMap(w, std.Number, std.Number, "testTrieMap");
    EXPECT_EQ(&trieMap[id.size], &_0_);
    auto& key1   = w.list(_0_, _1_, _2_, _3_, _4_);
    auto& value1 = id.directions.down;
    trieMap.add(key1, value1);
    EXPECT_EQ(&trieMap[id.size], &_1_);
    EXPECT_TRUE(trieMap.hasKey(key1));
    EXPECT_EQ(&trieMap.getValue(key1), &value1);
    trieMap.remove(key1);
    EXPECT_EQ(&trieMap[id.size], &_0_);
    EXPECT_FALSE(trieMap.hasKey(key1));
}

TEST_F(CellTest, StringTest)
{
    String& testStr1 = w.pools.strings.get("test");
    String& testStr2 = w.pools.strings.get("test");
    EXPECT_EQ(&testStr1, &testStr2);
    EXPECT_EQ(&testStr1.__type__(), &std.String);
    EXPECT_EQ(&testStr1[id.value].__type__(), &w.ListOf(std.Char));
    EXPECT_EQ(&testStr1[id.value], &testStr1[id.value]);
    EXPECT_EQ(&testStr1[id.value], &testStr2[id.value]);
    printAs.value(testStr1[id.value]);
    printAs.cell(testStr1[id.value]);
}

static ftxui::Color ftxAlphaColor(255, 255, 255);
static ftxui::Element colorTile(const ftxui::Color& p_color)
{
    if (&p_color == &ftxAlphaColor)
        return ftxui::text(L"╳╳") | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 2) | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 1) | ftxui::color(ftxui::Color::GrayDark) | ftxui::bgcolor(ftxui::Color::GrayLight);
    return ftxui::text("") | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 2) | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 1) | bgcolor(p_color);
}

static ftxui::Element colorTile(infocell::arc::ColorId colorId)
{
    if (colorId == infocell::arc::ColorId::alpha)
        return ftxui::text(L"╳╳") | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 2) | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 1) | ftxui::color(ftxui::Color::GrayDark) | ftxui::bgcolor(ftxui::Color::GrayLight);
    return colorTile(tui::App::arcColors[(int)colorId]);
}

static ftxui::Element renderJsonBoard(const nlohmann::json& inputRow)
{
    ftxui::Elements boardLines;
    for (auto inputRowIt = inputRow.begin(); inputRowIt != inputRow.end(); ++inputRowIt) {
        ftxui::Elements arcSetInputLine;
        for (const int colorValue : *inputRowIt) {
            arcSetInputLine.push_back(colorTile((infocell::arc::ColorId)colorValue));
        }
        boardLines.push_back(hbox(arcSetInputLine));
    }

    return vbox(boardLines);
}

static ftxui::Element renderJsonBoard(hybridarc::Grid& grid)
{
    ftxui::Elements boardLines;
    for (int y = 0; y < grid.height(); ++y) {
        ftxui::Elements arcSetInputLine;
        for (int x = 0; x < grid.width(); ++x) {
            auto& pixel = grid.getPixel(x, y);
            const ftxui::Color& ftxColor = tui::App::arcColors[pixel.color()];
            arcSetInputLine.push_back(colorTile(ftxColor));
        }
        boardLines.push_back(hbox(arcSetInputLine));
    }

    return vbox(boardLines);
}

static void printGrid(hybridarc::Grid& grid)
{
    auto document = renderJsonBoard(grid);
    auto screen   = ftxui::Screen::Create(
        ftxui::Dimension::Full(),       // Width
        ftxui::Dimension::Fit(document) // Height
    );
    ftxui::Render(screen, document);
    screen.Print();
}

static ftxui::Element renderShape(CellI& shape)
{
    int width               = static_cast<Number&>(shape["width"]).value();
    int height              = static_cast<Number&>(shape["height"]).value();
    CellI& pixelList        = shape["pixels"];
    CellI* currentPixelNode = &pixelList["first"];
    int shapePixelX         = static_cast<Number&>((*currentPixelNode)["value"]["x"]).value();
    int shapePixelY         = static_cast<Number&>((*currentPixelNode)["value"]["y"]).value();
    CellI& shapeColorTag    = shape["color"]["tag"];
    CellI& shapeColorValue  = shape["color"][shapeColorTag];
    int shapeColorNum       = static_cast<Number&>(shapeColorValue).value();

    const ftxui::Color& shapeColor = tui::App::arcColors[shapeColorNum];
    ftxui::Elements boardLines;
    for (int y = 0; y < height; ++y) {
        ftxui::Elements arcSetInputLine;
        for (int x = 0; x < width; ++x) {
            const ftxui::Color* currentColor = &ftxAlphaColor;
            if (currentPixelNode && shapePixelX == x && shapePixelY == y) {
                currentColor = &shapeColor;
                if (currentPixelNode->has("next")) {
                    currentPixelNode = &currentPixelNode->get("next");
                    shapePixelX      = static_cast<Number&>((*currentPixelNode)["value"]["x"]).value();
                    shapePixelY      = static_cast<Number&>((*currentPixelNode)["value"]["y"]).value();
                } else {
                    currentPixelNode = nullptr;
                }
            }
            arcSetInputLine.push_back(colorTile(*currentColor));
        }
        boardLines.push_back(hbox(arcSetInputLine));
    }

    return vbox(boardLines);
}

static void printVectorShape(CellI& shape)
{
    std::map<int, std::map<int, ftxui::Color>> board;

    CellI& shapeColorTag           = shape["color"]["tag"];
    CellI& shapeColorValue         = shape["color"][shapeColorTag];
    int shapeColorNum              = static_cast<Number&>(shapeColorValue).value();
    const ftxui::Color& shapeColor = tui::App::arcColors[shapeColorNum];
    int x       = static_cast<Number&>(shape["firstPixel"]["x"]).value();
    int y       = static_cast<Number&>(shape["firstPixel"]["y"]).value();
    board[x][y] = shapeColor;
    int maxX    = x;
    int maxY    = y;
    int minX    = x;
    int minY    = y;

    CellI& vectorList = shape["vectors"];
    for (CellI& vector : vectorList) {
        x += static_cast<Number&>(vector["x"]).value();
        y += static_cast<Number&>(vector["y"]).value();
        if (x > maxX) {
            maxX = x;
        }
        if (y > maxY) {
            maxY = y;
        }
        if (x < minX) {
            minX = x;
        }
        if (y < minY) {
            minY = y;
        }
        board[x][y] = shapeColor;
    }
    ftxui::Elements boardLines;
    int width  = maxX - minX + 1;
    int height = maxY - minY + 1;
    std::map<int, std::map<int, ftxui::Color>> board2;
    for (const auto& x : board) {
        for (const auto& y : x.second) {
            board2[x.first - minX][y.first - minY] = y.second;
        }
    }
    board = board2;
    for (int y = 0; y < height; ++y) {
        ftxui::Elements arcSetInputLine;
        for (int x = 0; x < width; ++x) {
            const ftxui::Color* currentColor = &ftxAlphaColor;
            if (board.contains(x) && board[x].contains(y)) {
                currentColor = &shapeColor;
            }
            arcSetInputLine.push_back(colorTile(*currentColor));
        }
        boardLines.push_back(hbox(arcSetInputLine));
    }

    auto renderedBoard = vbox(boardLines);
    auto document      = renderedBoard | ftxui::border;
    auto screen        = ftxui::Screen::Create(
        ftxui::Dimension::Fit(document), // Width
        ftxui::Dimension::Fit(document)  // Height
    );
    ftxui::Render(screen, document);
    screen.Print();
    std::cout << "\n";
}

static void printShapeList(CellI& shapeList)
{
    ftxui::Elements shapesInLine;
    const int listSize = static_cast<Number&>(shapeList["size"]).value();
    const int lastListIndex = listSize - 1;

    int i = 0;
    for (CellI& shape : shapeList) {
        auto renderedShape = renderShape(shape);
        if (i++ != lastListIndex) {
            shapesInLine.push_back(ftxui::hbox(renderedShape, ftxui::separator()));
        } else {
            shapesInLine.push_back(ftxui::hbox(renderedShape));
        }
    }

    auto document = ftxui::hbox(shapesInLine) | ftxui::border;
    auto screen   = ftxui::Screen::Create(
        ftxui::Dimension::Fit(document), // Width
        ftxui::Dimension::Fit(document) // Height
    );
    ftxui::Render(screen, document);
    screen.Print();
    std::cout << "\n";
}

static void printTask(const nlohmann::json& jsonTask)
{
    auto document = renderJsonBoard(jsonTask);
    auto screen   = ftxui::Screen::Create(
        ftxui::Dimension::Full(),       // Width
        ftxui::Dimension::Fit(document) // Height
    );
    ftxui::Render(screen, document);
    screen.Print();
}

static void debugShapePixels(CellI& frame)
{
    World& w = frame.w;
    ID& id   = w.id;

    static CellI& ShapePixelStruct = w.getStruct("arc::ShapePixel");

    Object& shapePixels    = static_cast<Object&>(frame["shapePixels"]);
    CellI* previousUpPixel = nullptr;
    CellI* upPixel         = nullptr;
    CellI* leftPixel       = nullptr;
    CellI* firstShapePixel = nullptr;
    const int height       = static_cast<Number&>(frame["height"]).value();
    const int width        = static_cast<Number&>(frame["width"]).value();

    for (int y = 0; y < height; ++y) {
        Object& colX = static_cast<Object&>(shapePixels.method(w.name("getValue"), { id.key, w.pools.numbers.get(y) }));
        for (int x = 0; x < width; ++x) {
            CellI& shapePixel = colX.method(w.name("getValue"), { id.key, w.pools.numbers.get(x) });
            if (!firstShapePixel) {
                firstShapePixel = &shapePixel;
            }
            if (leftPixel) {
                (*leftPixel).set("right", shapePixel);
                shapePixel.set("left", *leftPixel);
            }
            if (upPixel) {
                (*upPixel).set("down", shapePixel);
                shapePixel.set("up", *upPixel);
            }

            CellI& currentShape = shapePixel["shape"];
            CellI& pixel        = shapePixel["pixel"];

            if (currentShape.missing("pixels")) {
                currentShape.set("pixels", *new List(w, ShapePixelStruct));
            }
            List& shapePixelList = static_cast<List&>(currentShape["pixels"]);
            shapePixelList.add(shapePixel["pixel"]);

            // stepping
            if (pixel.missing("left")) {
                // first column
                previousUpPixel = &shapePixel;
            }
            if (pixel.has("right")) {
                leftPixel = &shapePixel;
                if (upPixel) {
                    upPixel = &(*upPixel)["right"];
                }
            } else {
                // last column
                leftPixel = nullptr;
                if (previousUpPixel) {
                    upPixel = previousUpPixel;
                }
            }
        }
    }
}


TEST_F(CellTest, FrameTest)
{
    auto& FrameStruct     = getStruct("arc::Frame");
    auto& rotationDir_45  = getVariable("arc::RotationDir::Degree_45");
    auto& rotationDir_90  = getVariable("arc::RotationDir::Degree_90");
    auto& rotationDir_135 = getVariable("arc::RotationDir::Degree_135");
    auto& rotationDir_180 = getVariable("arc::RotationDir::Degree_180");
    auto& rotationDir_225 = getVariable("arc::RotationDir::Degree_225");
    auto& rotationDir_270 = getVariable("arc::RotationDir::Degree_270");
    auto& rotationDir_315 = getVariable("arc::RotationDir::Degree_315");

    const auto& printPixels = [this](CellI& pixelList) -> std::string {
        std::stringstream ss;
        for (CellI& arcPixel : pixelList) {
            ss << fmt::format("[{}, {}]", arcPixel["x"].label(), arcPixel["y"].label());
        }

        return ss.str();
    };

    // 0 7 7
    // 7 7 7
    // 0 7 7
    nativearc::Grid inputGrid1("inputGrid1", "[[0, 7, 7], [7, 7, 7], [0, 7, 7]]");
    hybridarc::Grid grid1(w, inputGrid1);
    printGrid(grid1);
    Object frame1(w, FrameStruct, w.name("constructor"), { "grid", grid1 });
    frame1.method("process");
    debugShapePixels(frame1);
    printAs.value(frame1["shapes"]["size"], "frame[shapes][size]");
    EXPECT_EQ(&frame1["shapes"]["size"], &_3_);
    printShapeList(frame1["shapes"]);
    Object& shape1_2     = static_cast<Object&>(frame1["shapes"]["first"]["next"]["value"]);
    auto& shape1_2pixels = shape1_2["pixels"];
    //                                      |x  y |x  y |x  y
    EXPECT_EQ(printPixels(shape1_2pixels),       "[1, 0][2, 0]" \
                                           "[0, 1][1, 1][2, 1]" \
                                                 "[1, 2][2, 2]");
    auto& vectorShape1_2 = static_cast<Object&>(shape1_2.method("toVectorShape"));
    CellI& vectorShape1_2_1v = vectorShape1_2["vectors"]["first"]["value"];
    EXPECT_EQ(&vectorShape1_2_1v["x"], &_1_);
    EXPECT_EQ(&vectorShape1_2_1v["y"], &_0_);
    CellI& vectorShape1_2_2v = vectorShape1_2["vectors"]["first"]["next"]["value"];
    EXPECT_EQ(&vectorShape1_2_2v["x"], &w.pools.numbers.get(-2));
    EXPECT_EQ(&vectorShape1_2_2v["y"], &_1_);
    printVectorShape(vectorShape1_2);
    CellI& rotated_45 = vectorShape1_2.method(w.name("rotate"), { "rotationDir", rotationDir_45 });
    printVectorShape(rotated_45);
    CellI& rotated_90 = vectorShape1_2.method(w.name("rotate"), { "rotationDir", rotationDir_90 });
    printVectorShape(rotated_90);
    CellI& rotated_180 = vectorShape1_2.method(w.name("rotate"), { "rotationDir", rotationDir_180 });
    printVectorShape(rotated_180);
    CellI& rotated_270 = vectorShape1_2.method(w.name("rotate"), { "rotationDir", rotationDir_270 });
    printVectorShape(rotated_270);

    // 7 0 0
    // 0 7 0
    // 0 0 7
    nativearc::Grid inputGrid2("inputGrid2", "[[7, 0, 0], [0, 7, 0], [0, 0, 7]]");
    hybridarc::Grid grid2(w, inputGrid2);
    printGrid(grid2);
    Object frame2(w, FrameStruct, w.name("constructor"), { "grid", grid2 });
    frame2.method("process");
    debugShapePixels(frame2);
    printAs.value(frame2["shapes"]["size"], "frame[shapes][size]");
    EXPECT_EQ(&frame2["shapes"]["size"], &_5_);
    printShapeList(frame2["shapes"]);
    auto& shape2_1pixels = frame2["shapes"]["first"]["value"]["pixels"];
    //                                      |x  y |x  y |x  y
    EXPECT_EQ(printPixels(shape2_1pixels), "[0, 0]");

    auto& shape2_2pixels = frame2["shapes"]["first"]["next"]["value"]["pixels"];
    //                                      |x  y |x  y |x  y
    EXPECT_EQ(printPixels(shape2_2pixels),       "[1, 0][2, 0]"
                                                 "[2, 1]");

    auto& shape2_3pixels = frame2["shapes"]["first"]["next"]["next"]["value"]["pixels"];
    //                                      |x  y |x  y |x  y
    EXPECT_EQ(printPixels(shape2_3pixels), "[0, 1]"
                                           "[0, 2][1, 2]");

    // 7 0 7
    // 7 0 7
    // 7 7 7
    nativearc::Grid inputGrid3("inputGrid3", "[" \
                                                     "[7, 0, 7]," \
                                                     "[7, 0, 7]," \
                                                     "[7, 7, 7]]");
    hybridarc::Grid grid3(w, inputGrid3);
    printGrid(grid3);
    Object frame3(w, FrameStruct, w.name("constructor"), { "grid", grid3 });
    frame3.method("process");
    debugShapePixels(frame3);
    printAs.value(frame3["shapes"]["size"], "frame[shapes][size]");
    EXPECT_EQ(&frame3["shapes"]["size"], &_2_);
    printShapeList(frame3["shapes"]);
    auto& shape3_1pixels = frame3["shapes"]["first"]["value"]["pixels"];
    //                                      |x  y |x  y |x  y
    EXPECT_EQ(printPixels(shape3_1pixels), "[0, 0]"    "[2, 0]" \
                                           "[0, 1]"    "[2, 1]" \
                                           "[0, 2][1, 2][2, 2]");
}

TEST_F(CellTest, DISABLED_ArcTaskTest)
{
    auto& frameStruct                    = getStruct("arc::Frame");
    static const std::string arcFilePath = INFOCELL_ORIGARC_FILEPATH "007bbfb7.json";
    auto jsonTask                        = json::parse(std::ifstream(arcFilePath));
    auto document                        = renderJsonBoard(jsonTask["/test/0/input"_json_pointer]);
    auto screen                          = ftxui::Screen::Create(
        ftxui::Dimension::Full(),       // Width
        ftxui::Dimension::Fit(document) // Height
    );
    ftxui::Render(screen, document);
    screen.Print();

    infocell::arc::Task arcTaskLoader(w, "007bbfb7", jsonTask);
    CellI& arcTask = arcTaskLoader.m_cellTask;

    Object frame(w, frameStruct, w.name("constructor"), { "grid", arcTask["challenge"]});
    frame.method("process");
    printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
    printShapeList(frame["shapes"]);
}

TEST_F(CellTest, DISABLED_ArcTaskFromArcPrize)
{
    const auto examineTask = [this](const nlohmann::json& allTask, const std::string& riddleId, const std::string& taskPath, const std::vector<std::string>& cellPaths) {
        auto& frameStruct             = getStruct("arc::Frame");
        std::string jsonRiddlePathStr = "/";
        jsonRiddlePathStr += riddleId;
        json::json_pointer jsonRiddlePath(jsonRiddlePathStr);
        auto jsonRiddle = allTask[jsonRiddlePath];
        json::json_pointer jsonTaskPath(taskPath);
        auto jsonTask = jsonRiddle[jsonTaskPath];

        printTask(jsonRiddle[jsonTaskPath]);

        infocell::arc::Task arcTaskLoader(w, riddleId, jsonRiddle);
        CellI* arcTaskPtr = &arcTaskLoader.m_cellTask;
        for (const auto& cellPath : cellPaths) {
            arcTaskPtr = &(*arcTaskPtr)[cellPath];
        }
        CellI& arcTask = *arcTaskPtr;

        Object frame(w, frameStruct, w.name("constructor"), { "grid", arcTask });
        frame.method("process");
        printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
        printShapeList(frame["shapes"]);
    };

    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    auto allTask                         = json::parse(std::ifstream(arcFilePath));

    examineTask(allTask, "0ca9ddb6", "/test/0/input", { "challenge" });
    examineTask(allTask, "0ca9ddb6", "/train/0/input", { "examples", "first", "value", "input" });
    examineTask(allTask, "0ca9ddb6", "/train/0/output", { "examples", "first", "value", "output" });
}

std::string getArcColorName(CellI& hybridColor)
{
    CellI& colorTag                 = hybridColor["tag"];
    CellI& colorValue               = hybridColor[colorTag];
    infocell::arc::ColorId colorNum = static_cast<infocell::arc::ColorId>(static_cast<Number&>(colorValue).value());

    return infocell::arc::getArcColorName(colorNum);
}

TEST_F(CellTest, DISABLED_ArcTaskFromArcPrizeExamineTrainPair)
{
    const auto examineTrainPair = [this](const nlohmann::json& allTask, const std::string& riddleId, int trainNum) {
        auto& frameStruct             = getStruct("arc::Frame");
        std::string jsonRiddlePathStr = "/";
        jsonRiddlePathStr += riddleId;
        json::json_pointer jsonRiddlePath(jsonRiddlePathStr);
        auto jsonRiddle = allTask[jsonRiddlePath];
        std::string exampleInputPath = fmt::format("/train/{}/input", trainNum);
        std::string exampleOutputPath = fmt::format("/train/{}/output", trainNum);
        std::vector<std::string> cellInputPath = { "examples", "first" };
        std::vector<std::string> cellOutputPath = { "examples", "first" };
        for (int i = 0; i < trainNum; ++i) {
            cellInputPath.push_back("next");
            cellOutputPath.push_back("next");
        }
        cellInputPath.push_back("value");
        cellOutputPath.push_back("value");
        cellInputPath.push_back("input");
        cellOutputPath.push_back("output");

        json::json_pointer jsonInputTaskPath(exampleInputPath);
        json::json_pointer jsonOutputTaskPath(exampleOutputPath);
        auto jsonInputTask = jsonRiddle[jsonInputTaskPath];
        auto jsonOutputTask = jsonRiddle[jsonOutputTaskPath];

        printTask(jsonRiddle[jsonInputTaskPath]);
        printTask(jsonRiddle[jsonOutputTaskPath]);

        CellI* inputGridPtr  = nullptr;
        CellI* inputShapesPtr   = nullptr;
        CellI* outputGridPtr = nullptr;
        CellI* outputShapesPtr  = nullptr;

        infocell::arc::Task arcTaskLoader(w, riddleId, jsonRiddle);
        {
            CellI* arcTaskPtr = &arcTaskLoader.m_cellTask;
            for (const auto& cellPath : cellInputPath) {
                arcTaskPtr = &(*arcTaskPtr)[cellPath];
            }
            inputGridPtr = arcTaskPtr;
            CellI& arcTask  = *arcTaskPtr;

            Object frame(w, frameStruct, w.name("constructor"), { "grid", arcTask });
            frame.method("process");
            debugShapePixels(frame);
            inputShapesPtr = &frame["shapes"];
            printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
            printShapeList(frame["shapes"]);
        }
        {
            CellI* arcTaskPtr = &arcTaskLoader.m_cellTask;
            for (const auto& cellPath : cellOutputPath) {
                arcTaskPtr = &(*arcTaskPtr)[cellPath];
            }
            outputGridPtr = arcTaskPtr;
            CellI& arcTask   = *arcTaskPtr;

            Object frame(w, frameStruct, w.name("constructor"), { "grid", arcTask });
            frame.method("process");
            debugShapePixels(frame);
            outputShapesPtr = &frame["shapes"];
            printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
            printShapeList(frame["shapes"]);
        }
        CellI& inputGrid     = *inputGridPtr;
        CellI& inputShapes   = *inputShapesPtr;
        CellI& outputGrid    = *outputGridPtr;
        CellI& outputShapes  = *outputShapesPtr;
        int inputGridWidth   = static_cast<Number&>(inputGrid[id.width]).value();
        int outputGridWidth  = static_cast<Number&>(outputGrid[id.width]).value();
        int inputGridHeight  = static_cast<Number&>(inputGrid[id.height]).value();
        int outputGridHeight = static_cast<Number&>(outputGrid[id.height]).value();
        int inputShapesNum   = static_cast<Number&>(inputShapes[id.size]).value();
        int outputShapesNum  = static_cast<Number&>(outputShapes[id.size]).value();
        if (inputGridWidth == outputGridWidth && inputGridHeight == outputGridHeight && outputShapesNum > inputShapesNum) {
            for (CellI& shape : inputShapes) {
                std::cout << "DDDD input shape color: " << getArcColorName(shape["color"]) << ", size: " << static_cast<Number&>(shape["pixels"]["size"]).value() << std::endl;
            }
            for (CellI& shape : outputShapes) {
                std::cout << "DDDD output shape color: " << getArcColorName(shape["color"]) << ", size: " << static_cast<Number&>(shape["pixels"]["size"]).value() << std::endl;
            }
        }
    };

    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    auto allTask                         = json::parse(std::ifstream(arcFilePath));

    examineTrainPair(allTask, "0ca9ddb6", 0);
}

TEST_F(CellTest, LoadAllArcTask)
{
    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    infocell::arc::TaskSet taskSet(w, INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME);
    for (auto& task : taskSet.m_tasks) {
        std::cout <<
            "id: " << task.first <<
            ", examples num:" << static_cast<List&>(task.second.m_cellExamplesList).size() <<
            ", tests num:" << static_cast<List&>(task.second.m_cellTestsList).size() << std::endl;
        std::cout <<"   examples:" << std::endl;
        for (CellI& example : task.second.m_cellExamplesList) {
            std::cout <<
                "    size " << static_cast<hybridarc::Grid&>(example["input"]).width() << "x" << static_cast<hybridarc::Grid&>(example["input"]).height() <<
                " -> " << static_cast<hybridarc::Grid&>(example["output"]).width() << "x" << static_cast<hybridarc::Grid&>(example["output"]).height() << std::endl;
        }
        std::cout << "   tests:" << std::endl;
        for (CellI& example : task.second.m_cellTestsList) {
            std::cout << "    size " << static_cast<hybridarc::Grid&>(example["input"]).width() << "x" << static_cast<hybridarc::Grid&>(example["input"]).height() << std::endl;
        }
    }
}

TEST_F(CellTest, LoadThoseArcTaskWhereInputSizeEqOutputSize)
{
    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    infocell::arc::TaskSet taskSet(w, INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME);
    for (auto& task : taskSet.m_tasks) {
        bool allSameSize = false;
        for (CellI& example : task.second.m_cellExamplesList) {
            int inputWidth  = static_cast<hybridarc::Grid&>(example["input"]).width();
            int inputHeight = static_cast<hybridarc::Grid&>(example["input"]).height();
            int outputWidth = static_cast<hybridarc::Grid&>(example["output"]).width();
            int outputHeight = static_cast<hybridarc::Grid&>(example["output"]).height();
            if (inputWidth == outputWidth && inputHeight == outputHeight) {
                allSameSize = true;
            } else {
                allSameSize = false;
                break;
            }
        }
        if (!allSameSize) {
            continue;
        }
        std::cout << "id: " << task.first << ", examples num:" << static_cast<List&>(task.second.m_cellExamplesList).size() << ", tests num:" << static_cast<List&>(task.second.m_cellTestsList).size() << std::endl;
        std::cout << "   examples:" << std::endl;
    }
}

TEST_F(CellTest, ArcTaskFromArcPrizeExamineTrainPairSketchCpp)
{
    const auto examineTrainPair = [this](const nlohmann::json& allTask, const std::string& riddleId, int trainNum) {
        auto& frameStruct             = getStruct("arc::Frame");
        std::string jsonRiddlePathStr = "/";
        jsonRiddlePathStr += riddleId;
        json::json_pointer jsonRiddlePath(jsonRiddlePathStr);
        auto jsonRiddle                         = allTask[jsonRiddlePath];
        std::string exampleInputPath            = fmt::format("/train/{}/input", trainNum);
        std::string exampleOutputPath           = fmt::format("/train/{}/output", trainNum);
        std::vector<std::string> cellInputPath  = { "examples", "first" };
        std::vector<std::string> cellOutputPath = { "examples", "first" };
        for (int i = 0; i < trainNum; ++i) {
            cellInputPath.push_back("next");
            cellOutputPath.push_back("next");
        }
        cellInputPath.push_back("value");
        cellOutputPath.push_back("value");
        cellInputPath.push_back("input");
        cellOutputPath.push_back("output");

        json::json_pointer jsonInputTaskPath(exampleInputPath);
        json::json_pointer jsonOutputTaskPath(exampleOutputPath);
        auto jsonInputTask  = jsonRiddle[jsonInputTaskPath];
        auto jsonOutputTask = jsonRiddle[jsonOutputTaskPath];

        printTask(jsonRiddle[jsonInputTaskPath]);
        printTask(jsonRiddle[jsonOutputTaskPath]);

        CellI* inputGridPtr    = nullptr;
        CellI* inputShapesPtr  = nullptr;
        CellI* outputGridPtr   = nullptr;
        CellI* outputShapesPtr = nullptr;

        infocell::arc::Task arcTaskLoader(w, riddleId, jsonRiddle);
        CellI* arcTaskPtr = nullptr;
        {
            arcTaskPtr = &arcTaskLoader.m_cellTask;
            for (const auto& cellPath : cellInputPath) {
                arcTaskPtr = &(*arcTaskPtr)[cellPath];
            }
            inputGridPtr        = arcTaskPtr;
            std::cout << "";
        }
        CellI& inputGrid = *arcTaskPtr;
        {
            arcTaskPtr = &arcTaskLoader.m_cellTask;
            for (const auto& cellPath : cellOutputPath) {
                arcTaskPtr = &(*arcTaskPtr)[cellPath];
            }
            outputGridPtr  = arcTaskPtr;
            CellI& arcTask = *arcTaskPtr;
        }
        CellI& outputGrid = *arcTaskPtr;
        for (CellI& arcPixel : inputGrid["pixels"]) {
            //                std::cout << fmt::format("[{}, {}]", arcPixel["x"].label(), arcPixel["y"].label());
            // pixelHashList = arcPixel.hashList();
            List pixelContent(w, arc.Pixel);
            pixelContent.add(arcPixel[id.coordinates.x]);
            pixelContent.add(arcPixel[id.coordinates.y]);

            CellI& outputColor = static_cast<TrieMap&>(outputGrid["pixelsMap"]).getValue(pixelContent);
            if (&outputColor != &arcPixel["color"]) {
                std::cout << "DDDD removedPixel: " << fmt::format("[{}, {}, {}]\n", arcPixel["x"].label(), arcPixel["y"].label(), arcPixel["color"].label());
            }
        }
        for (CellI& arcPixel : outputGrid["pixels"]) {
            //                std::cout << fmt::format("[{}, {}]", arcPixel["x"].label(), arcPixel["y"].label());
            // pixelHashList = arcPixel.hashList();
            List pixelContent(w, arc.Pixel);
            pixelContent.add(arcPixel[id.coordinates.x]);
            pixelContent.add(arcPixel[id.coordinates.y]);

            CellI& inputColor = static_cast<TrieMap&>(inputGrid["pixelsMap"]).getValue(pixelContent);
            if (&inputColor != &arcPixel["color"]) {
                std::cout << "DDDD addedPixel: " << fmt::format("[{}, {}, {}]\n", arcPixel["x"].label(), arcPixel["y"].label(), arcPixel["color"].label());
            }
        }
#if 0
                vector<vector<int>> findDifference(vector<int>& nums1, vector<int>& nums2)
                {
                    vector<vector<int>> ret(2);
                    auto& ret0 = ret[0];
                    auto& ret1 = ret[1];

                    std::set<int> nums1Set;
                    for (auto num : nums1) {
                        nums1Set.insert(num);
                    }

                    std::set<int> nums2Set;
                    for (auto num : nums2) {
                        nums2Set.insert(num);
                    }

                    for (auto num : nums1Set) {
                        if (!nums2Set.contains(num)) {
                            ret0.push_back(num);
                        }
                    }
                    for (auto num : nums2Set) {
                        if (!nums1Set.contains(num)) {
                            ret1.push_back(num);
                        }
                    }
                    return ret;
                }
                template<class T>
                struct SetDifference
                {
                    Set<T> removedPixels;
                    Set<T> addedPixels;
                };
                findDifference(hybrid::Grid& inputGrid, hybrid::Grid& outputGrid) -> SetDifference<Pixel>
                {
                    TrieMap<List, Pixel> inputPixelMap;
                    TrieMap<List, Pixel> outputPixelMap;
                    inputGridIt = inputGrid.GetEnumerator();
                    forEach(inputGrid["pixels"], [this](CellI& arcPixel, int, bool&) {
                        pixelHashList = arcPixel.hashList();
                        inputPixelMap.insert(pixelHashList, pixel);
                    });
                    forEach(inputPixelMap["pixels"], [this](CellI& arcPixel, int, bool&) {
                        pixelHashList = arcPixel.hashList();
                        outputPixelMap.insert(pixelHashList, pixel);
                    });
                    forEach(inputPixelMap["list"], [this](CellI& kvPair, int, bool&) {
                        if (not outputPixelMap.hasKey(kvPair.key)) {
                            removedPixels.insert(kvPair);
                        }
                    });
                    forEach(outputPixelMap["list"], [this](CellI& kvPair, int, bool&) {
                        if (not inputPixelMap.hasKey(kvPair.key)) {
                            addedPixels.insert(kvPair);
                        }
                    });
                }

#endif
    };

    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    auto allTask                         = json::parse(std::ifstream(arcFilePath));

    examineTrainPair(allTask, "0ca9ddb6", 0);
}

TEST_F(CellTest, DISABLED_ArcTaskFromArcPrizeExamineAllTrainPair)
{
    const auto examineTrainPair = [this](const nlohmann::json& allTask, int trainNum) {
        auto& frameStruct = getStruct("arc::Frame");
        int i             = 0;
        for (json::const_iterator it = allTask.begin(); it != allTask.end(); ++it) {
            std::string jsonRiddlePathStr = "/";
            jsonRiddlePathStr += it.key();
            json::json_pointer jsonRiddlePath(jsonRiddlePathStr);
            auto jsonRiddle                         = allTask[jsonRiddlePath];
            std::string exampleInputPath            = fmt::format("/train/{}/input", trainNum);
            std::string exampleOutputPath           = fmt::format("/train/{}/output", trainNum);
            std::vector<std::string> cellInputPath  = { "examples", "first" };
            std::vector<std::string> cellOutputPath = { "examples", "first" };
            for (int i = 0; i < trainNum; ++i) {
                cellInputPath.push_back("next");
                cellOutputPath.push_back("next");
            }
            cellInputPath.push_back("value");
            cellOutputPath.push_back("value");
            cellInputPath.push_back("input");
            cellOutputPath.push_back("output");

            json::json_pointer jsonInputTaskPath(exampleInputPath);
            json::json_pointer jsonOutputTaskPath(exampleOutputPath);
            auto jsonInputTask  = jsonRiddle[jsonInputTaskPath];
            auto jsonOutputTask = jsonRiddle[jsonOutputTaskPath];

//            printTask(jsonRiddle[jsonInputTaskPath]);
//            printTask(jsonRiddle[jsonOutputTaskPath]);

            CellI* inputGridPtr  = nullptr;
            CellI* outputGridPtr = nullptr;

            infocell::arc::Task arcTaskLoader(w, it.key(), jsonRiddle);
            {
                CellI* arcTaskPtr = &arcTaskLoader.m_cellTask;
                for (const auto& cellPath : cellInputPath) {
                    arcTaskPtr = &(*arcTaskPtr)[cellPath];
                }
                inputGridPtr = arcTaskPtr;

                Object frame(w, frameStruct, w.name("constructor"), { "grid", *inputGridPtr });
                frame.method("process");
                debugShapePixels(frame);
                // printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
                // printShapeList(frame["shapes"]);
            }
            {
                CellI* arcTaskPtr = &arcTaskLoader.m_cellTask;
                for (const auto& cellPath : cellOutputPath) {
                    arcTaskPtr = &(*arcTaskPtr)[cellPath];
                }
                outputGridPtr = arcTaskPtr;

                Object frame(w, frameStruct, w.name("constructor"), { "grid", *outputGridPtr });
                frame.method("process");
                debugShapePixels(frame);
                // printAs.value(frame["shapes"]["size"], "frame[shapes][size]");
                // printShapeList(frame["shapes"]);
            }
            CellI& inputGrid  = *inputGridPtr;
            CellI& outputGrid = *outputGridPtr;
            if (&inputGrid[id.width] == &outputGrid[id.width] && &inputGrid[id.height] == &outputGrid[id.height]) {
                std::cout << i << " " << it.key() << std::endl;
            }
            ++i;
        }
    };

    static const std::string arcFilePath = INFOCELL_ARCPRIZE_PATH INFOCELL_ARC_PRIZE_TRAINING_CHALLENGES_FILENAME;
    auto allTask                         = json::parse(std::ifstream(arcFilePath));

    examineTrainPair(allTask, 0);
}

int main(int argc, char** argv)
{
    CellTest::createWorld([]() {
        World::Logger::createLogger("edge");
        World::Logger::createLogger("shapeCorners");
        World::Logger::createLogger("shapeRelations");
        World::Logger::createLogger("shapeIdGrid");
        World::Logger::createLogger("grid");

        spdlog::get("cells")->set_level(spdlog::level::trace);
        spdlog::get("compileStruct")->set_level(spdlog::level::off);
        spdlog::get("compiledSymbols")->set_level(spdlog::level::off);
        spdlog::get("toolFinder")->set_level(spdlog::level::debug);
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
    std::cout << "Constructed: " << CellI::s_constructed << ", destructed: " << CellI::s_destructed << ", live: " << CellI::s_constructed - CellI::s_destructed << std::endl;
    std::cout << "Tick count: " << CellTest::getWorld().ap.m_time.value() << std::endl;
    CellTest::freeWorld();

    return ret;
}