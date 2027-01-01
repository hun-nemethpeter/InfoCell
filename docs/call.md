# Calling a function with `Call`

The `twice` function adds its input to itself. Click **Frame step**, then open the **Stack graph**. The new frame holds the input 7.

<CellLab example="Call" />

## Finding the input

Follow `Function.stack → ListNode.value → StackFrame.input`. The stack belongs to the program graph. You can inspect the same cells in the **Cell browser**.

The double triangle runs to completion. The result of the call is 14. On return, the caller's frame becomes the top of the stack again.

Next → [Recursion and factorial](./recursion.md)
