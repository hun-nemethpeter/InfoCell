#pragma once
#include <deque>
#include <memory>

#include "Ast.h"
#include "Cells.h"

namespace infocell {
namespace cells {
class World;

class ToolFinder : public Object
{
    struct StackNode
    {
        CellI* effectPtr;
        CellI* slotItemPtr;
        CellI* paramItemPtr;
    };

    // Own the generated keys and terminal records. The trie itself uses the
    // standard rootNode, children, parent and data edges.
    class ToolIndex final : public TrieMap
    {
    public:
        ToolIndex(World& w, const std::string& label);
        ~ToolIndex() override;
        CellI& store(std::unique_ptr<List> key, CellI& effect);
    };

public:
    enum class DescriptionKind
    {
        consequence,
        selfBuilder,
        solver,
        knowledge
    };

    class ConversionToolKey
    {
    public:
        ConversionToolKey(CellI& inputType, CellI& outputType);

        bool operator<(const ConversionToolKey& rhs) const;

        CellI* m_inputType;
        CellI* m_outputType;
    };

    class ConversionToolBlueprint
    {
    public:
        ConversionToolBlueprint(CellI& tool, CellI& slotId);

        bool operator<(const ConversionToolBlueprint& blueprint) const;

        CellI* m_tool;
        CellI* m_slotId;
    };

public:
    explicit ToolFinder(World& w);
    ~ToolFinder() override;

    void mergeTo(ToolFinder& target);
    List& serializeEffect(CellI& effect, DescriptionKind kind = DescriptionKind::knowledge);
    void add(CellI& tool);
    void addPrompt(CellI& prompt);
    List& add(CellI& tool, CellI& description, DescriptionKind descriptionKind);
    // Return the terminal ToolEntry cells without building or activating tools.
    std::unique_ptr<List> matchEntries(CellI& description, DescriptionKind kind);
    List& findToolsByDescription(CellI& description, DescriptionKind descriptionKind);
    List* solve(CellI& equation);
    CellI& findConversionTools(CellI& from, CellI& to);
    void findConversionToolsByContainer2(ToolFinder& localContext, CellI& examples, List& result);
    std::string printConsequenceNodesAsGrapviz();
    void exploreSlotManipulations();

    struct CaptureResult
    {
        CellI* m_capturedPath  = nullptr;
        CellI* m_capturedValue = nullptr;
        CellI* m_capturedVar   = nullptr;
    };

    struct SolverStateNode;
    struct SolverState
    {
        SolverState(CellI* rootNode, ToolFinder& toolFinder, CellI& description);

        void run();
        SolverStateNode& startSolverNode();
        void addNextState(SolverStateNode& solverStateNode);
        void printAsDot();

        std::function<void(std::vector<std::function<void(SolverStateNode& solverNode, CellI& memberName, CellI& memberValue)>>& commandFns, SolverStateNode* solverNodePtr)> m_processFn;
        std::vector<std::function<void(SolverStateNode& solverNode, CellI& memberName, CellI& memberValue)>> m_commandFns;
        std::function<bool(CellI& cell, CellI& member)> m_filterFn;
        std::function<void(SolverStateNode& solverNode)> m_popFn;
        std::function<void(SolverStateNode& solverNode)> m_resultFn;
        ToolFinder& m_toolFinder;
        CellI& m_description;
        std::unique_ptr<SolverStateNode> m_startSolverNode;
        std::deque<SolverStateNode*> m_nextStates;
        bool m_saveCapturePaths = true;
    };

    struct SolverPointer
    {
        SolverPointer();
        SolverPointer(CellI& description);
        SolverPointer(SolverPointer* parent, CellI* cellPtr, CellI* memberNodePtr);

        CellI& memberName();
        CellI& memberValue();
        std::string printKV();
        SolverPointer step(SolverStateNode& solverStateNode, int& popCount);
        bool isLast();

        SolverPointer* m_parent = nullptr;
        CellI* m_cellPtr        = nullptr;
        CellI* m_memberNodePtr  = nullptr;
    };

    struct SolverStateNode
    {
        enum class MatchStatus
        {
            created,
            accepted,
            checked,
            failed,
            finished
        };

        enum class InputCommand
        {
            and_,
            or_,
            forHead,
            forBody,
            push
        };

        struct SubCommand
        {
            enum class Kind
            {
                nop,
                checkKey,
                checkKeyValue,
                checkAndCaptureValue
            };

            bool evaluate(ToolFinder& toolFinder, CellI*& node);
            std::string printKey1();
            std::string printKey2();

            Kind m_kind   = Kind::nop;
            CellI* m_key1 = nullptr;
            CellI* m_key2 = nullptr;
        };

        SolverStateNode(SolverState& state, SolverPointer solverPointer, CellI* nodePtr);
        SolverStateNode(SolverState& state, SolverPointer solverPointer, CellI* nodePtr, SolverStateNode& parent);

