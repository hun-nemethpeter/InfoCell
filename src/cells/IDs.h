#pragma once
#include "Cells.h"

namespace infocell {
namespace cells {

class World;
class Pools;

class ID
{
    World& w;
    friend class Pools;

public:
    class Direction
    {
    public:
        Direction(World& w);
        String& up;
        String& down;
        String& left;
        String& right;
    };

    class Coordinates
    {
    public:
        Coordinates(World& w);
        String& x;
        String& y;
    };

    ID(World& w);

    Direction directions;
    Coordinates coordinates;

    String& __type__;
    String& activationState;
    String& argument;
    String& associatedTypes;
    String& ast;
    String& asts;
    String& bindings;
    String& blue;
    String& break_;
    String& builder;
    String& builders;
    String& cases;
    String& cell;
    String& children;
    String& color;
    String& compiled;
    String& compiledStruct;
    String& compiledType;
    String& condition;
    String& consequences;
    String& constructor;
    String& container;
    String& continue_;
    String& currentFn;
    String& currentParam;
    String& currentStruct;
    String& data;
    String& declaration;
    String& description;
    String& destructor;
    String& effect;
    String& else_;
    String& emptyObject;
    String& enum_;
    String& enums;
    String& enumType;
    String& entries;
    String& first;
    String& for_;
    String& fullyQualifiedName;
    String& functions;
    String& globalScope;
    String& green;
    String& height;
    String& id;
    String& idScope;
    String& incomplete;
    String& index;
    String& input;
    String& instanceOf;
    String& instances;
    String& instructions;
    String& isConstructor;
    String& iterator;
    String& key;
    String& keyType;
    String& knowledge;
    String& last;
    String& lastOp;
    String& lhs;
    String& link;
    String& list;
    String& listType;
    String& localScope;
    String& localVars;
    String& member;
    String& memberIds;
    String& memberMapping;
    String& memberOf;
    String& members;
    String& method;
    String& methods;
    String& name;
    String& new_;
    String& next;
    String& node;
    String& nodeType;
    String& objectType;
    String& op;
    String& ops;
    String& originalKey;
    String& other;
    String& output;
    String& owner;
    String& parameter;
    String& parameters;
    String& parametersType;
    String& parent;
    String& parentFunction;
    String& path;
    String& pixels;
    String& pixelsMap;
    String& pop;
    String& previous;
    String& primitiveTool;
    String& process;
    String& prompt;
    String& push;
    String& red;
    String& relation;
    String& resolvedScope;
    String& result;
    String& return_;
    String& returnType;
    String& rhs;
    String& role;
    String& rootNode;
    String& scope;
    String& scopes;
    String& self;
    String& selfBuilders;
    String& sign;
    String& size;
    String& slotKeyList;
    String& solver;
    String& solvers;
    String& stack;
    String& state;
    String& statement;
    String& static_;
    String& status;
    String& structs;
    String& structType;
    String& symbol;
    String& symbols;
    String& tag;
    String& target;
    String& templateId;
    String& templateParams;
    String& then;
    String& tool;
    String& toolFinder;
    String& tools;
    String& throw_;
    String& traitImpls;
    String& transformedKey;
    String& type;
    String& typeAliases;
    String& unknownInstances;
    String& unknownStructs;
    String& value;
    String& values;
    String& valueType;
    String& variable;
    String& variables;
    String& width;
};

} // namespace cells
} // namespace infocell