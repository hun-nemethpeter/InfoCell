#include "Finder.h"
#include "Studio.h"
#include <optional>
#include "arc/Task.h"
#include "cells/Compiler.h"
#include "cells/tests/TestLib.h"
#ifdef __EMSCRIPTEN__
#include <emscripten/bind.h>
#endif

namespace infocell::web {
struct Engine {
    World w;
    Snapshot graph{w};
    std::unique_ptr<Program> program;
    std::unique_ptr<infocell::arc::TaskSet> tasks;
    struct TestLibrary {
        TestSyms symbols;
        Ast::Scope scope;
        Compiler compiler;
        TestLib lib;
        TestLibrary(World& w) : symbols(w),scope(w,"testRootScope"),compiler(w),lib(w,scope,compiler,symbols) {
            lib.include(w.stdLib());
            compiler.compile(lib);
            lib.mergeTo(w.stdLib());
        }
    };
    std::unique_ptr<TestLibrary> tests;
    // Keep standalone finders alive in this World, independently of the editor program.
    Studio studio{w};
    FinderLab finderLab{w, studio};
    std::vector<std::unique_ptr<ToolFinder>> finders;
    std::map<std::pair<std::string, std::vector<Id>>, Id> factCopies;
    std::set<Id> customFinders;
    Id id(CellI& c) { return w.registry.id(&c); }

    // Build an editable knowledge index only after every fact has compiled.
    // Re-running a query with unchanged facts keeps the same finder.
    void copyFacts(const Json& edit, Json& result) {
        const auto& facts = edit.at("facts");
        if (!facts.is_array() || facts.empty() || facts.size() > 16)
            throw std::invalid_argument("Invalid lesson fact list");
        std::string name;
        if (edit.contains("custom")) {
            // A draft number belongs to this editor session only. It never
            // names a built-in lesson or crosses the file boundary.
            const auto& draft = edit.at("custom");
            if (edit.contains("lesson") || !draft.is_number_unsigned() || draft == 0)
                throw std::invalid_argument("Invalid custom lesson");
            name = "AST " + std::to_string(draft.get<uint64_t>());
        } else {
            const auto number = edit.at("lesson").get<int>();
            finderLab.loadLesson(number);
            name = "Match " + std::to_string(number);
        }
        std::vector<Id> inputs;
        for (const auto& tree : facts) {
            auto fact = studio.run(*program, {{"action","compileAsPrompt"},{"tree",tree}});
            if (!fact.value("finder", false)) throw std::invalid_argument("Expected a fact");
            auto input = fact.at("op").get<Id>();
            auto& cell = *w.registry.find(input);
            if (!cell.__type__().has(w.id.primitiveTool)
                && !(&cell.__type__() == &w.std.ast.For && cell.missing(w.id.statement)))
                throw std::invalid_argument("Expected one fact or a loop header");
            inputs.push_back(input);
        }
        // Two lessons may start with identical facts. Registrations made in
        // one personal copy must not affect another exercise.
        auto key = std::make_pair(name, inputs);
        auto it = factCopies.find(key);
        if (it == factCopies.end()) {
            auto finder = std::make_unique<ToolFinder>(w);
            for (auto input : inputs) finder->addPrompt(*w.registry.find(input));
            finder->label(name + " · ToolFinder " + std::to_string(finders.size() + 1));
            finders.push_back(std::move(finder));
            it = factCopies.emplace(std::move(key), id(*finders.back())).first;
            if (edit.contains("custom")) customFinders.insert(it->second);
        }
        result["finderId"] = it->second;
        result["factInputs"] = inputs;
    }

