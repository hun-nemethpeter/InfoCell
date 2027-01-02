#include "Cells.h"
#include "OpActivator.h"
#include "World.h"

#include <algorithm>
#include <utility>

#pragma warning(disable : 4996)
#include <utf8.h>
#include "printers/ValuePrinter.h"

namespace infocell {
namespace cells {
using InitPhase = World::InitPhase;
#ifdef INFOCELL_GRAPH
void CellRegistry::detach(CellI* op)
{
    auto it = cached.find(op);
    if (it == cached.end()) return;
    auto& set = readers.at(it->second);
    set.erase(op);
    if (set.empty()) readers.erase(it->second);
    cached.erase(it);
}

void CellRegistry::cacheGet(CellI& op, CellI& value)
{
    detach(&op);
    cached[&op] = &value;
    readers[&value].insert(&op);
}

void CellRegistry::remove(CellI* cell)
{
    detach(cell);
    auto references = readers.find(cell);
    if (references != readers.end()) {
        for (auto* op : references->second) {
            auto& key = op->w.id.value;
            if (op->has(key) && &op->get(key) == cell) op->erase(key);
            cached.erase(op);
        }
        readers.erase(references);
    }
    auto it = ids.find(cell);
    if (it == ids.end()) return;
    cells[it->second] = nullptr;
    ids.erase(it);
}
#endif
#pragma region CellI
// ============================================================================
int CellI::s_constructed = 0;
int CellI::s_destructed  = 0;

CellI::CellI(World& w) :
    w(w)
{
#ifdef INFOCELL_GRAPH
    w.registry.add(this);
#endif
    s_constructed += 1;
}

CellI::CellI(World& w, const std::string& label) :
    w(w), m_label(label)
{
#ifdef INFOCELL_GRAPH
    w.registry.add(this);
#endif
    s_constructed += 1;
}

CellI::CellI(const CellI& rhs) :
    w(rhs.w), m_label(rhs.m_label)
{
    throw "Unexpected cell copy";
}

CellI::~CellI()
{
#ifdef INFOCELL_GRAPH
    w.registry.remove(this);
#endif
    s_destructed += 1;
}

bool CellI::has(const std::string& key)
{
    return has(w.name(key));
}

void CellI::set(const std::string& key, CellI& value)
{
    set(w.name(key), value);
}

void CellI::erase(const std::string& key)
{
    erase(w.name(key));
}

CellI& CellI::operator[](const std::string& key)
{
    return (*this)[w.name(key)];
}

bool CellI::missing(const std::string& key)
{
    return !has(w.name(key));
}

CellI& CellI::get(const std::string& key)
{
    return (*this)[w.name(key)];
}

bool CellI::missing(CellI& key)
{
    return !has(key);
}

CellI& CellI::get(CellI& key)
{
    return (*this)[key];
}

CellI& CellI::__type__()
{
    return (*this)[w.id.__type__];
}

CellI& CellI::membersList()
{
    return __type__()[w.id.members][w.id.list];
}

void CellI::eval()
{
    return (*this)();
}

void CellI::copyMemberFrom(CellI& from, CellI& id)
{
    if (from.has(id)) {
        set(id, from[id]);
    }
}

std::string CellI::label() const
{
    return m_label;
}

void CellI::label(const std::string& label)
{
    m_label = label;
}

std::string CellI::printAsValue()
{
    CellValuePrinter valuePrinter(w);

    return valuePrinter.print(*this);
}

bool CellI::isA(CellI& ptype)
{
    return &__type__() == &ptype || (__type__().has(w.id.memberOf) && __type__()[w.id.memberOf][w.id.index].has(ptype));
}

bool CellI::operator==(CellI& rhs)
{
    if (this == &rhs) {
        return true;
    }
    if (&__type__() != &rhs.__type__()) {
        return false;
    }

    for (CellI& memberKV : membersList()) {
        CellI& key = memberKV[w.id.key];

        bool hasLeftMember = has(key);
        if (hasLeftMember != rhs.has(key)) {
            return false;
        }
        if (hasLeftMember && (&(*this)[key] != &rhs[key])) {
            return false;
        }
    }

    return true;
}

bool CellI::operator==(const CellI& rhs) const
{
    return const_cast<CellI&>(*this).operator==(const_cast<CellI&>(rhs));
}

bool CellI::operator!=(CellI& rhs)
{
    return !((*this) == rhs);
}

CellI::Iterator::Iterator(CellI* list, CellI* node) :
    m_list(list), m_node(node)
{
}

CellI& CellI::Iterator::operator*() const
{
    World& w = m_node->w;
    return (*m_node)[w.id.value];
}

CellI::Iterator& CellI::Iterator::operator++()
{
    m_node = m_node->getNextOrNullptr();

    return *this;
}

bool CellI::Iterator::operator==(const Iterator& other) const
{
    return m_node == other.m_node;
}

CellI::Iterator CellI::begin()
{
    if (has(w.id.first)) {
        return Iterator(this, &get(w.id.first));
    } else {
        return Iterator(this, nullptr);
    }
}

CellI::Iterator CellI::end()
{
    return Iterator(this, nullptr);
}

CellI* CellI::getNextOrNullptr()
{
    return has(w.id.next) ? &get(w.id.next) : nullptr;
}

#pragma endregion
#pragma region Object
Param::Param(const std::string& key, CellI& value) :
    key(value.w.name(key)), value(value) { }

// ============================================================================
Object::Object(World& w, CellI& type, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;
}

Object::Object(World& w, CellI& type, CellI& constructor, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;
    invokeMethod(constructor, {});
}

Object::Object(World& w, CellI& type, CellI& constructor, Param param1, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;

    invokeMethod(constructor, {param1});
}

Object::Object(World& w, CellI& type, CellI& constructor, Param param1, Param param2, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;

    invokeMethod(constructor, {param1, param2});
}

Object::Object(World& w, CellI& type, CellI& constructor, Param param1, Param param2, Param param3, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;

    invokeMethod(constructor, {param1, param2, param3});
}

bool Object::s_debugFunctionCalls = false;
bool Object::s_worldConstructedAndAlive = false;

Object::Object(World& w, CellI& type, CellI& constructor, Param param1, Param param2, Param param3, Param param4, const std::string& label) :
    CellI(w, label),
    m_type(type)
{
    m_members[&w.id.__type__] = &type;

    invokeMethod(constructor, {param1, param2, param3, param4});
}

Object::~Object()
{
    if (!s_worldConstructedAndAlive) {
        return;
    }
    if (!hasMethod(w.id.destructor)) {
        return;
    }
    destructor();
}

bool Object::has(CellI& key)
{
    if (&key == &w.id.__type__)
        return true;

    return m_members.find(&key) != m_members.end();
}

void Object::set(CellI& key, CellI& value)
{
    if ((&key == &w.id.__type__) && !((&__type__() == &w.std.Index))) {
        throw "Type change not allowed.";
    }
    if (w.initPhase() == InitPhase::Init || w.initPhase() == InitPhase::Compiling) {
        m_members[&key] = &value;
        return;
    }
    if (isA(w.std.Index) || __type__()[w.id.members][w.id.index].has(key)) {
        m_members[&key] = &value;
#ifdef INFOCELL_GRAPH
        // Both normal execution and restoring a suspended Get replace its
        // cached result. Track the current target until its frame is freed.
        if (&key == &w.id.value && &m_type == &w.std.op.Get) w.registry.cacheGet(*this, value);
#endif
    } else {
        throw "The type doesn't contains this key.";
    }
}

void Object::erase(CellI& key)
{
    if (&key == &w.id.__type__) {
        throw "Type change not allowed.";
    }

    auto memberIt = m_members.find(&key);
    if (memberIt == m_members.end()) {
        return;
    }
    m_members.erase(memberIt);
}

void Object::createSelfStack()
{
    createStack(*this);
}

void Object::createSelfStack(Param param1)
{
    createSelfStack();
    try {
        setFnParam(*this, param1);
    } catch (...) {
        clearStack(*this);
        throw;
    }
}

void Object::runAsCall()
{
    auto& caller = get(w.id.parentFunction);
    if (caller.has(w.id.stack)) return (*this)();
    std::unique_ptr<CellI, decltype(&releaseStack)> root(&createStack(caller), releaseStack);
    (*this)();
}

void Object::operator()()
{
    OpActivator opActivator(*this);
    opActivator.activate();
}

CellI& Object::operator[](CellI& key)
{
    auto findIt = m_members.find(&key);
    if (findIt == m_members.end())
        throw "No such key!";

    return *findIt->second;
}

void Object::destructor()
{
    invokeMethod(w.id.destructor, {});
}

CellI& Object::method(const std::string& key)
{
    return method(w.name(key));
}

CellI& Object::method(CellI& key)
{
    return getFnValue(invokeMethod(key, {}));
}

CellI& Object::method(CellI& key, Param param1)
{
    return getFnValue(invokeMethod(key, {param1}));
}

CellI& Object::method(CellI& key, Param param1, Param param2)
{
    return getFnValue(invokeMethod(key, {param1, param2}));
}

CellI& Object::method(CellI& key, Param param1, Param param2, Param param3)
{
    return getFnValue(invokeMethod(key, {param1, param2, param3}));
}

CellI& Object::method(CellI& key, Param param1, Param param2, Param param3, Param param4)
{
    return getFnValue(invokeMethod(key, {param1, param2, param3, param4}));
}

bool Object::hasMethod(CellI& key)
{
    return __type__().has(w.id.methods) && __type__()[w.id.methods].has(w.id.index) && __type__()[w.id.methods][w.id.index].has(key);
}

CellI& Object::getMethod(CellI& key)
{
    if (__type__().has(w.id.methods)) {
        CellI& methodsIndex = __type__()[w.id.methods][w.id.index];
        if (methodsIndex.has(key)) {
            return methodsIndex[key][w.id.value][w.id.value];
        }
    }

    throw "No such method!";
}

CellI& Object::invokeMethod(CellI& key, std::initializer_list<Param> args)
{
    auto& method = getMethod(key);
    std::unique_ptr<CellI, decltype(&releaseStack)> root(&createStack(method), releaseStack);
    setSelf(method);
    for (auto arg : args) setFnParam(method, arg);
    method();
    return method; // The result lives on method.value, outside the stack.
}

namespace {
// Frame inputs and trie children own their dynamic schemas and borrow the
// indexed cells. Other Index instances may share their type.
class OwnedIndex final : public Index
{
public:
    explicit OwnedIndex(World& w, const std::string& label = "") : Index(w, label) {}

