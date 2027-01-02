"""Offline checks for the packaged HTMLs. Requires Playwright with Chromium."""
from pathlib import Path
import json
import shutil
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent.parent
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which("chromium"), headless=True)
    for lang in ("hu", "en"):
        page = browser.new_page(viewport={"width": 1380, "height": 900}, offline=True)
        page.set_default_timeout(60000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_content((root/"doc"/f"OpActivator.{lang}.html").read_text(encoding="utf-8"))

        def wait():
            page.wait_for_function("!!session?.stats && !waiting.size && !executing")
            assert page.evaluate("!session.stats.missing && !session.stats.errors"), page.evaluate("session.stats")

        def upload(name, obj):
            page.locator("#arcFile").set_input_files({
                "name": name + ".json", "mimeType": "application/json",
                "buffer": json.dumps(obj).encode()})

        wait()
        page.click("#finderOpen")
        page.wait_for_selector("#tfInstance")
        standard = page.input_value("#tfInstance")
        assert page.locator("#tfInstance option").count() == 2
        assert int(standard) == page.evaluate("getEdge(session.libraries[0],'toolFinder')")
        assert page.inner_text("#tfLogical") == ("Logikai nézet" if lang == "hu" else "Logical view")
        page.locator('#tfTree [data-fold][aria-expanded="false"]').first.click()
        leaf = page.locator("#tfTree .terminal [data-node]").first
        node = leaf.get_attribute("data-node")
        leaf.click()
        assert "effect" in page.inner_text("#tfInspector .tfEntry")
        key = page.evaluate("""node => {
            const pair=getEdge(getEdge(node,'data'),'value');
            return listValues(getEdge(pair,'key')).map(nameOf)
        }""", int(node))
        assert key and page.locator(".tfTokens button").all_text_contents() == key
        page.click("#tfDetail")
        assert page.locator("#tfTree .chosen button").get_attribute("data-jump") == node
        data = page.evaluate("id=>getEdge(id,'data')", int(node))
        page.click(f'#tfTree [data-jump="{data}"]')
        assert f"#{data} " in page.inner_text("#tfInspector .entity")
        page.click("#tfBack")
        page.click("#tfLogical")
        assert page.locator("#tfTree .chosen [data-node]").get_attribute("data-node") == node
        page.click("#tfNew")
        page.wait_for_function("!waiting.size && document.querySelector('#tfInstance').selectedIndex===2")
        empty = page.input_value("#tfInstance")
        assert empty != standard
        assert page.locator("#tfIndexes b").all_text_contents() == ["0"] * 5
        assert page.locator("#tfTree [data-node]").count() == 1
        def operation(action):
            page.click("#tf" + action)
            wait()
            assert page.get_attribute("#tfAfter", "aria-pressed") == "true", page.inner_text("#tfResult")
            assert page.inner_text("#tfResult b") == action

        def choose_example(name):
            rid = page.evaluate("name=>session.finderInputs.find(i=>i.source==='sample'&&label(i.id)===name).id", name)
            page.select_option("#tfInput", str(rid))

        assert "op::Set" in page.inner_text("#tfInput option:checked")
        operation("Match")
        assert page.locator("[data-hit]").count() == 0
        assert ("Nincs találat" if lang == "hu" else "No match") in page.inner_text("#tfResult")
        operation("Serialize")
        tokens = page.locator("#tfResult .tfFlow button").all_text_contents()
        assert tokens[:3] == ["op", "type", "op::Equal"] and "variable" in tokens
        page.click("#tfBefore")
        assert page.locator("#tfResult .tfFlow button").count() == 0
        assert page.is_disabled("#tfRegister")
        page.click("#tfAfter")
        assert page.locator("#tfResult .tfFlow button").all_text_contents() == tokens
        page.locator("#tfResult .jump").last.click()
        assert "List" in page.inner_text("#tfInspector")
        page.click("#tfLogical")
        operation("Register")
        assert page.locator("#tfIndexes b").all_text_contents() == ["1", "0", "0", "0", "1"]
        assert page.locator("#tfInspector .tfTokens button").all_text_contents() == tokens
        registered = page.locator("#tfTree .marked button[data-node]").get_attribute("data-node")
        page.click("#tfBefore")
        assert page.locator("#tfIndexes b").all_text_contents() == ["0"] * 5
        assert page.locator("#tfTree .terminal").count() == 0
        page.click("#tfDetail")
        assert "children" not in page.inner_text("#tfInspector")
        page.click("#tfAfter")
        assert page.locator("#tfTree .chosen button").get_attribute("data-jump") == registered
        assert "data" in page.inner_text("#tfInspector")
        page.click("#tfLogical")
        choose_example("pixel.green = 5")
        operation("Match")
        assert page.get_attribute("[data-hit]", "data-hit") == registered
        assert "op::Set" in page.inner_text("#tfResult")
        page.click("#tfBefore")
        assert page.locator("#tfTree .terminal").count() == 1
        assert not page.locator("#tfTree .marked").count()
        page.click("#tfAfter")
        assert page.locator("#tfTree .marked").count() == 1
        page.click("#tfInspector [data-use]")
        assert "op::Set" in page.inner_text("#tfInput option:checked")
        assert page.is_disabled("#tfBefore")

        page.click('#tfIndexes [data-index="knowledge"]')
        page.click("#tfDetail")
        root_id = page.evaluate("id=>getEdge(getEdge(id,'knowledge'),'rootNode')", int(empty))
        assert page.locator("#tfTree .chosen button").get_attribute("data-jump") == str(root_id)
        page.click(f'#tfPath [data-jump="{empty}"]')
        solvers = page.evaluate("id=>getEdge(id,'solvers')", int(empty))
        page.click(f'#tfTree [data-jump="{solvers}"]')
        assert page.locator('#tfIndexes [aria-pressed="true"]').get_attribute("data-index") == "solvers"
        page.click("#tfBack")
        page.click("#tfBack")
        assert page.locator("#tfTree .chosen button").get_attribute("data-jump") == str(root_id)
        page.click("#cancel")
        page.set_viewport_size({"width": 390, "height": 844})
        page.click("#finderOpen")
        page.wait_for_selector("#tfInstance")
        assert page.input_value("#tfInstance") == empty
        page.select_option("#tfInstance", standard)
        page.click("#tfLogical")
        page.click('#tfIndexes [data-index="selfBuilders"]')
        assert int(page.inner_text('#tfIndexes [aria-pressed="true"] b')) > 0
        page.click("#tfFit")
        assert page.evaluate("document.querySelector('#finderPanel').scrollWidth <= innerWidth")
        page.click("#cancel")
        page.set_viewport_size({"width": 1380, "height": 900})
        print(lang, "PASS ToolFinder, Serialize, Register, Match, before/after, cell navigation", flush=True)

        page.click("#finderOpen")
        page.click("#tfLogical")
        pinned = int(page.get_attribute("#tfInspector [data-pin]", "data-pin"))
        page.click("#tfInspector [data-pin]")
        assert page.evaluate("current().live") == pinned
        assert page.is_disabled("#step")
        page.click("#pinInspect")
        assert int(page.get_attribute("#cellDetail [data-pin]", "data-pin")) == pinned
        page.click("#cellDetail [data-pin]")
        assert page.evaluate("session.pins.size===1 && !JSON.stringify(draft(g)).includes('pin-')")
        page.click("#unpin")

        # Build a tree from scratch, compile the actual parameter access graph,
        # then edit a prompt in place without replacing the selected World.
        page.click("#studioOpen")
        page.wait_for_selector("#stTree .stCell")
        assert page.inner_text("#stExpr") == "pixel.green = 5"
        page.click("#stNew")
        assert page.is_disabled("#stCompile") and page.is_disabled("#stPrompt")
        page.select_option('[data-type="r"]', "Add")
        page.fill('[data-literal="r.1"]', "-12")
        page.select_option("#stWrap", "Multiply")
        assert page.inner_text("#stExpr") == "0 + (-12 × 0)", page.inner_text("#stExpr")
        page.click("#stUndo")
        assert page.inner_text("#stExpr") == "0 + -12"
        page.click("#stRedo")
        page.select_option("#stSample", "guard")
        assert page.is_disabled("#stPrompt") and page.is_enabled("#stCompile")
        page.click("#stCompile")
        wait()
        assert page.get_attribute("#stOp", "aria-pressed") == "true", page.inner_text("#stMessage")
        assert "op::Function" in page.inner_text("#stResult")
        assert page.locator("#stFinder").count() == 0
        assert page.locator("#stTree .stSummary").count() == 4
        page.locator("#stTree .stSummary").first.click()
        assert page.locator("#stTree .stSummary").count() == 3
        assert page.locator("#stTree [data-kind=FunctionRef]").count() == 1
        page.click("#stAst")
        page.select_option("#stSample", "query")
        assert page.is_disabled("#stCompile") and page.is_enabled("#stPrompt")
        page.select_option('[data-type="r.1"]', "Number")
        page.fill('[data-literal="r.1"]', "19")
        assert page.inner_text("#stExpr") == "pixel.green = 19"
        page.click("#stPrompt")
        wait()
        assert page.locator("#stTree .stSlot").all_text_contents() == ["lhs", "cell", "key", "rhs"]
        assert page.input_value('[data-literal="r.1"]') == "19"
        page.fill('[data-literal="r.1"]', "23")
        assert not page.locator("#stFinder").count()
        page.click("#stBuild")
        wait()
        built = page.evaluate("session.studioResult.op")
        page.click("#stFinder")
        assert int(page.input_value("#tfInput")) == built
        assert "pixel.green = 23" in page.inner_text("#tfInput option:checked")
        assert page.input_value("#tfInstance") == standard
        page.select_option("#tfInstance", empty)
        page.click('#tfIndexes [data-index="knowledge"]')
        operation("Register")
        operation("Match")
        assert page.locator("#tfResult [data-hit]").count() == 1
        page.click("#tfEdit")
        page.click("#stAst")
        assert page.inner_text("#stExpr") == "pixel.green = 19"
        page.click("#stImport")
        assert page.inner_text("#stExpr") == "pixel.green = 23"
        page.set_viewport_size({"width": 390, "height": 838})
        page.click("#stFit")
        assert page.evaluate("$('studio').scrollWidth <= $('studio').clientWidth")
        page.click("#stOp")
        page.locator("#stResult [data-explore]").last.click()
        assert f"#{built}" in page.inner_text("#cellDetail")
        page.click("#editStudioCell")
        assert page.inner_text("#stExpr") == "pixel.green = 23"
        page.set_viewport_size({"width": 1380, "height": 900})
        page.select_option("#stSample", "sum")
        page.click("#stBuild")
        wait()
        page.evaluate("window.original = {worker, session, generation, g, op:session.studioResult.op}")
        page.click("#stCanvas")
        wait()
        assert page.is_visible("#liveBar") and not page.is_visible("#dialog")
        assert page.evaluate("liveId(g.start)===original.op && session===original.session && worker===original.worker")
        page.click("#fast")
        wait()
        assert page.evaluate("target(g,current(),'value').num===3")
        assert page.evaluate("getEdge(original.op,'value')===liveId(target(g,current(),'value').id)")
        page.keyboard.press("Control+z")
        wait()
        assert page.evaluate("g===original.g && session===original.session && current().kind==='Get'")
        print(lang, "PASS AST / OP, editing, both compilers, ToolFinder handoff and activation", flush=True)

        page.click("#studioOpen")
        page.click("#stAst")
        page.select_option("#stSample", "remove")
        if lang == "hu":
            # The sample must also be constructible from an empty draft.
            page.click("#stNew")

            def choose(path, kind):
                page.select_option(f'[data-type="{path}"]', kind)

            choose("r", "Function")
            choose("r.0.0", "If")
            choose("r.0.0.0", "Not")
            choose("r.0.0.0.0", "Call")
            choose("r.0.0.1", "Return")
            page.click('[data-add="r.0"]')
            choose("r.0.1", "Erase")
            choose("r.0.1.0", "Self")
            choose("r.0.1.1", "Parameter")
            page.click('[data-add="r.0"]')
            choose("r.0.2", "Call")
            page.select_option('[data-method="r.0.2"]', "removeMember")
            assert page.evaluate("session.studio.ast.tree") == page.evaluate("studioSamples(true).remove")
        assert page.locator("#stTree [data-method]").count() == 2
        page.fill('[data-signature="parameter"]', "testKey")
        assert page.inner_text("#stExpr").count("$testKey") == 3
        page.click("#stCompile")
        wait()
        assert page.get_attribute("#stOp", "aria-pressed") == "true", page.inner_text("#stMessage")
        assert page.locator("#stTree .stSummary").count() == 6
        assert page.inner_text("#stArgName") == "testKey"
        page.click('#stExpr [data-statement="r.0.1"]')
        assert page.get_attribute("#stTree .stChosen", "data-path") == "r.0.1"
        page.click('[data-type="r.0.1"]')
        page.fill("#stPicker input", "Set")
        assert page.locator('#stPicker [data-choice="Set"] svg').count() == 1
        page.click('#stPicker [data-choice="Set"]')
        assert page.evaluate("""() => {
            const h=document.querySelector('[data-path="r.0.1"]>.stHead');
            const o=getComputedStyle(h.querySelector('option'));
            return h.style.getPropertyValue('--opInk')===tone('Set')[0] && o.color!==o.backgroundColor
        }""")
        page.click("#stUndo")
        page.fill("#stArg", "blue")
        if lang == "en":
            page.uncheck("#stPresent")
        result = page.evaluate("session.studioResult")
        page.click("#stCanvas")
        wait()
        assert page.evaluate("liveId(g.start)") == result["function"]
        assert page.evaluate("liveId(target(g,current(),'op').id)") == result["op"]
        page.click("#step")
        wait()
        assert page.evaluate("runtime.count===1 && current().kind==='Function'")
        page.click("#nextCall")
        wait()
        assert page.locator(".frameCard").count() == 2
        assert "hasMember" in page.inner_text("#stackPane")
        assert page.evaluate("session===original.session && worker===original.worker")
        if lang == "hu":
            page.click("#reset")
            wait()
            assert page.evaluate("!runtime && !before && framesIn(g,runtime,selected).length===1")
        page.click("#fast")
        wait()
        assert page.evaluate("runtime.done && !failure")
        assert page.inner_text("#outcome") == ("blue · törölve" if lang == "hu" else "blue · absent")
        assert page.evaluate("""() => {
            const {receiver,key}=g.methodInput, self=g.nodes[receiver];
            return !self.links[key] && fields(self).some(k=>title(g.nodes[k])==='other')
        }""")
        page.click("#reset")
        wait()
        assert page.evaluate("!!g.nodes[g.methodInput.receiver].links[g.methodInput.key]") == (lang == "hu")
        page.click("#finderOpen")
        assert page.input_value("#tfInstance") == empty
        assert int(page.input_value("#tfInput")) == built
        operation("Match")
        assert page.locator("#tfResult [data-hit]").count() == 1
        page.click("#cancel")
        page.click("#liveExit")
        wait()
        assert page.evaluate("original.g===g && generation===original.generation && session===original.session")
        assert page.evaluate("session.studio.records.has(original.op) && !liveView")
        print(lang, "PASS live pins, Index::remove, OP picker, frame step and execution", flush=True)

        page.click("#step")
        wait()
        assert page.evaluate("runtime.count===1 && !runtime.done")
        page.click("#fast")
        wait()
        assert page.evaluate("target(g,current(),'value').num===1")
        page.click("#browse")
        page.click("#verify")
        page.wait_for_function('document.querySelector("#stability").textContent.includes("✓")')
        page.select_option("#scope", "orphan")
        assert page.locator("[data-list]").count()
        page.click("#cancel")
        page.click("#quickRecursion")
        page.click("#nextCall")
        wait()
        page.click("#stackTab")
        page.locator(".frameCard").first.click()
        page.wait_for_selector("#savedEdges")
        records = page.evaluate("""() => {
            const frame = framesIn(g,runtime,selected)[0].frame;
            return listValues(getEdge(liveId(frame.id),'ops')).map(id => ({
                id, type:label(typeOf(id)), target:getEdge(id,'target'),
                key:label(getEdge(id,'key')), value:getEdge(id,'value')
            }))
        }""")
        assert records and all(r["type"] == "op::SavedState" and r["target"] and r["key"] for r in records)
        rows = page.locator("#savedEdges [data-saved]")
        assert rows.evaluate_all("rows=>rows.map(r=>Number(r.dataset.saved))") == [r["id"] for r in records]
        missing = next(r for r in records if r["key"] == "currentParam" and not r["value"])
        absent = "Hiányzó él" if lang == "hu" else "Absent edge"
        assert absent in page.inner_text(f'#savedEdges [data-saved="{missing["id"]}"]')
        argument = page.evaluate("liveId(g.argument)")
        record = next(r["id"] for r in records if r["key"] == "value" and r["value"] == argument)
        page.click(f'#savedEdges [data-saved="{record}"] > button[data-jump]')
        page.wait_for_selector("#cellDetail .entity")
        assert f"#{record} " in page.inner_text("#cellDetail .entity")
        assert all(k in page.inner_text("#cellDetail .previewBox") for k in ("target", "key", "value"))
        page.click("#cancel")
        page.click("#language")
        assert page.evaluate("document.documentElement.lang") != lang
        assert page.locator(".frameCard").count()==2
        page.click("#fast")
        wait()
        assert page.inner_text("#outcome")=="= 120"
        page.click("#runTests")
        page.wait_for_selector(".checks")
        assert page.locator(".checks .good").count()==17
        page.click("#cancel")
        page.click("#finderOpen")
        page.wait_for_selector("#tfInstance")
        assert page.locator("#tfInstance option").count() == 3
        assert page.evaluate("session.libraries.every(id=>liveFinders().has(getEdge(id,'toolFinder')))")
        page.click("#cancel")
        print(lang, "PASS Get, snapshot stability, frames, recursion, language switch", flush=True)
        page.click("#finderOpen")
        page.wait_for_selector("#tfLesson")
        original = page.input_value("#tfInstance")
        page.click('#tfIndexes [data-index="knowledge"]')
        choose_example("pixel.green = X")
        previous_input = page.input_value("#tfInput")
        assert page.locator("#tfLesson optgroup option").count() == 16

        def lesson(number):
            page.select_option("#tfLesson", str(number))
            wait()
            assert page.input_value("#tfLesson") == str(number)
            assert page.is_visible("#tfGuide") and page.is_disabled("#tfRegister")
            assert page.is_hidden("#tfSolutions")

        lesson(9)
        assert page.is_disabled("#tfSerialize")
        assert "B[8] = 9" in page.inner_text("#tfGuide")
        question = page.inner_text("#tfGuide")
        operation("Match")
        answer = page.inner_text("#tfGuide")
        assert question != answer
        choices = page.locator('#tfSolutions [data-solution]:not([data-solution="0"])')
        assert choices.count() == 2 and page.locator("#tfTree .marked").count() == 4
        page.click("#tfBefore")
        assert page.is_hidden("#tfSolutions") and page.inner_text("#tfGuide") == question
        page.click("#tfAfter")
        assert page.inner_text("#tfGuide") == answer
        first = choices.filter(has_text="X = 1 · Y = 5 · Z = 3")
        result = int(first.get_attribute("data-solution"))
        first.click()
        assert int(page.get_attribute("#tfInspector [data-pin]", "data-pin")) == result
        assert page.locator("#tfInspector .matchBinding").count() == 3
        assert page.locator("#tfResult [data-hit]").count() == 2
        assert "B[5] = 3" in page.inner_text("#tfResult")
        page.locator("#tfInspector .matchBinding").first.get_by_text("KVPair").click()
        assert "key" in page.inner_text("#tfInspector") and "value" in page.inner_text("#tfInspector")
        page.click("#tfBack")
        assert "MatchResult" in page.inner_text("#tfInspector")
        page.click("#tfLogical")
        assert page.locator("#tfTree .marked").count() == 2
        page.click('[data-solution="0"]')
        assert page.locator("#tfTree .marked").count() == 4
        first.click()
        page.click("#tfInspector [data-pin]")
        assert page.evaluate("current().live") == result
        page.click("#pinInspect")
        assert page.locator("#cellDetail .matchBinding").count() == 3
        page.click("#cancel")
        page.click("#unpin")
        page.click("#finderOpen")
        page.click("#tfNext")
        wait()
        assert page.input_value("#tfLesson") == "10"
        lesson(5)
        page.click("#tfEdit")
        page.click("#stAst")
        page.click("#stImport")
        assert page.inner_text("#stExpr") == "{ pixel.green = X · pixel.blue = X }"
        assert page.is_enabled("#stPrompt") and page.is_disabled("#stCompile")
        page.click("#stPrompt")
        wait()
        page.click("#stFinder")
        assert page.is_disabled("#tfSerialize") and page.is_disabled("#tfRegister")
        operation("Match")
        assert choices.count() == 1 and "X = 7" in choices.inner_text()
        page.set_viewport_size({"width": 390, "height": 844})
        lesson(6)
        operation("Match")
        assert not choices.count() and "· 0" in page.inner_text("#tfSolutions")
        lesson(16)
        operation("Match")
        assert choices.count() == 1 and choices.inner_text().count("X #") == 2
        choices.click()
        assert page.locator("#tfInspector .matchBinding").count() == 2
        assert page.evaluate("$('finderPanel').scrollWidth <= innerWidth")
        page.select_option("#tfInstance", original)
        assert page.input_value("#tfInput") == previous_input
        assert page.input_value("#tfLesson") == "0" and page.is_hidden("#tfGuide")
        page.click("#cancel")
        page.set_viewport_size({"width": 1380, "height": 900})
        print(lang, "PASS MatchResult navigation, lesson isolation, prompt blocks, mobile", flush=True)

        # Enter directly from the AST tab and also return from a compiled query.
        page.click("#studioOpen")
        page.click("#stAst")
        assert page.locator("#stLesson option").count() == 17

        def edit_lesson(number):
            page.select_option("#stLesson", str(number))
            wait()
            assert page.input_value("#stLesson") == str(number)
            assert page.is_enabled("#stPrompt"), page.inner_text("#stMessage")

        edit_lesson(12)
        assert page.input_value('[data-type="r.1"]') == "VarDecl"
        assert page.is_disabled("#stCompile")
        page.fill('[data-literal="r.1.0"]', "position")
        assert page.input_value('[data-literal="r.2.0.1"]') == "position"
        page.fill('[data-literal="r.2.1"]', "8")
        page.click("#stTry")
        wait()
        operation("Match")
        assert choices.count() == 1 and "X = 3" in choices.inner_text()
        assert page.input_value("#tfLesson") == "12"
        page.click("#tfEdit")
        assert "position" in page.inner_text("#stExpr")
        edit_lesson(15)
        assert page.input_value('[data-type="r"]') == "For"
        page.click('[data-operand="r.2.0.0"]')
        assert page.evaluate("document.activeElement.dataset.literal") == "r.2.0.0"
        page.fill('[data-literal="r.2.0.0"]', "j")
        assert "for j in B" in page.inner_text("#stExpr")
        assert "B[j]" in page.inner_text("#stExpr") and "A[i]" in page.inner_text("#stExpr")
        page.click("#stUndo")
        assert "B[i]" in page.inner_text("#stExpr")
        page.click("#stRedo")
        assert "B[j]" in page.inner_text("#stExpr")
        page.fill('[data-literal="r.2.1.0.1"]', "j")
        assert page.is_disabled("#stPrompt") and page.is_disabled("#stTry")
        page.click("#stUndo")
        page.click("#stPrompt")
        wait()
        page.click("#stFinder")
        operation("Match")
        assert "X = 5" in choices.inner_text()
        lesson(13)
        original_lesson = page.input_value("#tfInstance")
        page.click("#tfEdit")
        assert page.input_value("#stLesson") == "13"
        page.select_option("#stPart", "1")
        assert "[1, 2]" in page.inner_text("#stExpr")
        page.click('[data-up="r.2.1"]')
        assert "[2, 1]" in page.inner_text("#stExpr")
        page.click("#stRestore")
        page.click('[data-drop="r.2.1"]')
        page.click('[data-add="r.2"]')
        assert "[1, 0]" in page.inner_text("#stExpr")
        page.click("#stUndo")
        page.select_option("#stPart", "0")
        page.click("#stTry")
        wait()
        assert page.input_value("#tfInstance") != original_lesson
        operation("Match")
        assert choices.count() == 2 and "X = 3" in page.inner_text("#tfSolutions")
        page.select_option("#tfInstance", original_lesson)
        operation("Match")
        assert choices.count() == 1 and "X = 5" in choices.inner_text()

        lesson(16)
        page.set_viewport_size({"width": 390, "height": 844})
        page.click("#tfEdit")
        assert page.input_value('[data-identity="r.1.1"]') == "2"
        assert page.is_disabled("#stRestore")
        page.select_option('[data-identity="r.1.1"]', "1")
        assert page.evaluate("$('studio').scrollWidth <= $('studio').clientWidth")
        page.click("#stTry")
        wait()
        operation("Match")
        assert choices.count() == 0
        page.click("#cancel")
        page.set_viewport_size({"width": 1380, "height": 900})
        print(lang, "PASS AST lesson editing, scoped rename, ordered headers, private facts and same-name captures", flush=True)
        if lang == "hu":
            page.click("#arcOpen")
            task = {"train":[{"input":[[1,2,3]],"output":[[3,2,1]]}],
                    "test":[{"input":[[1],[2]]},{"input":[[1]]}]}
            upload("solutions", {"a":[[[2],[1]],[[2]]]})
            upload("challenges", {"a":task,"b":task})
            page.wait_for_selector("details.testOutput")
            page.locator("details.testOutput summary").first.click()
            assert page.locator("details.testOutput[open] .pixels button").count()==2
            page.select_option("#taskSelect","b")
            page.wait_for_selector(".gridEmpty")
            assert page.locator(".gridEmpty").count()==2
            btn=page.locator(".pixels button").first
            pixel_id=btn.get_attribute("data-jump")
            btn.click()
            page.wait_for_selector(".swatch")
            assert "#"+pixel_id in page.inner_text("#cellDetail")
            assert "right" in page.inner_text("#cellDetail")
            page.click("#cancel")
            page.click("#arcOpen")
            upload("invalid", {"train":[{"input":[[30]]}],"test":[{"input":[[0]]}]})
            page.wait_for_function('document.querySelector("#arcMsg").textContent.includes("Invalid grid")')
            grid=[[x%10 for x in range(30)] for _ in range(30)]
            pair={"input":grid,"output":grid}
            upload("single",{"train":[pair],"test":[pair]})
            page.wait_for_selector("details.testOutput")
            wait()
            assert page.locator(".pixels button").count()==3600
            print("PASS ARC-AGI · 4 × 30 × 30",page.evaluate("[session.stats,session.read]"),flush=True)
        # set_content uses an opaque origin. Saving a file must still work
        # when this browser refuses access to persistent storage.
        if page.is_visible("#dialog"):
            page.click("#cancel")
        page.click("#studioOpen")
        page.click("#stAst")
        page.click("#stMy")
        page.click("#stCreate")
        page.click("#stSave")
        assert page.is_visible("#stSaved.changed") and "JSON" in page.inner_text("#stMessage")
        with page.expect_download() as fallback:
            page.click("#stExport")
        assert json.loads(fallback.value.path().read_bytes())["version"] == 1
        assert not errors,errors

        # Give the offline bundle a stable test origin so localStorage survives
        # a real reload. All requests are fulfilled from the local HTML.
        page.route("https://lab.test/**", lambda route: route.fulfill(
            path=root/"doc"/f"OpActivator.{lang}.html", content_type="text/html"))
        page.goto("https://lab.test/")
        wait()
        page.click("#studioOpen")
        page.click("#stMy")
        page.click("#stCreate")
        title = 'Two facts <X> · Árvíz'
        page.fill("#stTitle", title)
        page.fill("#stNote", "Which values match Y?")
        page.fill('[data-literal="r.1"]', "Y")
        page.click("#stAddFact")
        page.fill('[data-literal="r.1"]', "7")
        page.click("#stMoveFact")
        assert page.input_value("#stPart") == "1"
        page.click("#stCopyFact")
        page.fill('[data-literal="r.1"]', "8")
        page.once("dialog", lambda dialog: dialog.accept())
        page.click("#stRemoveFact")
        assert page.locator("#stPart option").count() == 3
        page.click("#stSave")
        assert page.locator("#stSaved.changed").count() == 0
        # Update the same record, then export it as a portable example.
        page.fill('[data-literal="r.1"]', "9")
        page.click("#stSave")
        with page.expect_download() as exported:
            page.click("#stExport")
        file = exported.value.path().read_bytes()
        doc = json.loads(file)
        assert doc["title"] == title and doc["query"]["args"][1]["value"] == "Y"
        assert [f["args"][1]["value"] for f in doc["facts"]] == [7, 9]
        page.reload()
        wait()
        page.click("#studioOpen")
        page.click("#stMy")
        assert page.locator(".stBook").count() == 1
        page.click(".stBook button:first-child")
        assert page.input_value("#stTitle") == title
        assert page.input_value("#stNote") == doc["note"]
        page.click("#stTry")
        wait()
        operation("Match")
        assert title in page.inner_text("#tfGuide") and page.is_disabled("#tfRegister")
        assert page.locator(".tfFacts button").count() == 2
        assert all(y in page.inner_text("#tfSolutions") for y in ("Y = 7", "Y = 9"))
        page.click("#tfEdit")
        page.fill('[data-literal="r.1"]', "Z")
        page.click("#stMy")

        def upload_lesson(content):
            page.locator("#stFile").set_input_files({
                "name": "example.lesson.json", "mimeType": "application/json", "buffer": content})

        invalid = dict(doc, facts=[doc["facts"][0], {"kind":"Reference", "value":1, "args":[]}])
        upload_lesson(json.dumps(invalid).encode())
        page.wait_for_selector("#stLibraryError:not(:empty)")
        assert page.input_value('[data-literal="r.1"]') == "Z"
        upload_lesson(file)
        page.wait_for_selector("#stLibrary", state="hidden")
        assert page.input_value('[data-literal="r.1"]') == "Y"
        page.set_viewport_size({"width": 390, "height": 844})
        assert page.evaluate("$('studio').scrollWidth <= $('studio').clientWidth")
        page.select_option("#stPart", "1")
        assert page.input_value('[data-literal="r.1"]') == "7"
        page.fill('[data-literal="r.1"]', "6")
        page.click("#stSave")
        page.click("#stTry")
        wait()
        operation("Match")
        assert all(y in page.inner_text("#tfSolutions") for y in ("Y = 6", "Y = 9"))
        assert "Y = 7" not in page.inner_text("#tfSolutions")
        page.click("#tfEdit")
        page.click("#stMy")
        assert page.locator(".stBook .icon").count() == 2
        page.locator(".stBook button:first-child").filter(has_text="green = Z").click()
        assert page.input_value('[data-literal="r.1"]') == "Z"
        page.click("#stMy")
        page.once("dialog", lambda dialog: dialog.accept())
        page.locator(".stBook .icon").first.click()
        assert page.locator(".stBook .icon").count() == 1
        page.click("#stCloseLibrary")
        page.select_option("#stLesson", "15")
        wait()
        page.click("#stMy")
        page.click("#stClone")
        page.fill("#stTitle", "Nested")
        assert "for i in B" in page.inner_text("#stExpr")
        page.click("#stSave")
        page.reload()
        wait()
        page.click("#studioOpen")
        page.click("#stMy")
        page.locator(".stBook button:first-child").filter(has_text="Nested").click()
        page.click("#stTry")
        wait()
        operation("Match")
        assert "X = 5" in page.inner_text("#tfSolutions")
        print(lang, "PASS create, save, reload, copy and import personal AST lessons, facts, isolation and Match", flush=True)
        assert not errors,errors
        page.close()
    browser.close()
