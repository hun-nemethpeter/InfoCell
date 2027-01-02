# Recursion step by step

Why does the factorial of 5 require six frames? Click **Frame step** five times. Open the **Stack graph** and find the inputs from 5 down to 0.

<CellLab example="RecursiveCall" />

## What does a suspended call keep?

After the first **Frame step**, open the top frame in **Stack**. The frame for `factorial(4)` shows the edges needed to resume `factorial(5)` under **Suspended call**. Find the `Get` cell that supplies the left operand of the multiplication. Its saved `value` points to 5.

Each `op::SavedState` cell in `StackFrame.ops` describes one edge. The `target` is the cell to update, `key` identifies the edge, and `value` holds its previous destination. **Absent edge** means the interpreter removes that key on return. Click the ID at the end of a row to inspect the saved cell in the cell browser.

## The base case

The value of `factorial(0)` is 1. Each returning call multiplies the result by its own input. Use the double triangle to finish the calculation, then try `n = 3`.

| Input | Peak depth | Result |
| ---: | ---: | ---: |
| 0 | 1 | 1 |
| 3 | 4 | 6 |
| 5 | 6 | 120 |

Use **17 tests** to compare the expected and actual results of the compiled C++ test function.

## Reusing a local name in one call

This C++ example uses `AstHelper` to build a function body. The function returns **1**. The inner block changes the second `a` from 2 to 3. Each loop iteration assigns the current item to a third `a`.

```cpp
fn.instructions(
    let_("a", _(_1_)),
    block(
        let_("a", _(_2_)),
        var_("a") = _(_3_)),
    for_("a").in(_(items))(block(
        var_("last") = *var_("a"))),
    return_(*var_("a")));
```

Use `let_` to declare a variable in the current block. Its initializer can still refer to the outer variable. Declaring the same name twice in one block is an error. Without an initializer, `let_("a")` clears the previous value on each entry. A `var_` reference uses the nearest visible variable. For compatibility with existing programs, an unknown name creates a function local, as with `last` above.

In the resolved AST, follow a block's `localScope` edge to a `std::LocalScope` cell. Its `symbols` map holds a `std::LocalSymbol` cell for each name and its `parent` edge leads to the enclosing scope. Each `ast::Var.symbol` points directly to its symbol. That same cell keys both `Function.localVars` and `StackFrame.localVars`. Recursive calls share the symbol and keep a separate `op::Var` value cell in each frame.

## Local variables in a prompt

Each call to `compileAsPrompt` creates a fresh scope. The entries in one `ast::Description` prompt list share that scope. Here the argument to `contains` inherits the type of `x` from the loop header.

```cpp
auto& loop = compiler.compileAsPrompt(
    ast.for_(ast.var_("x", std.Number)).in(ast._(set1))(
        ast.equal(ast.call(ast._(set2), "contains")(id.value, ast.var_("x")),
                  ast.true_())));

auto& item = loop[id.variable];
auto& argument = loop[id.statement][id.lhs][id.parameters][id.value];
assert(&item[id.symbol] == &argument[id.symbol]);
```

Both `op::Var` cells point to the same `std::LocalSymbol`. Each has its own `state` and `ast` edges. The compiler resolves the container and defaults in the enclosing scope. The loop variable is visible in the body, where a nested loop can shadow it. An `unknown_` remains a separate unknown. Prompt compilation leaves the loop unevaluated and keeps each `let_` initializer as an expression.

### Loop variable values during matching

ToolFinder checks the loop above against the values in a registered header. Both sets can be empty in this example. The matcher reads facts from the `knowledge` index.

```cpp
ToolFinder finder(w);
auto& values = w.list(ast._(w._3_), ast._(w._1_));
auto& header = compiler.compileAsPrompt(ast.for_("item", values).in(ast._(set1)));
finder.addPrompt(header);
auto addFact = [&](CellI& value) {
    auto& fact = ast.equal(ast.call(ast._(set2), "contains")(id.value, ast._(value)),
                           ast.true_());
    finder.addPrompt(compiler.compileAsPrompt(fact));
};
auto kind = ToolFinder::DescriptionKind::knowledge;
addFact(w._3_);
assert(finder.matchEntries(loop, kind)->empty());
addFact(w._1_);
auto result = finder.matchEntries(loop, kind);
assert(result->size() == 1);
assert(&(*result)[id.first][id.value][id.effect] == &header);
```

