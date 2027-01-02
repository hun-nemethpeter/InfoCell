#pragma once
#include "LiveOp.h"
#include "cells/OpActivator.h"
#include <nlohmann/json.hpp>
#include <limits>
#include <set>

namespace infocell::web {
using Json = nlohmann::json;

struct Program {
    World& w;
    ID& k;
    CellRegistry& registry;
    std::map<std::string, CellI*> types;
    std::map<std::string, Id> aliases;
    LiveOp live{w};
    std::unique_ptr<OpActivator> runner;
    std::unordered_set<Id> allocated;
    std::vector<std::pair<Id,Id>> savedStacks;
    Id root = 0, fn = 0, peak = 0, count = 0;
    explicit Program(World& w) : w(w),k(w.id),registry(w.registry) {
#define OP(name) types[#name]=&w.std.op.name
        OP(Activate); OP(Add); OP(And); OP(Block); OP(Call); OP(Delete);
        OP(Divide); OP(Do); OP(Equal); OP(Erase); OP(Function); OP(Get);
        OP(GreaterThan); OP(GreaterThanOrEqual); OP(Has); OP(If); OP(LessThan);
        OP(LessThanOrEqual); OP(Missing); OP(Multiply); OP(New); OP(Not);
        OP(NotEqual); OP(NotSame); OP(Or); OP(Return); OP(Same); OP(Set);
        OP(Subtract); OP(While); OP(ConstVar); OP(Var);
#undef OP
        types.insert({{"Object",&w.std.Index},{"Index",&w.std.Index},{"StdIndex",&w.std.Index},{"Number",&w.std.Number},
            {"Bool",&w.std.Boolean},{"Class",&w.std.Struct},{"Key",&w.std.String},{"String",&w.std.String},
            {"ListNode",&w.std.ListNode},{"StackFrame",&w.std.StackFrame},{"Parameters",&w.std.Map}});
    }
    Id id(CellI& c) const { return registry.id(&c); }
    CellI& cell(Id n) const {
        auto* p=registry.find(n);
        if (!p) throw std::invalid_argument("Unknown or expired cell");
        return *p;
    }
    CellI& resolve(const std::string& ref) {
        if (ref.starts_with("@")) return w.name(ref.substr(1));
        if (ref.starts_with("$")) return *types.at(ref.substr(1));
        return cell(aliases.at(ref));
    }
    Object& op(CellI& type, const std::string& name) {
        auto& c=*new Object(w,type,name);
        c.set(k.state,w.std.op.State.ready);
        return c;
    }
    // Return(expr) is the editor shorthand for the same Set emitted by Compiler.
    void prepareBody(CellI& body, CellI& parent, std::set<Id>& seen) {
        if (!seen.insert(id(body)).second) return;
        auto& type=body.__type__();
        if (&type==&w.std.op.Call && !body.has(k.parentFunction)) body.set(k.parentFunction,parent);
        if (&type==&w.std.op.Return && body.has(k.result) && &body[k.result].__type__()!=&w.std.op.Set) {
            Object& write=op(w.std.op.Set,"writeResult");
            write.set(k.cell,w.op.const_(parent));
            write.set(k.key,w.op.const_(k.value));
            write.set(k.value,body[k.result]);
            body.set(k.result,write);
        }
        if (!body.has(k.state)) return;
        for (auto* key:{&k.lhs,&k.rhs,&k.condition,&k.statement,&k.then,&k.else_,&k.input,&k.next,&k.result,&k.cell,&k.key,&k.value}) {
            if (body.has(*key) && &type!=&w.std.op.ConstVar && &type!=&w.std.op.Var)
                prepareBody(body[*key],parent,seen);
        }
    }
    void build(const Json& nodes) {
        if (!nodes.is_array() || nodes.size()>500) throw std::invalid_argument("Invalid graph");
        std::set<std::string> maps, parameterMaps;
        for (const auto& n:nodes) {
            if (n.at("kind")=="Class") {
                auto& type=*new Struct(w,n.at("label").get<std::string>());
                aliases[n.at("id")]=id(type);
            }
            for(const auto& [key,v]:n.at("links").items()) {
                if (key=="@methods" || key=="@parameters") maps.insert(v.get<std::string>());
                if (key=="@parameters") parameterMaps.insert(v.get<std::string>());
            }
        }
        for(const auto& n:nodes) {
            std::string key=n.at("id"),kind=n.at("kind"),label=n.at("label");
            if (kind=="Class") continue;
            CellI* c=nullptr;
            if (kind=="Number") c=new Number(w,n.at("num").get<int>());
            else if (kind=="Bool") c=&w.toCellBool(n.at("num").get<bool>());
            else if (kind=="String" || kind=="Key") c=new String(w,label);
            else if (maps.contains(key)||kind=="Parameters") c=new Map(w,w.std.Cell,w.std.Cell,label);
            else if (kind=="StdIndex") c=new Object(w,w.std.Index,w.name("constructor"),label);
            else if (kind=="Index" || kind=="Object") {
                if (n.contains("customType")) c=new Object(w,resolve(n.at("customType")),label);
                else c=new Index(w,label);
            } else if (kind=="ListNode" || kind=="StackFrame") c=new Object(w,*types.at(kind),label);
            else c=&op(*types.at(kind),label);
            if(kind!="Bool") c->label(label);
            aliases[key]=id(*c);
        }
        for (const auto& n:nodes) {
            CellI& c=resolve(n.at("id"));
            for (const auto& [key,ref]:n.at("links").items()) {
                CellI& dest=resolve(ref);
                CellI& name=resolve(key);
                if (&name==&k.state || &name==&k.__type__) continue;
                if (n.at("kind") == "StdIndex") {
                    // The StdLib implementation keeps data and type metadata in
                    // separate cells. Inserting through its method updates both.
                    static_cast<Object&>(c).method(w.name("insert"), {k.key,name}, {k.value,dest});
                } else if (auto* st=dynamic_cast<Struct*>(&c)) {
                    if (&name!=&k.methods || !(st->m_methods=dynamic_cast<Map*>(&dest)))
                        throw std::invalid_argument("Class.methods requires a map");
                } else {
                    if(auto* t=dynamic_cast<Struct*>(&c.__type__()); t && n.at("kind")=="Object" && n.contains("customType") && !t->hasMember(name))
                        t->addMember(name,w.op.member(name,dest.__type__()));
                    c.set(name,dest);
                }
            }
        }
        // The compiler normally creates parametersType. In a hand-drawn program
        // dynamic dispatch can select any method. Describe the possible keys once;
        // has(key) still selects only arguments actually passed in each frame.
        std::set<std::string> argumentKeys;
        for (const auto& n:nodes) if (parameterMaps.contains(n.at("id").get<std::string>()))
            for (const auto& [key,v]:n.at("links").items()) argumentKeys.insert(key);
        for (const auto& n:nodes) if(n.at("kind")=="Function") {
            auto& f=resolve(n.at("id"));
            auto& schema=*new Struct(w,f.label()+".input");
            for (const auto& key:argumentKeys) {
                auto& arg=resolve(key);
                schema.addMember(arg,w.op.member(arg,w.std.Cell));
            }
            f.set(k.parametersType,schema);
            std::set<Id> seen;
            if (f.has(k.op)) prepareBody(f[k.op],f,seen);
        }
    }
    bool running() const { return runner && !runner->finished(); }