    void erase(CellI& key) override
    {
        if (!has(key) || &key == &w.id.__type__) return;
        auto& descriptor = m_type->m_members.getValue(key);
        Index::erase(key);
        delete &descriptor;
    }

    ~OwnedIndex() override
    {
        while (!m_members.empty()) erase(*m_members.begin()->first);
        delete &m_type->m_members;
        delete m_type;
    }
};
}

std::unique_ptr<Index> Index::createOwned(World& w)
{
    return std::make_unique<OwnedIndex>(w);
}

CellI& Object::createStack(CellI& method, CellI* caller)
{
    auto& w = method.w;
    auto& id = w.id;
    if (method.has(id.stack)) {
        // A recursive call can reuse the caller's method or a suspended ancestor.
        auto& current = method[id.stack];
        if (!caller || (&current != caller && !current.has(id.next))) {
            throw "Cannot overwrite an existing stack";
        }
    }
    auto sentinel = caller ? nullptr : std::make_unique<Object>(w, w.std.ListNode, "StackListNode0");
    auto& previous = caller ? *caller : *sentinel;
    if (previous.has(id.next)) throw "Caller already has an active child";

    auto frame = std::make_unique<Object>(w, w.std.StackFrame, caller ? "" : "StackFrame1");
    auto node = std::make_unique<Object>(w, w.std.ListNode, caller ? "" : "StackListNode1");
    std::unique_ptr<CellI> input;
    if (method.has(id.parametersType)) {
        input = std::make_unique<Object>(w, method[id.parametersType], caller ? "" : "StackFrame1.InputIndex");
    } else {
        input = std::make_unique<OwnedIndex>(w, "StackFrame.InputIndex");
    }
    frame->set(id.method, method);
    frame->set(id.input, *input);
    node->set(id.value, *frame);
    node->set(id.previous, previous);
    previous.set(id.next, *node);
    try {
        method.set(id.stack, *node);
    } catch (...) {
        previous.erase(id.next);
        throw;
    }

    sentinel.release();
    input.release();
    auto& stackFrame = *frame.release();
    auto& stackNode = *node.release();
    try {
        initLocalVars(method, stackFrame);
    } catch (...) {
        releaseStackNode(stackNode);
        throw;
    }
    return stackNode;
}

void Object::clearStack(CellI& method)
{
    auto& id = method.w.id;
    if (!method.has(id.stack)) return;
    auto& root = method[id.stack];
    if (root.has(id.next) || root[id.previous].has(id.value)) {
        throw "Cannot clear an active call stack";
    }
    releaseStackNode(root);
    method.erase(id.value);
}

void Object::releaseStack(CellI* root)
{
    // Only an interrupted activation can leave children attached to this root.
    auto& id = root->w.id;
    auto* node = root;
    while (node->has(id.next)) node = &(*node)[id.next];
    while (node != root) {
        auto& caller = (*node)[id.previous];
        releaseStackNode(*node);
        node = &caller;
    }
    releaseStackNode(*root);
}

void Object::releaseStackNode(CellI& node)
{
    auto& id = node.w.id;
    auto& frame = node[id.value];
    auto& previous = node[id.previous];
    const bool root = !previous.has(id.value);

    // In direct recursion the caller and callee are the same function.
    frame[id.method].erase(id.stack);
    if (!root) previous[id.value][id.method].set(id.stack, previous);
    previous.erase(id.next);

    if (frame.has(id.ops)) {
        auto& states = static_cast<List&>(frame[id.ops]);
        for (auto& saved : states) delete &saved;
        states.clear();
        delete &states;
    }
    if (frame.has(id.localVars)) {
        auto& locals = frame[id.localVars];
        for (auto& slot : locals.membersList()) {
            auto& key = slot[id.key];
            if (locals.has(key)) delete &locals[key];
        }
        delete &locals;
    }
    delete &frame[id.input];
    delete &frame;
    delete &node;
    if (root) delete &previous;
}

void Object::initLocalVars(CellI& method, CellI& frame)
{
    auto& w = method.w;
    if (method.missing(w.id.localVars)) return;

    auto& vars = method[w.id.localVars];
    auto& locals = *new Object(w, vars.__type__(), "LocalVarsIndex");
    frame.set(w.id.localVars, locals);
    for (auto& slot : vars.membersList()) {
        auto& key = slot[w.id.key];
        auto var = std::make_unique<Object>(w, w.std.op.Var, fmt::format("var {}", key.label()));
        // Manually built functions can also supply just a schema.
        auto& type = slot[w.id.value][w.id.type];
        if (&type == &w.std.op.Var && vars.has(key)) {
            var->copyMemberFrom(vars[key], w.id.type);
            var->copyMemberFrom(vars[key], w.id.ast);
        } else {
            var->set(w.id.type, type);
        }
        locals.set(key, *var);
        var.release();
    }
}

CellI& Object::getFnValue(CellI& method)
{
    if (method.has(w.id.returnType)) {
        return method[w.id.value];
    }

    return w.id.emptyObject;
}

void Object::setSelf(CellI& method)
{
    setFnParam(method, { w.id.self, *this });
}

void Object::setFnParam(CellI& fn, Param param)
{
    if (fn.has(w.id.parameters)) {
        CellI& inputsIndex = fn[w.id.parameters].__type__()[w.id.members][w.id.index];
        if (inputsIndex.has(param.key)) {
            fn[w.id.stack][w.id.value][w.id.input].set(param.key, param.value);
        } else {
            throw "No such param!";
        }
    }
}

#pragma endregion
// Inspecting the template name list must not allocate another name list
// for each node it contains. Some internal lists have no compiled specialization.
static CellI& containerType(World& w, const char* name, CellI& fallback, CellI& value, CellI* key = nullptr)
{
#ifdef INFOCELL_GRAPH
    auto& cached = w.hybridTypes[{name, &value, key}];
    if (cached) return *cached;
#endif
    CellI& typeId = key ? w.templateId(name, w.id.keyType, *key, w.id.valueType, value)
                        : w.templateId(name, w.id.valueType, value);
#ifdef INFOCELL_GRAPH
    if (w.initPhase() == InitPhase::FullyConstructed) {
        auto& types = w.stdLib().structs();
        cached = types.hasKey(typeId) ? &types.getValue(typeId) : &fallback;
        // Set has no non-template built-in type. Describe unspecialized sets
        // explicitly, otherwise the Cell fallback would hide all their edges.
        if (cached == &w.std.Cell && std::string_view(name) == "std::Set") {
            auto& schema = *new Struct(w, "Set<valueType=" + value.label() + ">");
            cached = &schema;
            schema.addMember(w.id.index, w.op.member(w.id.index, w.std.Index));
            schema.addMember(w.id.size, w.op.member(w.id.size, w.std.Number));
            schema.addMember(w.id.first, w.op.member(w.id.first, w.std.ListNode));
            schema.addMember(w.id.last, w.op.member(w.id.last, w.std.ListNode));
        }
        return *cached;
    }
#endif
    return w.getStruct(typeId);
}

#pragma region List::Node
// ============================================================================
List::Node::Node(World& w, List& list, CellI& value) :
    CellI(w),
    m_valueType(list.m_valueType),
    m_value(value)
{
}

bool List::Node::has(CellI& key)
{
    if (&key == &w.id.__type__ || &key == &w.id.value) {
        return true;
    }
    if (&key == &w.id.previous && m_previous) {
        return true;
    }
    if (&key == &w.id.next && m_next) {
        return true;
    }

    return false;
}

void List::Node::set(CellI& key, CellI& value)
{
    // Do nothing
}

void List::Node::erase(CellI& key)
{
    if (&key == &w.id.next) {
        m_next = nullptr;
    }
    if (&key == &w.id.previous) {
        m_previous = nullptr;
    }
    throw "No such key!";
}

void List::Node::operator()()
{
    // Do nothing
}

CellI& List::Node::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        if (w.initPhase() != InitPhase::FullyConstructed) {
            // we give back a generic List before compilation
            return w.std.List;
        }
        if (!m_selfType) {
            m_selfType = &containerType(w, "std::ListNode", w.std.ListNode, m_valueType);
        }
        return *m_selfType;
    }
    if (&key == &w.id.previous) {
        if (m_previous)
            return *m_previous;
        else
            throw "No such key!";
    }
    if (&key == &w.id.next) {
        if (m_next)
            return *m_next;
        else
            throw "No such key!";
    }
    if (&key == &w.id.value) {
        return m_value;
    }