    Json checks() {
        if (!tests) tests=std::make_unique<TestLibrary>(w);
        auto& k=w.id;
        auto& first=w.op.const_(w.std.Char);
        auto& second=w.op.const_(w.arc.Color);
        Json result;
        for(int i=0;i<2;++i){
            Object comparison(w,w.std.op.Same);
            comparison.set(k.state,w.std.op.State.ready);
            comparison.set(k.lhs,first);
            comparison.set(k.rhs,i?second:first);
            OpActivator activator(comparison);
            while (!activator.finished()) activator.step();
            if (&comparison[k.value]!=&w.toCellBool(!i)) throw std::runtime_error("BasicControlOpTest");
            auto start=w.ap.m_time.value();
            comparison();
            if (&comparison[k.value]!=&w.toCellBool(!i) || w.ap.m_time.value()-start!=5)
                throw std::runtime_error("BasicControlOpTest: activate()");
        }
        result["basic"]=true;
        auto& type=w.getStruct("test::TestStruct");
        auto& method=dynamic_cast<Object&>(type[k.methods][k.index][w.name("factorial")][k.value][k.value]);
        // Keep the receiver alive for as long as a compiled Get can refer to it.
        Object receiver(w,type,"testNumber");
        const int expected[]={1,1,2,6,24,120};
        for(int i=0;i<17;i++) {
            int n=std::min(i,5);
            auto before=w.registry.size();
            method.createSelfStack();
            auto& base=method[k.stack];
            auto& input=base[k.value][k.input];
            input.set(k.input,w.pools.numbers.get(n));
            input.set(k.self,receiver);
            bool described=false;
            for(auto& m:input.membersList()) if(&m[k.key]==&k.input)described=true;
            OpActivator op(method);
            unsigned depth=1,peak=1,ticks=0;
            while(!op.finished()){
                auto& c=op.current();
                if (c.has(k.state) && &c[k.state]==&w.std.op.Call.State.stackPushAndCall)
                    peak=std::max(peak,++depth);
                if (c.has(k.state) && &c[k.state]==&w.std.op.Function.State.activateOp) --depth;
                op.step();
                if(++ticks>10000) throw std::runtime_error("RecursiveCall step limit");
            }
            int value=dynamic_cast<Number&>(method[k.value]).value();
            bool clean=depth==0 && &method[k.stack]==&base && !base.has(k.next);
            Object::clearStack(method);
            clean=clean && (i<7 || before==w.registry.size());
            method.createSelfStack();
            auto& referenceInput=method[k.stack][k.value][k.input];
            referenceInput.set(k.input,w.pools.numbers.get(n));
            referenceInput.set(k.self,receiver);
            auto firstTick=w.ap.m_time.value();
            method();
            bool identical=w.ap.m_time.value()-firstTick==ticks && dynamic_cast<Number&>(method[k.value]).value()==value;
            Object::clearStack(method);
            clean=clean && (i<7 || before==w.registry.size());
            result["rows"].push_back({{"input",n},{"expected",expected[n]},{"value",value},{"depth",peak},{"ticks",ticks},
                {"identical",identical},{"clean",clean},{"pass",identical&&described&&clean&&peak==n+1&&value==expected[n]}});
        }
        return result;
    }