The `[3, 1]` header matches only if the body matches for both 3 and 1. A separately registered `[3]` header already matches with the first fact alone. An empty list satisfies the condition automatically. A missing header yields no match.

All alternatives within an iteration share a `std::MatchFrame` cell. Its `localScope` edge points to the loop scope. Its `localVars` index maps the symbol of `x` to the registered data cell. The frame is released at the end of the iteration. The result list retains the original `ToolEntry` for the header.

### Blocks and shadowing during Match

Continuing the example, the outer loop visits `[3, 1]`. The inner loop binds its own `x` to 2. In the last condition of the block, `x` refers to the outer variable again.

```cpp
auto& two = w.list(ast._(w._2_));
finder.addPrompt(compiler.compileAsPrompt(ast.for_("item", two).in(ast._(set2))));
auto contains = [&](CellI& value) -> Ast::Base& {
    return ast.equal(ast.call(ast._(set2), "contains")(id.value, value), ast.true_());
};
auto& x = ast.var_("x");
auto& inner = ast.for_(x).in(ast._(set2))(contains(x));
auto& nested = compiler.compileAsPrompt(
    ast.for_(x).in(ast._(set1))(ast.block(inner, contains(x))));

assert(finder.matchEntries(nested, kind)->empty());
addFact(w._2_);
auto nestedResult = finder.matchEntries(nested, kind);
assert(nestedResult->size() == 1);
assert(&(*nestedResult)[id.first][id.value][id.effect] == &header);
```

Every condition in the block must hold for each outer value. One fully matching registered header suffices for the inner loop. The matcher resolves the inner container and explicit header values in the enclosing frame. The body uses the new frame. Its `parent` edge keeps the outer bindings accessible.

For a standalone block or prompt list, `matchEntries` returns the distinct matching `ToolEntry` cells in statement order once every condition holds. The first failed condition makes the block result empty. A `let_` initializer can be a constant or an already bound variable. Matching does not run computations to produce an initial value.

### Sharing an unknown across conditions

This query looks for an `X` that belongs to both sets according to the registered facts. The second set already has facts for 1, 2 and 3. Initially the first set has only 4, so there is no common value. Adding 2 returns the two facts about 2.

```cpp
Object unknown(w, std.Number, "X");
auto inFirst = [&](CellI& value) -> Ast::Base& {
    return ast.equal(ast.call(ast._(set1), "contains")(id.value, value), ast.true_());
};
auto& common = compiler.compileAsPrompt(ast.block(
    inFirst(ast.unknown_(unknown)), contains(ast.unknown_(unknown))));
finder.addPrompt(compiler.compileAsPrompt(inFirst(ast._(w._4_))));
assert(finder.matchEntries(common, kind)->empty());

auto& shared = compiler.compileAsPrompt(inFirst(ast._(w._2_)));
finder.addPrompt(shared);
auto both = finder.matchEntries(common, kind);
assert(both->size() == 2);
assert(&(*both)[id.first][id.value][id.effect] == &shared);
```

Both calls to `unknown_(unknown)` refer to the same unknown because their `op::UnknownVar.value` edges point to the same cell. Different cells with identical labels can bind independently.

Within a search branch, a binding applies to the whole query, including every iteration of a `for` loop. The loop variable can change on each iteration. A registered wildcard alone leaves an unknown unbound. A `let_` initializer or a loop header can read a previously bound value. Search state expires at the end of the match and the prompt stays unchanged.

## Inspect a MatchResult

How can two matching facts give just one solution? Both facts in the previous example support the same assignment, `X = 2`. Call `match` to obtain both lists in a single search.

```cpp
auto match = finder.match(common);
assert(match.entries->size() == 2);
assert(match.results->size() == 1);

auto& solution = (*match.results)[id.first][id.value];
assert(&solution.__type__() == &std.MatchResult);
assert(&solution[id.input] == &common);
auto& binding = solution[id.bindings][id.first][id.value];
assert(&binding[id.key] == &unknown);
assert(&binding[id.value] == &w._2_);
assert(&solution[id.entries][id.first][id.value][id.effect] == &shared);
```

Each `std::MatchResult` has three outgoing data edges.

| Edge | Target | What to check |
| --- | --- | --- |
| `input` | `Cell` | The original query, including the whole block or loop. |
| `bindings` | `List<KVPair>` | Each `key` is the cell referenced by `UnknownVar.value`. The corresponding `value` is the actual cell from the match. |
| `entries` | `List<ToolEntry>` | Follow `effect` to the supporting facts. A loop contributes its matching headers. |