    throw "No such key!";
}
#pragma endregion
#pragma region List
// ============================================================================
List::List(World& w, CellI& valueType, const std::string& label) :
    CellI(w, label),
    m_valueType(valueType)
{
}

bool List::has(CellI& key)
{
    if (&key == &w.id.__type__ || &key == &w.id.size) {
        return true;
    }
    if (&key == &w.id.first && m_firstNode) {
        return true;
    }
    if (&key == &w.id.last && m_lastNode) {
        return true;
    }

    return false;
}

void List::set(CellI& key, CellI& value)
{
    throw "Not supported";
}

void List::erase(CellI& key)
{
    throw "Not supported";
}

void List::operator()()
{
    // Do nothing, this is a data cell
}

CellI& List::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        if (!m_selfType) {
            m_selfType = &containerType(w, "std::List", w.std.List, m_valueType);
        }
        return *m_selfType;
    }
    if (&key == &w.id.first) {
        return *m_firstNode;
    }
    if (&key == &w.id.last) {
        return *m_lastNode;
    }
    if (&key == &w.id.size) {
        int size = (int)m_size;

        return w.pools.numbers.get(size);
    }

    throw "No such key!";
}

List::Node* List::add(CellI& value)
{
    Node* node = new Node(w, *this, value);
    if (m_lastNode) {
        m_lastNode->m_next = node;
        node->m_previous   = m_lastNode;
    }
    m_lastNode = node;
    if (!m_firstNode) {
        m_firstNode = m_lastNode;
    }
    ++m_size;

    return node;
}


