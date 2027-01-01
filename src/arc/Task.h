#pragma once

#include "arc/hybridcells/Grid.h"
#include <nlohmann/json.hpp>

namespace infocell {
namespace arc {

class Task
{
public:
    class GridPair
    {
    public:
        GridPair(cells::World& w, int number, const std::string& input);
        GridPair(cells::World& w, int number, const std::string& input, const std::string& output);

        const int m_number;
        native::Grid m_inputGrid;
        std::unique_ptr<native::Grid> m_outputGrid;
        cells::arc::Grid m_input;
        std::unique_ptr<cells::arc::Grid> m_output;
    };

    Task(cells::World& w, const nlohmann::json& arcJsonTask);
    Task(cells::World& w, const std::string& id, const nlohmann::json& jsonTask);

    std::string m_id;
    std::vector<GridPair> m_examples;
    std::vector<GridPair> m_tests;

    cells::CellI& m_cellTaskStruct;
    cells::CellI& m_cellExampleStruct;
    cells::Object m_cellTask;

    std::vector<cells::Object> m_cellExamples;
    std::vector<cells::Object> m_cellTests;

    cells::List m_cellExamplesList;
    cells::List m_cellTestsList;
};

class TaskSet
{
public:
    using Tasks = std::map<std::string, Task>;
    explicit TaskSet(cells::World& w) : w(w) {}
    TaskSet(cells::World& w, const std::string& filePath);
    void loadJson(const nlohmann::json& tasks);
    void addSolutionsJson(const nlohmann::json& solutions);
    void addSolutions(const std::string& filePath);

    cells::World& w;
    Tasks m_tasks;
};

} // namespace arc
} // namespace infocell
