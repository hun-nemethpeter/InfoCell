# Working on InfoCell

InfoCell means **Information Cell**. This C++20 project represents data, programs and execution state in the same graph. A user should be able to inspect a suspended call through ordinary cell edges. Keep that property when changing the interpreter or its tools.

## Before editing

- Check `git status --short --branch` and the current revision. Preserve local changes. If asked to start from GitHub, verify `hun-nemethpeter/InfoCell` and the requested ref before applying any earlier patch.
- Read `ReadMe.md` for the theory. Verify current behavior against the code and tests. Follow the surrounding style and `.clang-format` without reformatting unrelated files.
- Use English for code, comments and test names. Keep the English and Hungarian versions of user-facing web changes in sync.

## Cells and reflection

- Start in `src/cells/Cells.h` and `Cells.cc`. An `Object` maps a key cell to a target cell. Both are `CellI*` references. Use address identity within a live `World` when testing whether two references point to the same cell. A label is optional and may be ambiguous.
- The exact key `__type__` points to the type cell. Use the existing identifiers in `w.id` and types in `w.std`. Check `IDs.*`, `StdLib.*` and `World.*` when adding keys, types or members.
- Read the type edge, iterate `membersList()`, take each entry's `id.key`, then check `has(key)` before reading the target. A declared slot can be absent on an instance. Fix discrepancies in the type metadata or cell implementation. Do not add a parallel edge enumeration API to `CellI`.
- `Index` updates its schema dynamically. `List`, `Map` and the ARC classes in `src/arc/hybridcells/` expose graph structure backed by C++ storage. Traversal must work through the same interface for all of them. A raw pointer in a slot does not imply ownership.

## Activation and calls

`CellI::operator()()` is the activation entry point. `Object::operator()()` delegates to `OpActivator`. Keep one interpreter transition in `step()` and let `activate()` repeat it until `finished()`. Verify that both execution modes produce the same result and step count.

Activating a passive cell is a valid no-op. A `ConstVar` already has a `value` edge. After activating its operands, `op::Get` sets its own `value` to the existing target of `cell.value[key.value]`. When adding an instruction, check its construction in `Op.*`, schema in `StdLib.*`, dispatch in `OpActivator::step()` and any state that recursion must save and restore.

- In `src/cells/OpActivator.cc`, `activateOpCall()` resolves the method and calls `pushStackFrame()`. `activateOpFunction()` calls `popStackFrame()` on return. The call's `stackPop` state transfers the result.
- Follow `function.stack → ListNode.value → StackFrame`. The frame holds the method, inputs, optional locals and saved instruction states in `ops`. Keep recursive state in cells. Avoid a hidden C++ stack, a `previousStack` edge or an extra `std::Activation` cell.
- Restore the immediate caller in O(1) with respect to call depth. In `Object::releaseStackNode()`, erase the callee's `stack` edge **before** restoring the caller's edge through the previous node. Unlink the caller's `next` before freeing the node. In direct recursion both functions are the same object.
- For `A₁ → B → A₂`, returning from `A₂` leaves `B.stack` valid and `A.stack` absent. Returning from `B` restores the original `A₁` node. See `CellTest.IndirectRecursiveCall` in `src/cells/tests/CellTest.cc` for the intermediate assertions.
- Keep `Object::getMethod()` a lookup. `invokeMethod()` owns its temporary root and releases it on success and exceptions while preserving the result on the method. `runAsCall()` can borrow its parent's stack. Pair a manually created `createSelfStack()` with `Object::clearStack()`. Free frame-owned locals and dynamic input metadata while preserving borrowed arguments and shared types.

## ToolFinder and loops

Trace descriptions from `src/cells/Ast.*` through `Compiler.*` to `ToolFinder.cc`. `ToolFinder::add()` registers tools and indexes their consequences and self-builders. `findToolsByDescription()` calls `findBuildersForDescription()` and builds matching tools. Keep registration, serialization and lookup consistent for each description kind.

For a prompt such as `for X = [1, 2, 3, 4] in set1`, the ordered defaults preload values for the loop variable on that container. A prompt header can omit the body. Follow `Ast::For::values()`, `compileAsPrompt()`, `addPrompt()`, the list overload of `addKeyWithParamValue()` and `initForLoopDefaultValues()`.

For `findConversionToolsByContainer2()`, inspect `SetPairsHelper` in `src/cells/tests/ToolFinderTest.cc`. It also emits per-item `contains` prompts. Both set-to-set conversion tests are disabled. Verify synthesis separately from header serialization when changing this path.

## Native build and tests