List::Node* List::addFront(CellI& value)
{
    Node* node = new Node(w, *this, value);
    if (m_firstNode) {
        m_firstNode->m_previous = node;
        node->m_next            = m_firstNode;
    }
    m_firstNode = node;
    if (!m_lastNode) {
        m_lastNode = node;
    }
    ++m_size;

    return node;
}

void List::remove(Node* node)
{
    if (node->m_previous) {
        node->m_previous->m_next = node->m_next;
    } else {
        m_firstNode = node->m_next;
    }
    if (node->m_next) {
        node->m_next->m_previous = node->m_previous;
    } else {
        m_lastNode = node->m_previous;
    }
    --m_size;
}

bool List::empty() const
{
    return m_size == 0;
}

int List::size()
{
    return m_size;
}

void List::clear()
{
    if (empty()) {
        return;
    }
    for (CellI* node = m_firstNode; node;) {
        CellI& currentNode = *node;
        CellI* nextNode    = nullptr;
        if (currentNode.has(w.id.next)) {
            nextNode = &currentNode[w.id.next];
        }
        delete node;
        node = nextNode;
    }
    m_firstNode = m_lastNode = nullptr;
    m_size = 0;
}

#pragma endregion
#pragma region Struct
// ============================================================================
Struct::Struct(World& w, const std::string& label) :
    CellI(w, label),
    m_members(*new Map(w, w.std.Cell, w.std.op.Member))
{
}

Struct::Struct(World& w, WithRecursiveType recursiveType, const std::string& label) :
    CellI(w, label),
    m_members(*new Map(w, w.std.Cell, w.std.op.Member, *this))
{
}