    void rewindLive() {
        if (!live.attached()) throw std::runtime_error("No live OP");
        runner.reset();
        savedStacks.clear();
        live.rewind();
    }

    void start(CellI& c) {
        auto& type=c.__type__();
        if(running()) throw std::runtime_error("Activation in progress");
        if (live.attached()) live.begin();
        root=id(c);count=0;peak=0;fn=0;savedStacks.clear();
        if (&type==&w.std.op.Function) {
            if(!c.has(k.stack)) dynamic_cast<Object&>(c).createSelfStack();
            fn=root;peak=1;
        }
        if (&type==&w.std.op.Call && !c.has(k.parentFunction)) {
            auto& host=op(w.std.op.Function,"caller");
            host.createSelfStack();
            c.set(k.parentFunction,host);
        }
        runner=std::make_unique<OpActivator>(c);
    }
    Json advance(unsigned limit,bool frame) {
        if (!runner) throw std::runtime_error("No active session");
        auto& ops=w.std.op;
        Json events=Json::array();
        while (limit-- && !runner->finished()) {
            if (++count>20000) throw std::runtime_error("Step limit: 20000");
            auto& c=runner->current();
            auto& type=c.__type__();
            Id cid=id(c);
            if (!cid) throw std::runtime_error("Expired current cell");
            auto* state=c.has(k.state)?&c[k.state]:nullptr;
            const bool push=state==&ops.Call.State.stackPushAndCall;
            const bool pop=state==&ops.Function.State.activateOp;
            if (push && savedStacks.size()>=64) throw std::runtime_error("Call depth limit: 64");
            if (state==&ops.Delete.State.activateInput) {
                auto& target=c[k.input][k.value];
                if(!allocated.erase(id(target))) throw std::runtime_error("Delete requires an object created by New");
                for (auto [ref,uid]:aliases) {
                    auto* source=dynamic_cast<Object*>(registry.find(uid));
                    if (source && source!=&c[k.input] && source->has(k.value) && &source->get(k.value)==&target)
                        source->erase(k.value);
                }
            }
            if (state && state->label().ends_with("activateRhs") &&
                (&type==&ops.Add || &type==&ops.Subtract || &type==&ops.Multiply || &type==&ops.Divide ||
                 &type==&ops.GreaterThan || &type==&ops.GreaterThanOrEqual || &type==&ops.LessThan || &type==&ops.LessThanOrEqual)) {
                auto* left=dynamic_cast<Number*>(&c[k.lhs][k.value]);
                auto* right=dynamic_cast<Number*>(&c[k.rhs][k.value]);
                if (!left || !right) throw std::runtime_error("Two numbers required");
                int64_t x=left->value(), y=right->value();
                if (&type==&ops.Divide && y==0) throw std::runtime_error("Division by zero");
                auto value=&type==&ops.Add?x+y:&type==&ops.Subtract?x-y:&type==&ops.Multiply?x*y:&type==&ops.Divide?x/y:0;
                if (value>INT32_MAX || value<INT32_MIN) throw std::overflow_error("32-bit overflow");
            }
            // Objects created with bare New in the editor have no compiler-generated
            // constructor. Declare each new field on their own runtime type.
            if (state==&ops.Set.State.activateValue) {
                auto& object=c[k.cell][k.value];
                auto& key=c[k.key][k.value];
                if (allocated.contains(id(object)) && &key!=&k.__type__) {
                    if (&object.__type__()==&w.std.Index) object.set(k.__type__,*new Struct(w));
                    auto* schema=dynamic_cast<Struct*>(&object.__type__());
                    if (schema && schema->label().empty() && !schema->hasMember(key))
                        schema->addMember(key,w.op.member(key,c[k.value][k.value].__type__()));
                }
            }
            live.beforeStep(c, state);
            auto prior=fn;
            runner->step();
            auto& next=runner->current();
            if(state==&ops.New.State.activateObjectType) allocated.insert(id(c[k.value]));
            if(push) {
                savedStacks.push_back({prior,cid});
                fn=id(next);
                peak=std::max(peak,static_cast<Id>(savedStacks.size()+1));
            } else if (pop) {
                fn=0;
                if(!savedStacks.empty()){fn=savedStacks.back().first;savedStacks.pop_back();}
            }
            Id value=c.has(k.state) && c.has(k.value) && &type!=&ops.Set ? id(c[k.value]):0;
            auto to=c.has(k.state)? c[k.state].label():"";
            events.push_back({cid,id(next),to,value,push?1:pop?-1:0});
            if(frame&&(push||pop))break;
        }
        return {{"events",events},{"current",id(runner->current())},{"root",root},{"fn",fn},
                {"count",count},{"peak",peak},{"done",runner->finished()}};
    }
};
}