Run commands from the repository root. The native build uses CMake 3.27+, Ninja and Conan 2 with `CMakeConfigDeps`. Run `conan profile detect` if no default profile exists. Match the Conan build type and output directory to the CMake preset. On Windows use an x64 Visual Studio developer shell and substitute `WinDebug` for `LinuxDebug` in the configure command.

The presets expect sibling ARC directories. If you use the bundled datasets, append the four `-D` options below to the configure command. Use absolute paths with forward slashes and keep the trailing slash because the code appends filenames directly. For example, use `"-DINFOCELL_ARC_PRIZE_PATH=$PWD/data/arc-prize-2024/"` in Bash. CMake generates `Config.h` from `src/config/Config.in.h`.

| CMake variable | Directory relative to the repository |
| --- | --- |
| `INFOCELL_ARC1_DATA_PATH` | `data/arc-agi-1/` |
| `INFOCELL_ARC2_DATA_PATH` | `data/arc-agi-2/` |
| `INFOCELL_ARC_TRAINING_PATH` | `data/arc-agi-1/training/` |
| `INFOCELL_ARC_PRIZE_PATH` | `data/arc-prize-2024/` |

```sh
conan install . --settings=build_type=Debug --build=missing -of conan/Debug
cmake --preset LinuxDebug
cmake --build build/Debug --target cellstest ToolFinderTest arctest
ctest --test-dir build/Debug --output-on-failure -R "^(CellsTest|ToolFinder)$"
```

Use the smallest relevant GoogleTest filter first. On Windows append `.exe` to executable names.

```sh
build/Debug/src/cells/tests/cellstest --gtest_filter="CellTest.BasicControlOpTest:CellTest.*RecursiveCall:CellTest.*Stack*"
build/Debug/src/cells/tests/ToolFinderTest --gtest_filter="ToolFinderTest.Serialize_ForLoopHeaderWithDefaultValues"
```

- For lifetime changes, repeat calls after warm-up and compare `CellI::s_constructed - CellI::s_destructed` before and after. Check exception paths and use sanitizers when available.
- For ARC changes, run `ctest --test-dir build/Debug --output-on-failure -R "^arctest$"`. This includes the expensive `EdgeDetectorTest.EdgeTestWithAllArcTask`. Report any filters, skipped tests or missing datasets. Preserve the licenses under `data/` separately from the project's MIT license.

## WebAssembly lab and GitHub Pages

- The original C++ engine runs through Emscripten and Embind in a dedicated Web Worker. Follow `src/wasm/Engine.cc`, `Program.h`, `Snapshot.h`, `web/worker.js` and `web/bridge.js`. Keep instruction semantics in C++. The stack view reads the same graph as the cell browser.
- With `INFOCELL_GRAPH`, `CellRegistry` tracks every live cell, including detached and orphaned cells. Runtime IDs are scoped to one `World`. Zero means absent. Address reuse must produce a new ID. Keep editor JSON IDs separate from runtime IDs and addresses.
- Read the full graph on refresh. Lazy cells can materialize during a read. After stabilization two reads without a step must agree, with no dangling edges or read errors. The experimental `ActivationPointer` internals are excluded. Register type-specific views with `registerView` in `web/views.js`.
- Preserve single ARC tasks, challenge bundles and separate solutions. Match solutions by task ID and test index. See `web/arc.js` and `infocell::arc::TaskSet` in `src/arc/Task.*`.

The standalone web build uses `web/CMakeLists.txt` independently of Conan. Activate the emsdk environment and check `emcc --version` when reproducing build issues. Use `py -3` in place of `python3` on Windows if needed.

```sh
emcmake cmake -S web -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG"
cmake --build build-wasm -j 2
python3 web/build.py build-wasm
node web/test.cjs build-wasm
python3 web/browser_test.py
```

The browser test needs Playwright and Chromium. Check both languages, offline startup, language switching, stepping, recursive calls and graph stability. The packager extracts `activateOp*` functions for the source pane. Check highlighting in `web/editor.js` after interpreter refactors.

Edit the sources in `web/` and `src/`. Regenerate both tracked `doc/OpActivator.en.html` and `doc/OpActivator.hu.html` when shipping lab changes. The Pages workflow in `.github/workflows/infocell-pages.yml` copies these files via `docs/sync-lab.mjs` during the VitePress build. It does not compile WebAssembly.

Edit English Markdown in `docs/` and Hungarian Markdown in `docs/hu/`. Keep English at `/InfoCell/` and Hungarian at `/InfoCell/hu/`. Use VitePress `withBase()` for lab URLs. From the repository root, run `npm --prefix docs ci` and `npm --prefix docs run build` to verify the site. Leave generated `docs/public/lab/` and `docs/.vitepress/dist/` out of source changes.