bool Struct::has(CellI& key)
{
    if (&key == &w.id.__type__) {
        return true;
    }
    if (&key == &w.id.name) {
        return true;
    }
    if (&key == &w.id.members) {
        return true;
    }
    if (&key == &w.id.typeAliases) {
        return m_typeAliases;
    }
    if (&key == &w.id.memberOf) {
        return m_memberOf;
    }
    if (&key == &w.id.asts) {
        return m_asts;
    }
    if (&key == &w.id.methods) {
        return m_methods;
    }

    return false;
}

void Struct::set(CellI& key, CellI& value)
{
    throw "Not supported";
}

void Struct::erase(CellI& key)
{
    throw "Not supported";
}

void Struct::operator()()
{
    // Do nothing, this is a data cell
}

CellI& Struct::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        return w.std.Struct;
    }
    if (&key == &w.id.name) {
        if (m_name) {
            return *m_name;
        } else {
            m_name = &w.name(label());
            return *m_name;
        }
    }
    if (&key == &w.id.members) {
        return m_members;
    }
    if (&key == &w.id.typeAliases) {
        return *m_typeAliases;
    }
    if (&key == &w.id.memberOf) {
        return *m_memberOf;
    }
    if (&key == &w.id.asts) {
        return *m_asts;
    }
    if (&key == &w.id.methods) {
        return *m_methods;
    }

    throw "No such key!";
}

void Struct::addMember(CellI& key, CellI& member)
{
    m_members.add(key, member);
}

bool Struct::hasMember(CellI& key)
{
    return m_members.hasKey(key);
}

void Struct::removeMember(CellI& key)
{
    m_members.remove(key);
}
#pragma endregion
#pragma region Index
// ============================================================================
Index::Index(World& w, const std::string& label) :
    CellI(w, label),
    m_type(new Struct(w, Struct::WithRecursiveType::Yes))
{
}

Index::Index(World& w, Struct& indexType, const std::string& label) :
    CellI(w, label),
    m_type(&indexType),
    m_recursiveType(true)
{
}

bool Index::has(CellI& key)
{
    if (&key == &w.id.__type__) {
        return true;
    }
    if (m_members.find(&key) != m_members.end()) {
        return true;
    }

    return false;
}

void Index::set(CellI& key, CellI& value)
{
    if (&key == &w.id.__type__) {
        throw "The type key can not be changed!";
    }
    if (!m_members.contains(&key)) {
        insert(key, value);
        return;
    }
    m_members[&key] = &value;
}

void Index::erase(CellI& key)
{
    if (!m_type->hasMember(key)) {
        return;
    }
    m_members.erase(&key);
    m_type->removeMember(key);
}

void Index::operator()()
{
    // Do nothing, this is a data cell
}

CellI& Index::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        return *m_type;
    }
    auto memberIt = m_members.find(&key);
    if (memberIt != m_members.end()) {
        return *memberIt->second;
    }

    throw "No such key!";
}

void Index::insert(CellI& key, CellI& value)
{
    if (&key == &w.id.__type__) {
        throw "The type key can not be changed!";
    }
    m_members[&key] = &value;
    if (m_recursiveType) {
        return;
    }
    m_type->addMember(key, w.op.member(key, value.__type__()));
}

bool Index::empty() const
{
    return m_members.empty();
}

int Index::size()
{
    return (int)m_members.size();
}
#pragma endregion
#pragma region Map
// ============================================================================
Map::Map(World& w, CellI& keyType, CellI& valueType, const std::string& label) :
    CellI(w, label),
    m_list(w, w.std.KVPair),
    m_index(w),
    m_keyType(keyType),
    m_valueType(valueType)
{
}

Map::Map(World& w, CellI& keyType, CellI& valueType, Struct& indexType, const std::string& label) :
    CellI(w, label),
    m_list(w, valueType),
    m_index(w, indexType),
    m_keyType(keyType),
    m_valueType(valueType)
{
}

bool Map::has(CellI& key)
{
    if (&key == &w.id.__type__) {
        return true;
    }
    if (&key == &w.id.list) {
        return true;
    }
    if (&key == &w.id.index) {
        return true;
    }
    if (&key == &w.id.size) {
        return true;
    }
    if (&key == &w.id.first && m_list.has(key)) {
        return true;
    }
    if (&key == &w.id.last && m_list.has(key)) {
        return true;
    }

    return false;
}

void Map::set(CellI& key, CellI& value)
{
    if (!hasKey(key)) {
        add(key, value);
        return;
    }
    m_index.set(key, value);
}

void Map::erase(CellI& key)
{
    throw "Not supported";
}

void Map::operator()()
{
    // Do nothing, this is a data cell
}

CellI& Map::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        if (!m_selfType) {
            if (&m_keyType == &w.std.Struct && &m_valueType == &w.std.Struct) {
                m_selfType = &w.std.Map_Struct_Struct;
            } else {
                m_selfType = &containerType(w, "std::Map", w.std.Map, m_valueType, &m_keyType);
            }
        }
        return *m_selfType;
    }
    if (&key == &w.id.list) {
        return m_list;
    }
    if (&key == &w.id.index) {
        return m_index;
    }
    if (&key == &w.id.size) {
        return w.pools.numbers.get(m_size);
    }
    if (&key == &w.id.first) {
        return m_list.get(key);
    }
    if (&key == &w.id.last) {
        return m_list.get(key);
    }

    throw "No such key!";
}

bool Map::hasKey(CellI& key)
{
    return m_index.has(key);
}

CellI& Map::getValue(CellI& key)
{
    if (m_index.has(key)) {
        return m_index[key][w.id.value][w.id.value];
    }
    throw "No such key!";
}

