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

## Find the value of X

Open **ToolFinder → 16 guided examples** and choose example 2. Run **Match**, then select **X = 5** or **X = 7**. The graph shows the selected solution and the fact behind it. In example 5 two facts must agree on one value. [Follow the binding cells](./recursion.md#inspect-a-matchresult).

[Edit all 16 examples in the AST view](./recursion.md#edit-lessons) and test your own queries and facts. [Save and load your own lessons](./recursion.md#my-lessons).

## Edit a Get expression

Open **AST / OP** above the graph. The initial tree represents `pixel.green = 5`. Change the number, then click **compileAsPrompt**. The OP tab shows the compiled `op::Equal`. Its `lhs` input leads to `op::Get`. Select **ToolFinder** to use this expression as input.

### Step through Index::remove

1. In **AST → Examples**, choose **Index::remove(key: Cell)**. Edit the signature or the three statements in the block. The current standard library calls the operations from `SampleASTs.svg` `hasMember` and `removeMember`. The receiver is `self.__type__`.
2. Click **compile**. The **OP** tab shows the compiled function. Select a statement above the graph to jump to its cell. Expand a folded `Get` to follow the path through the stack frame. Click a colored header to search for another operation by name.
3. Choose a test key and whether it exists. Click **To program** to open the original function in the same World. The **Live OP** bar shows the ID of the compiled body. Click **Step**, **Frame step** or **Run to end**. An existing key disappears from both the index and its type. A missing key triggers the early return. The `other → 7` entry remains in both cases.
4. **Reset activation** (R) restores the state before the last run, even during a nested call. After finishing or resetting, click **Back to program** to return to the editor. Your custom ToolFinders and their registrations remain available.

The graph structure is read-only in the live view. Executing an OP can change shared data. For an editable copy, choose **Copy… → Append**. This starts a new World and clears your custom ToolFinders.

Use **Pin cell** in the cell browser, ToolFinder or ARC view to inspect a live cell on the main graph. Click a key or target in Properties to follow an edge. Pins last for the current World. They are read-only and stay out of saved programs.

Next → [Function calls and the stack](./call.md)
