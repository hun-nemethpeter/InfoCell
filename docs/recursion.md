# Recursion step by step

Why does the factorial of 5 require six frames? Click **Frame step** five times. Open the **Stack graph** and find the inputs from 5 down to 0.

<CellLab example="RecursiveCall" />

## The base case

The value of `factorial(0)` is 1. Each returning call multiplies the result by its own input. Use the double triangle to finish the calculation, then try `n = 3`.

| Input | Peak depth | Result |
| ---: | ---: | ---: |
| 0 | 1 | 1 |
| 3 | 4 | 6 |
| 5 | 6 | 120 |

Use **17 tests** to compare the expected and actual results of the compiled C++ test function.

[Back to Get](./index.md)
