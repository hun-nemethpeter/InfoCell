# How does `Get` read a value?

In InfoCell, the key and the target of an edge are both cells. In this example the **amount** key on **object1** points to the number **1**. Watch which edge appears when `get1` reads that number.

<CellLab example="Get" />

## Five steps to a value

1. Click **Step**. The `Get` cell passes control to `objRef`, the target of its `cell` edge.
2. The passive `ConstVar` returns control to `Get`.
3. The next step activates the target of the `key` edge.
4. The passive `keyRef` returns control. Its own `value` already points to the key.
5. The new `get1.value` edge points to the same number cell as `object1.amount`.

Open both targets in the **Cell browser** and compare their IDs. Use the circular arrow to reset the example.

Next → [Function calls and the stack](./call.md)
