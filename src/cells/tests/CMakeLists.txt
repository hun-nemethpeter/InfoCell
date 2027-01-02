add_library(cellstestbase STATIC
    CellTestBase.cc
    CellTestBase.h
    TestLib.cc
    TestLib.h
)

target_link_libraries(cellstestbase
PUBLIC
    cells-printers
    cells-lib
    gtest::gtest
    util
    fmt::fmt
    spdlog::spdlog
)

target_include_directories(cellstestbase
    PUBLIC
        ${HEADER_ROOT_DIR}
)

add_executable(cellstest
    ForControlTest.cc
    ValuePrinterTest.cc
    LocalScopeTest.cc
    PromptScopeTest.cc
    CellTest.cc
    CompilerRegressionTest.cc
    LinkedScopeTest.cc
)
add_test(NAME CellsTest COMMAND cellstest)

target_link_libraries(cellstest
PRIVATE
    nlohmann_json::nlohmann_json
    ftxui::ftxui

    arc-hybridcells-lib
    cellstestbase
    config
    tuilib
)

add_executable(ToolFinderTest
    ToolFinderTest.cc
)
add_test(NAME ToolFinder COMMAND ToolFinderTest)

target_link_libraries(ToolFinderTest
PRIVATE
    cellstestbase
    tuilib
)