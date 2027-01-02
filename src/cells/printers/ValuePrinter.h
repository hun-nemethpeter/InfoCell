#pragma once

#include "cells/NodeBase.h"

#include <sstream>
#include <unordered_map>
#include <vector>

namespace infocell {
namespace cells {

class CellValuePrinter : public NodeBase
{
public:
    CellValuePrinter(World& w);
    std::string print(CellI& cell);

private:
    void printImpl(CellI& cell, int precedence = 0);
    void printValue(CellI& cell, int precedence);
    bool printOperation(CellI& cell, CellI& operation, int precedence);
    void printVariable(CellI& cell);
    void printFor(CellI& cell);
    void printBody(CellI& statement);
    void printBlock(CellI& block);
    void printStatement(CellI& statement);
    void printCall(CellI& call);
    void printSignature(CellI& function, bool qualified);
    void printStdStruct(CellI& type);
    void printList(CellI& list);
    void printMap(CellI& map, CellI& type);
    void printObject(CellI& cell);
    void printIndent();

    std::ostringstream m_ss;
    int m_indent = 0;
    int m_remaining = 0;
    std::vector<CellI*> m_path;
    std::unordered_map<CellI*, int> m_symbolIds;
    std::unordered_map<std::string, int> m_nameCounts;
};

} // namespace cells
} // namespace infocell