    static void validateGrid(const Json& g) {
        if (!g.is_array()||g.empty()||g.size()>30||g[0].empty()||g[0].size()>30)
            throw std::invalid_argument("Grid size must be 1..30");
        for (const auto& row:g) {
            if (!row.is_array()||row.size()!=g[0].size()) throw std::invalid_argument("Grid must be rectangular");
            for (const auto& val:row)
                if (!val.is_number_integer()||val<0||val>9) throw std::invalid_argument("Pixel color must be 0..9");
        }
    }
    Id importTask(const Json& req) {
        const auto& data=req.at("task");
        auto key=req.at("taskId").get<std::string>();
        for(auto part:{"train","test"}){
            auto& list=data.at(part);
            if(!list.is_array()||list.empty()) throw std::invalid_argument("Empty ARC dataset");
            for(auto& pair:list){
                validateGrid(pair.at("input"));
                if (pair.contains("output")||std::string(part)=="train")validateGrid(pair.at("output"));
            }
        }
        tasks=std::make_unique<infocell::arc::TaskSet>(w);
        tasks->loadJson(Json{{key,data}});
        if(req.contains("outputs")){
            const auto& solutions=req.at("outputs");
            for(const auto& grid:solutions) validateGrid(grid);
            tasks->addSolutionsJson(Json{{key,solutions}});
        }
        return id(tasks->m_tasks.at(key).m_cellTask);
    }
    Json probe() {
        // Use the same address twice. The second object's ID must be fresh.
        std::optional<Number> slot;
        auto& first=slot.emplace(w,11);
        auto old=id(first);
        slot.reset();
        auto& number=slot.emplace(w,12);
        if (!id(number) || old==id(number) || w.registry.find(old))
            throw std::runtime_error("ID reused");
        auto& key=w.name("");
        auto& key2=w.name("second");
        Set set(w,w.std.String);
        set.add(key2);
        Map map(w,w.std.Cell,w.std.Cell);
        map.add(key,key2);
        Index dict(w);
        Number orphan(w,135);
        dict.set(key,number);
        dict.set(key2,number);
        dict.set(w.id.self,dict);
        graph.read();
        auto edge=[&](CellI& from,CellI& k)->Id{
            auto p=graph.data.at(id(from));
            for(Id i=0;i<graph.data[p+3];++i)
                if(graph.data[p+4+2*i]==id(k))return graph.data[p+5+2*i];
            return 0;
        };
        bool connected=graph.data.at(id(orphan)) && edge(dict,key)==id(number) && edge(dict,key2)==id(number)
            && edge(dict,w.id.self)==id(dict) && edge(key,w.id.size)==id(w.pools.numbers.get(0));
        connected=connected && edge(map,w.id.first)==edge(map[w.id.list],w.id.first)
            && edge(map,w.id.first) && edge(map,w.id.first)==edge(map,w.id.last)
            && edge(set,w.id.index) && edge(set,w.id.first) && edge(set,w.id.first)==edge(set,w.id.last);
        auto stable=graph.data;
        graph.read();
        if(!connected || stable!=graph.data || graph.errors || graph.dangling) throw std::runtime_error("Unstable graph");
        dict.erase(key);
        graph.read();
        if(edge(dict,key) || edge(dict,key2)!=id(number) || graph.errors || graph.dangling)
            throw std::runtime_error("Index::erase");
        return true;
    }
    Json execute(const Json& req) {
        Json out=Json::object();
        if(req.value("probe",false))out["probe"]=probe();
        if (req.contains("build")){
            if (program && program->live.attached()) throw std::runtime_error("Close the live OP before rebuilding");
            program=std::make_unique<Program>(w);
            program->build(req.at("build"));
            out["studioTypes"] = studio.schema(*program);
            out["studioRefs"] = studio.programReferences();
            out["studioTables"] = {{"A",id(studio.tableA)},{"B",id(studio.tableB)}};
            out["aliases"]=program->aliases;
            for(auto& [key,v]:program->types) out["types"][key]=id(*v);
            for(auto& key:req.at("keys"))out["keys"][key.get<std::string>()]=id(w.name(key));
            out["trueId"]=id(w.true_);out["falseId"]=id(w.false_);
        }
        if(req.contains("task")) out["taskRoot"]=importTask(req);
        if(req.contains("tests"))out["tests"]=checks();
        if (req.contains("studio")) {
            if (!program) throw std::runtime_error("No program");
            out["studioResult"] = studio.run(*program, req.at("studio"));
            if (req.contains("studioFacts")) {
                if (req.at("studio").at("action") != "compileAsPrompt" || !out["studioResult"].value("finder", false))
                    throw std::invalid_argument("Expected a lesson query");
                copyFacts(req.at("studioFacts"), out["studioResult"]);
            }
        }
        if (req.contains("finderLesson")) {
            out["lesson"] = finderLab.loadLesson(req.at("finderLesson").get<int>());
        }
        if (req.value("createToolFinder", false)) {
            auto finder = std::make_unique<ToolFinder>(w);
            finder->label("ToolFinder " + std::to_string(finders.size() + 1));
            out["createdFinder"] = id(*finder);
            finders.push_back(std::move(finder));
        }
        if (req.contains("openOp") || req.contains("closeOp") || req.contains("resetOp")
            || req.contains("startOp") || req.contains("start") || req.contains("steps")) {
            if (!program) throw std::runtime_error("No program");
            auto& p = *program;
            if (req.contains("openOp") || req.contains("closeOp")) {
                if (p.running()) throw std::runtime_error("Activation in progress");
                if (req.contains("openOp")) out["liveOp"] = studio.open(p, req.at("openOp"));
                else p.live.close();
                p.runner.reset();
            }
            if (req.contains("resetOp")) p.rewindLive();
            if (req.contains("startOp")) {
                const auto& op = req.at("startOp");
                if (!op.is_number_unsigned() || op.get<uint64_t>() > std::numeric_limits<Id>::max())
                    throw std::invalid_argument("Invalid OP ID");
                p.start(p.live.root(op.get<Id>()));
            }
            if (req.contains("start")) {
                if (p.live.attached()) throw std::runtime_error("Use the attached OP");
                p.start(p.resolve(req.at("start")));
            }
            if (req.contains("steps")) {
                try {
                    out["run"] = p.advance(req.at("steps"), req.value("frame", false));
                } catch (...) {
                    if (p.live.attached()) p.rewindLive();
                    throw;
                }
            }
        }
        std::vector<ToolFinder*> libraries{ &w.stdLib().toolFinder(), &w.arcLib().toolFinder() };
        if (tests) libraries.push_back(&tests->lib.toolFinder());
        if (studio.library) libraries.push_back(&studio.library->toolFinder());
        if (req.contains("finder") || req.value("snapshot", true)) {
            out["finderInputs"] = finderLab.inputs(program.get(), libraries);
            for (const auto& item : studio.inputs) out["finderInputs"].push_back(item);
        }
        if (req.contains("finder")) {
            const auto& operation = req.at("finder");
            // The editable AST is the source of truth for these facts.
            if (operation.at("action") == "register" && customFinders.contains(operation.at("finder").get<Id>()))
                throw std::invalid_argument("Edit custom lesson facts in the AST editor");
            out["finderResult"] = finderLab.run(operation, out.at("finderInputs"));
        }
        if(req.value("snapshot",true)){
            graph.read();
            out["read"]={{"millis",graph.millis},{"materialized",graph.lazyCreated},{"bytes",graph.data.size()*sizeof(Id)}};
            if(req.value("stability",false)){
                auto a=graph.data;
                graph.read();
                out["stable"]=a==graph.data && !graph.lazyCreated;
                out["read"]["secondMillis"]=graph.millis;
            }
            out["stats"]={{"cells",w.registry.size()},{"edges",graph.edges},{"errors",graph.errors},
                          {"missing",graph.dangling},{"diagnostics",graph.diagnostics}};
            out["labels"]=graph.labels;
            out["typeKey"]=id(w.id.__type__);
            out["finderType"] = id(w.std.ToolFinder);
            out["studioAlternates"] = studio.alternateUnknowns();
            out["libraries"] = { id(w.stdLib()), id(w.arcLib()) };
            if (studio.library) out["libraries"].push_back(id(*studio.library));
            if (tests) out["libraries"].push_back(id(tests->lib));
        }
        return out;
    }
    std::string request(const std::string& msg){
        std::string error;
        try {return execute(Json::parse(msg)).dump(-1,' ',false,Json::error_handler_t::replace);}
        catch (const std::exception& e){error=e.what();}
        catch (const char* e){error=e;}
        catch (const std::string& e){error=e;}
        catch (...){error="Unknown C++ error";}
        return Json{{"error",error}}.dump();
    }
#ifdef __EMSCRIPTEN__
    emscripten::val snapshot() {return emscripten::val(emscripten::typed_memory_view(graph.data.size(),graph.data.data()));}
#endif
};
}
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_BINDINGS(InfoCell){
    using infocell::web::Engine;
    emscripten::class_<Engine>("InfoCellEngine").constructor<>()
        .function("request",&Engine::request)
        .function("snapshot",&Engine::snapshot);
}
#else
int main(){
    infocell::web::Engine engine;
    std::string line;
    while(std::getline(std::cin,line)) {
        auto result=infocell::web::Json::parse(engine.request(line));
        result.erase("labels");
        std::cout<< result.dump() << std::endl;
    }
}
#endif