void Map::add(CellI& key, CellI& value)
{
    if (&key == &w.id.__type__) {
        throw "id.type can not be stored in a map!";
    }
    if (m_index.has(key)) {
        throw "A value already registered with this key";
    }
    List::Node& node = *m_list.add(w.std.kvPair(key, value));
    m_index.insert(key, node);
    ++m_size;
}

void Map::addFront(CellI& key, CellI& value)
{
    if (&key == &w.id.__type__) {
        throw "id.type can not be stored in a map!";
    }
    if (m_index.has(key)) {
        throw "A value already registered with this key";
    }
    List::Node& node = *m_list.addFront(w.std.kvPair(key, value));
    m_index.insert(key, node);
    ++m_size;
}

void Map::remove(CellI& key)
{
    if (!m_index.has(key)) {
        return;
    }
    List::Node* node = &static_cast<List::Node&>(m_index[key]);
    CellI* kvPairPtr = &(*node)[w.id.value];
    m_list.remove(node);
    m_index.erase(key);
    delete node;
    delete kvPairPtr;
    --m_size;
}

bool Map::empty() const
{
    return m_size == 0;
}

int Map::size()
{
    return m_size;
}
#pragma endregion
#pragma region TrieMap
// ============================================================================
TrieMap::TrieMap(World& w, CellI& keyType, CellI& valueType, const std::string& label) :
    CellI(w, label),
    m_list(w, w.std.KVPair),
    m_rootNode(w, w.std.TrieMapNode, "TrieNode_Root"),
    m_keyType(keyType),
    m_valueType(valueType)
{
}

bool TrieMap::has(CellI& key)
{
    if (&key == &w.id.__type__) {
        return true;
    }
    if (&key == &w.id.list) {
        return true;
    }
    if (&key == &w.id.rootNode) {
        return true;
    }
    if (&key == &w.id.size) {
        return true;
    }
    if (&key == &w.id.first && m_list.has(key)) {
        return true;
    }
    if (&key == &w.id.last && m_list.has(key)) {
        return true;
    }

    return false;
}

void TrieMap::set(CellI& key, CellI& value)
{
    throw "Not supported";
}

void TrieMap::erase(CellI& key)
{
    throw "Not supported";
}

void TrieMap::operator()()
{
    // Do nothing, this is a data cell
}

CellI& TrieMap::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        if (!m_selfType) {
            m_selfType = &containerType(w, "std::TrieMap", w.std.TrieMap, m_valueType, &m_keyType);
        }
        return *m_selfType;
    }
    if (&key == &w.id.list) {
        return m_list;
    }
    if (&key == &w.id.rootNode) {
        return m_rootNode;
    }
    if (&key == &w.id.size) {
        return w.pools.numbers.get(m_size);
    }
    if (&key == &w.id.first) {
        return m_list.get(key);
    }
    if (&key == &w.id.last) {
        return m_list.get(key);
    }

    throw "No such key!";
}

// assuming key is a List
bool TrieMap::hasKey(CellI& key)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& keyNode : key) {
        CellI* children = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode = nullptr;
            break;
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            children = &childrenIndex.get(keyNode);
        } else {
            currentNode = nullptr;
            break;
        }
        currentNode = children;
    }

    if (!currentNode || currentNode->missing(w.id.data)) {
        return false;
    }

    return true;
}

// assuming key is a List
CellI& TrieMap::getValue(CellI& key)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& keyNode : key) {
        CellI* children = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode = nullptr;
            break;
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            children = &childrenIndex.get(keyNode);
        } else {
            currentNode = nullptr;
            break;
        }
        currentNode = children;
    }

    if (!currentNode || currentNode->missing(w.id.data)) {
        throw "No such key!";
    }

    return (*currentNode)[w.id.data][w.id.value][w.id.value];
}

// key can be anything we itarate over the members
bool TrieMap::hasValueWithDataKey(CellI& key)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& memberKV : key.membersList()) {
        CellI& keyNode  = key[memberKV[w.id.key]];
        CellI* children = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode = nullptr;
            break;
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            children = &childrenIndex.get(keyNode);
        } else {
            currentNode = nullptr;
            break;
        }
        currentNode = children;
    }

    if (!currentNode || currentNode->missing(w.id.data)) {
        return false;
    }

    return true;
}

// key can be anything we itarate over the members
CellI& TrieMap::getValueWithDataKey(CellI& key)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& memberKV : key.membersList()) {
        CellI& keyNode  = key[memberKV[w.id.key]];
        CellI* children = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode = nullptr;
            break;
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            children = &childrenIndex.get(keyNode);
        } else {
            currentNode = nullptr;
            break;
        }
        currentNode = children;
    }

    if (!currentNode || currentNode->missing(w.id.data)) {
        throw "No such key!";
    }

    return (*currentNode)[w.id.data][w.id.value][w.id.value];
}

// key can be anything we itarate over the members
void TrieMap::addWithDataKey(CellI& key, CellI& value)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& memberKV : key.membersList()) {
        CellI& keyNode = key[memberKV[w.id.key]];
        CellI* child = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode->set(w.id.children, *new OwnedIndex(w));
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            child = &childrenIndex.get(keyNode);
        } else {
            child = new Object(w, w.std.TrieMapNode);
            child->set(w.id.parent, *currentNode);
            childrenIndex.insert(keyNode, *child);
        }
        currentNode = child;
    }

    List::Node& node = *m_list.add(w.std.kvPair(key, value));
    currentNode->set(w.id.data, node);
    ++m_size;
}

