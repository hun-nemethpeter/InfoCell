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

[Back to Get](./index.md)