In Knowledge, complete matches with identical bindings share a result. An exact match or a wildcard may leave the binding list empty. A failed search returns an empty result list. Locals stay inside the matcher. Searching Solvers finds a solver without running it.

Use `matchResults(query)` for the solution list alone or `matchEntries(query, kind)` for the flat entry list. The result list owns the result cells, binding pairs and list links. Keep the query, referenced cells and finder alive while reading them.

### Try it in the lab

1. Open **ToolFinder → 16 guided examples**. Select **9. Chain of three unknowns** and predict which rows of A and B have a common Y. Run **Match**.
2. Select **X = 1 · Y = 5 · Z = 3**. Click the `KVPair` for Y. Follow its `value` edge to 5. Switch to **Logical view** to see the two supporting paths.
3. Choose **All** and compare the other solution. Why is `B[8] = 9` missing from both? Use **Before** and **After** to examine the query and the results.
4. Compare examples 5, 6 and 16. In the last example the two keys have the same label. Inspect their distinct cell IDs.

Each example loads a separate read-only finder in the current World. Use **Instance** to return to your own data. The next Serialize, Register or Match operation replaces the previous output cells, including any pins to those results.

### Edit a lesson in the AST view {#edit-lessons}

Open **AST / OP → AST → 16 guided examples**. You can also click **AST / OP** beside a ToolFinder input. Use **Edit** to select the query or any fact. Click a variable, table or literal in the expression above the graph to reach its cell.

- **compileAsPrompt** compiles the selected part. Select its result ID to inspect the compiled cells. The local variables and loops in these exercises are prompt constructs.
- **Query in ToolFinder** compiles the query and opens it in Knowledge. Click **Match**. A change to the query alone uses the original facts. If you edit a fact, the editor registers the complete set of edited facts in a separate ToolFinder in this World.
- A dot marks a changed part. **Restore** resets that part. Each part keeps its own undo history until you rebuild the World.

| Example | Edit | Expected result |
| --- | --- | --- |
| 12 | Change the last condition from `A[i] = 7` to `A[i] = 8`. | `X = 3`. Rename the variable declared by `let` and follow its use in A. |
| 13 | In the first fact remove the second value from `[1, 2]`. | `X = 3` and `X = 5` both match. The original still gives only 5. |
| 14 | In the query add **Defaults** with two **Value** cells, 1 and 2. | Only the full header matches. An explicit `[]` selects an empty header. Remove the entire list to search all headers again. |
| 15 | Rename the inner loop variable to `j`. | The inner condition becomes `B[j] = X`. The outer one remains `A[i] = X`. |
| 16 | Change the second X from slot ₂ to ₁. | One shared unknown would have to equal both 5 and 7. There is no solution. |

To make a new prompt, use the cell type menu. **let · VarDecl** declares a local, **Var** reads one, and **for · For** creates a loop. A header can have an ordered list of values and no body. A loop with a body can omit the list. Use **Table** to select A or B by cell identity.

### Save and load your own lesson {#my-lessons}

1. Choose **AST / OP → AST → My lessons → New lesson**. Give the lesson a title. Use the field next to it to describe the task.
2. Start with the query `pixel.green = X` and the fact `pixel.green = 5`. Use **+ Fact** to add another fact and change its value to 7. Use **Edit** to switch between the query and the facts. You can duplicate a fact, move it up or remove it.
3. Click **Save**. Reload the page and open the title under **My lessons → Saved lessons**. Choose **Query in ToolFinder → Match** to see two separate bindings, `X = 5` and `X = 7`. Click a fact under **Knowledge** to inspect its cells.
4. Try **My lessons → Make a copy** on guided example 15. The copy keeps the nested loop and both headers. Rename the inner loop variable and save your version.

**Where is the lesson stored?** Save writes the title, task, query AST and ordered list of 1–16 facts to this browser’s local storage. Saving again updates the same lesson. Unsaved drafts last until the World is rebuilt. Edit your facts in AST view. The search uses a separate ToolFinder in the same World.

**Transfer to another device.** Click **JSON** to download the current lesson. Choose **My lessons → Load JSON** to open the file as a new draft. Click **Save** to keep it in local storage. The file preserves loop defaults and the numbers distinguishing same-name unknowns. Live cell IDs belong to one World, so the editor recompiles the expressions for the search after loading. JSON files also work when the browser blocks local storage.

[Back to Get](./index.md)