// assuming key is a List
void TrieMap::add(CellI& key, CellI& value)
{
    CellI* currentNode = &m_rootNode;

    for (CellI& keyNode : key) {
        CellI* child = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode->set(w.id.children, *new OwnedIndex(w));
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            child = &childrenIndex.get(keyNode);
        } else {
            child = new Object(w, w.std.TrieMapNode);
            child->set(w.id.parent, *currentNode);
            childrenIndex.insert(keyNode, *child);
        }
        currentNode = child;
    }

    List::Node& node = *m_list.add(w.std.kvPair(key, value));
    currentNode->set(w.id.data, node);
    ++m_size;
}

// assuming key is a List
void TrieMap::remove(CellI& key)
{
    if (&key[w.id.size] == &w._0_) {
        return;
    }

    CellI* currentNode = &m_rootNode;

    for (CellI& keyNode : key) {
        CellI* children = nullptr;
        if (currentNode->missing(w.id.children)) {
            currentNode = nullptr;
            break;
        }
        Index& childrenIndex = static_cast<Index&>(currentNode->get(w.id.children));
        if (childrenIndex.has(keyNode)) {
            children = &childrenIndex.get(keyNode);
        } else {
            currentNode = nullptr;
            break;
        }
        currentNode = children;
    }

    if (!currentNode || currentNode->missing(w.id.data)) {
        return;
    }
    List::Node* valueNode = &static_cast<List::Node&>((*currentNode)[w.id.data]);
    currentNode->erase(w.id.data);

    CellI* keyNodePtr = &key[w.id.last];
    while (currentNode->has(w.id.parent)) {
        CellI& keyNode = *keyNodePtr;
        CellI& parent = currentNode->get(w.id.parent);
        CellI& child = *currentNode;
        if (child.missing(w.id.data)) {
            if (child.missing(w.id.children) || ( child.has(w.id.children) && static_cast<Index&>(child[w.id.children]).empty())) {
                delete currentNode;
                parent[w.id.children].erase(keyNode[w.id.value]);
            }
        }
        currentNode = &parent;
        if (keyNode.has(w.id.previous)) {
            keyNodePtr = &keyNode[w.id.previous];
        } else {
            break;
        }
    }
    if (!valueNode) {
        return;
    }
    m_list.remove(valueNode);
    --m_size;
}

void TrieMap::clear()
{
    // Walk the owned nodes once, including shared prefixes and the empty key.
    // The keys and values in the pairs belong to the caller.
    std::vector<CellI*> pending { &m_rootNode };
    while (!pending.empty()) {
        auto* node = pending.back();
        pending.pop_back();
        if (node->has(w.id.children)) {
            auto& children = (*node)[w.id.children];
            for (auto& member : children.membersList()) {
                auto& key = member[w.id.key];
                if (children.has(key)) {
                    pending.push_back(&children[key]);
                }
            }
            node->erase(w.id.children);
            delete &children;
        }
        if (node != &m_rootNode) {
            delete node;
        }
    }
    m_rootNode.erase(w.id.data);
    for (auto& pair : m_list) {
        delete &pair;
    }
    m_list.clear();
    m_size = 0;
}

bool TrieMap::empty() const
{
    return m_size == 0;
}

int TrieMap::size()
{
    return m_size;
}
#pragma endregion
#pragma region Set
// ============================================================================
Set::Set(World& w, CellI& valueType, const std::string& label) :
    CellI(w, label),
    m_valueType(valueType),
    m_index(w)
{
}

bool Set::has(CellI& key)
{
    if (&key == &w.id.__type__ || &key == &w.id.size) {
        return true;
    }
    if (&key == &w.id.index) {
        return true;
    }
    if (&key == &w.id.first) {
        CellI& membersList = m_index.__type__()[w.id.members][w.id.list];
        return membersList.has(key);
    }
    if (&key == &w.id.last) {
        CellI& membersList = m_index.__type__()[w.id.members][w.id.list];
        return membersList.has(key);
    }

    return false;
}

void Set::set(CellI& key, CellI& value)
{
    throw "Not supported";
}

void Set::erase(CellI& key)
{
    throw "Not supported";
}

void Set::operator()()
{
    // Do nothing, this is a data cell
}

CellI& Set::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        if (!m_selfType) {
            m_selfType = &containerType(w, "std::Set", w.std.Cell, m_valueType);
        }
        return *m_selfType;
    }
    if (&key == &w.id.index) {
        return m_index;
    }
    if (&key == &w.id.size) {
        int size = (int)m_size;

        return w.pools.numbers.get(size);
    }
    if (&key == &w.id.first) {
        CellI& node = m_index.__type__()[w.id.members][w.id.list][key];
        return node;
    }
    if (&key == &w.id.last) {
        CellI& node = m_index.__type__()[w.id.members][w.id.list][key];
        return node;
    }
    throw "No such key!";
}

bool Set::contains(CellI& key)
{
    return m_index.has(key);
}

void Set::add(CellI& value)
{
    if (m_index.has(value)) {
        return;
//        throw "A value already registered with this key";
    }
    m_index.insert(value, value);
    ++m_size;
}

void Set::remove(CellI& key)
{
    if (!m_index.has(key)) {
        return;
    }
    m_index.erase(key);
    --m_size;
}

bool Set::empty() const
{
    return m_size == 0;
}

int Set::size()
{
    return m_size;
}

CellI& Set::first()
{
    return m_index.membersList()["first"]["value"]["key"];
}
#pragma endregion
#pragma region Number
// ============================================================================
Number::Number(World& w, int value) :
    CellI(w),
    m_value(value)
{
}

bool Number::has(CellI& key)
{
    if (&key == &w.id.__type__ || &key == &w.id.value) {
        return true;
    }
    if (&key == &w.id.sign) {
        return m_value != 0;
    }

    return false;
}

void Number::set(CellI& key, CellI& value)
{
    throw "Changing a hybrid number cell is not possible!";
}

