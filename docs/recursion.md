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

[Back to Get](./index.md)