        bool checkConstValue(CellI*& node, CellI& value);
        bool checkConstKeyValue(CellI*& node, CellI& key, CellI& value);
        void checkKey(CellI& key);
        void checkAndCaptureValue(CellI& key, CellI& value);
        void checkKeyValue(CellI& key, CellI& value);
        void or_();
        void push();
        void syncMatchState(const SolverStateNode& other);
        SolverStateNode& addNext(SolverStateNode*& solverNodePtr);
        SolverStateNode& addChild();
        void initForLoopDefaultValues(CellI& currentCell);
        void addForLoopBody(SolverStateNode& forLoop);
        SolverStateNode* step();
        SolverPointer& pointer();
        void pointer(CellI& description);
        void pointer(SolverPointer& solverPointer);
        bool evaluate();
        CellI* saveCurrentPath();
        bool empty();

        SolverState& m_state;
        InputCommand m_inputCommand = InputCommand::and_;
        CellI* m_nodePtr            = nullptr;
        SolverStateNode* m_parent   = nullptr;
        std::vector<SubCommand> m_subCommands;
        std::vector<std::unique_ptr<SolverStateNode>> m_children;
        SolverPointer m_solverPointer;
        MatchStatus m_matchStatus = MatchStatus::created;
        CellI* m_capturedPath      = nullptr;
        CellI* m_capturedValue     = nullptr;
        CellI* m_capturedVar       = nullptr;
        CellI* m_expectedValue     = nullptr;
        SolverStateNode* m_forLoop = nullptr;
    };

protected:
    class BuildToolInfo
    {
    public:
        BuildToolInfo(CellI& outCell, CellI& outKey, CellI& matchedEffect, CellI& builder);

        CellI& m_outCell;
        CellI& m_outKey;
        CellI& m_matchedEffect;
        CellI& m_builder;
    };

    enum class ParamValueKind
    {
        NonParamValue,
        ConstVar,
        UnknownVar,
        Self,
        Return,
        Parameter,
        Call
    };

    struct RecombineResult
    {
        bool m_isConstantFoldingPossible = false;
        CellI* m_builderForTool;
        CellI& m_recombinedTool;
    };

    std::list<RecombineResult> recombine(ToolIndex& permutations, CellI& description);
    void exploreSlotManipulationFor(CellI& description);
    void addSolver(CellI& description, std::initializer_list<CellI*> steps);
    enum class LookupResult { builders, entries };
    std::unique_ptr<List> findMatches(CellI& description, DescriptionKind kind, LookupResult result);
    std::vector<CellI*> getSolvers(CellI& description, LookupResult result = LookupResult::builders);
    bool rememberPermutation(ToolIndex& permutations, CellI& description);
    bool isConstantFoldingPossible(CellI& description);
    CellI& doConstantFolding(CellI& description);
    Map& generateAlternativeParameterMapping(CellI& selfBuilder);
    bool checkUnknownsInTool(CellI& effect);
    std::unique_ptr<List> findBuildersForDescription(CellI& description, DescriptionKind descriptionKind);
    virtual void buildTool(const BuildToolInfo& buildToolInfo);
    enum class KeyMode { pattern, solver, permutation };
    static KeyMode keyMode(DescriptionKind kind);
    std::unique_ptr<List> descriptionKey(CellI& description, KeyMode mode, Map* memberIds = nullptr);
    void addKeyWithConstValue(List& path, CellI& key, CellI& value);
    void addKeyWithParamValue(List& path, CellI& key, CellI& value, ParamValueKind& paramValueKind);
    void addKeyWithParamValue(List& path, CellI& key, List& values);
    bool checkLiteral(CellI*& node, CellI& value);
    bool checkConstValue(CellI*& node, CellI& value);
    bool checkConstKeyValue(CellI*& node, CellI& key, CellI& value);
    virtual List& createBuilder(CellI& tool, Map& memberIds, bool hasReturnInEffect);
    void createConversionToolFromBlueprint(CellI& from, CellI& to, ConversionToolBlueprint& blueprint, List& results);
    void findConversionToolsByType(CellI& from, CellI& to, List& results);
    void findConversionToolsByContainer(CellI& from, CellI& to, List& results);
    std::string printTool(CellI& tool);
    ToolIndex& indexFor(DescriptionKind descriptionKind);

    ID& id;
    Std& std;
    ToolIndex m_consequences;
    ToolIndex m_selfBuilders;
    ToolIndex m_solvers;
    ToolIndex m_knowledge;
    List m_tools;
    std::multimap<ConversionToolKey, ConversionToolBlueprint> m_conversionTools;
};

std::ostream& operator<<(std::ostream& os, const ToolFinder::DescriptionKind& descriptionKind);
std::ostream& operator<<(std::ostream& os, const ToolFinder::ConversionToolKey& key);
std::ostream& operator<<(std::ostream& os, const ToolFinder::ConversionToolBlueprint& blueprint);
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::MatchStatus& matchStatus);
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::InputCommand& inputCommand);
std::ostream& operator<<(std::ostream& os, const ToolFinder::SolverStateNode::SubCommand::Kind& kind);

} // namespace cells
} // namespace infocell