void Number::erase(CellI& key)
{
    throw "Changing a hybrid number cell is not possible!";
}

void Number::operator()()
{
    // Do nothing, this is a data cell
}

CellI& Number::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        return w.std.Number;
    }

    if (&key == &w.id.sign && m_value != 0) {
        return m_value > 0 ? w.std.NumberSign.positive : w.std.NumberSign.negative;
    }

    if (&key == &w.id.value) {
        if (m_digits.empty()) {
            calculateDigits();
            m_digitsList.reset(new List(w, m_digits));
        }

        return *m_digitsList;
    }

    throw "No such key!";
}

int Number::value() const
{
    return m_value;
}

void Number::calculateDigits()
{
    if (m_value == 0) {
        m_digits.push_back(&w.std.Digit.from(0));
        return;
    }
    auto value = m_value < 0 ? -std::int64_t(m_value) : std::int64_t(m_value);
    while (value) {
        m_digits.push_back(&w.std.Digit.from(value % 10));
        value /= 10;
    }
    std::reverse(m_digits.begin(), m_digits.end());
}
#pragma endregion
#pragma region String
// ============================================================================
String::String(World& w, const std::string& str) :
    CellI(w),
    m_value(str)
{
}

bool String::has(CellI& key)
{
    if (&key == &w.id.size) return true;
    calculateCharacters();

    if (&key == &w.id.__type__ || &key == &w.id.value) {
        return true;
    }
    if (&key == &w.id.first && m_charactersList->has(key)) {
        return true;
    }
    if (&key == &w.id.last && m_charactersList->has(key)) {
        return true;
    }

    return false;
}

void String::set(CellI& key, CellI& value)
{
    throw "Changing a hybrid string cell is not possible!";
}

void String::erase(CellI& key)
{
    throw "Changing a hybrid string cell is not possible!";
}

void String::operator()()
{
    // Do nothing, this is a data cell
}

CellI& String::operator[](CellI& key)
{
    calculateCharacters();

    if (&key == &w.id.__type__) {
        return w.std.String;
    }
    if (&key == &w.id.first) {
        return m_charactersList->get(key);
    }
    if (&key == &w.id.last) {
        return m_charactersList->get(key);
    }
    if (&key == &w.id.size) {
        return m_charactersList->get(key);
    }
    if (&key == &w.id.value) {
        return *m_charactersList;
    }

    throw "No such key!";
}

const std::string& String::value() const
{
    return m_value;
}

void String::calculateCharacters()
{
    if (m_charactersList) {
        return;
    }
    utf8::iterator<const char*> valueIt(m_value.data(), m_value.data(), m_value.data() + m_value.size());
    utf8::iterator<const char*> valueEndIt(m_value.data() + m_value.size(), m_value.data(), m_value.data() + m_value.size());

    for (auto& it = valueIt; it != valueEndIt; ++valueIt) {
        char32_t unicodeValue = *it;
        CellI& character      = w.pools.chars.get(unicodeValue);
        CellI& test = character.__type__();
        m_characters.push_back(&w.pools.chars.get(unicodeValue));
    }

    m_charactersList = std::make_unique<List>(w, w.std.Char, label());
    for (auto* character : m_characters) m_charactersList->add(*character);
}
#pragma endregion
namespace hybrid {

// ============================================================================
ActivationPointer::ActivationPointer(World& w) :
    CellI(w)
{
}

bool ActivationPointer::has(CellI& key)
{
    if (&key == &w.id.__type__) {
        return true;
    }
    if (&key == &w.id.cell || &key == &w.id.previous) {
        return true;
    }

    return false;
}

void ActivationPointer::set(CellI& key, CellI& value)
{
    throw "Changing the activation pointer cell is not possible!";
}

void ActivationPointer::erase(CellI& key)
{
    throw "Changing the activation pointer cell is not possible!";
}

void ActivationPointer::operator()()
{
    // Do nothing
}

CellI& ActivationPointer::operator[](CellI& key)
{
    if (&key == &w.id.__type__) {
        return w.std.Cell; // TODO
    }
    if (&key == &w.id.cell) {
        return *m_currentCell;
    }
    if (&key == &w.id.previous) {
        return *m_previousCell;
    }

    throw "No such key!";
}

} // namespace hybrid

#if 0
void forEach(CellI& list, std::function<void(CellI& value, int i, bool& stop)> visitFn)
{
    class ListIterator
    {
    public:
        ListIterator(CellI& list) :
            w(list.w), m_list(list), m_nodePtr(nullptr)
        {
        }

        bool isContainerEmpty() {
            return m_list.missing(w.id.first);
        }

        void goToFirstNode()
        {
            m_nodePtr = &m_list[w.id.first];
        }

        CellI& getCurrentNodeValue()
        {
            return (*m_nodePtr)[w.id.value];
        }

        bool hasNextNode()
        {
            return (*m_nodePtr).has(w.id.next);
        }

        void goToNextNode()
        {
            m_nodePtr = &(*m_nodePtr)[w.id.next];
        }

    private:
        World& w;
        CellI& m_list;
        CellI* m_nodePtr;
    };

    ListIterator iterator(list);

    if (iterator.isContainerEmpty()) {
        return;
    } else {
        iterator.goToFirstNode();
    }

    int i = 0;
    do {
        bool stop = false;
        visitFn(iterator.getCurrentNodeValue(), i++, stop);
        if (stop) {
            return;
        }
        if (iterator.hasNextNode()) {
            iterator.goToNextNode();
        } else {
            return;
        }
    } while (true);
}
#endif

} // namespace cells
} // namespace infocell
