2025-09-07
==========

Idea behind a blog format is to be able to write down ideas as fast as possible without orginizing it to prevent forgetting.

Current problem is how to do the description of infocells.

Set
---

In case of a SET(cell, key, value) the description can be that it make it possible to do a GET(cell, key) and the value of GET will be value.

So I can create an index struct 

let m_cell is an InfoCell input
let m_key is an InfoCell input
let m_value is an InfoCell input

SAME(lhs: GET(cell: m_cell, key: m_key), rhs: m_value)

Get
---

In case of GET(cell, key) the description can be that this().value will be the same as cell.key
let m_cell is an InfoCell input
let m_key is an InfoCell input
let m_value is an InfoCell output

GET(cell: m_cell,  key: m_key)
SAME(lhs: GET(cell: m_cell, key: m_key), rhs: m_value)

But what about EQUAL and SAME?

Request (or maybe expectations?)
-------

So a I want to write a request where only the end result specified. For example

let the color of the LED is green.

The LED is in kb.output.led. The green is in kb.colors.green.

So with ASTs I can write

SAME(GET(_(kb.output.led), _(kb.ids.color)), _(kb.colors.green))


2025-09-14
==========

Ok so I went to a direction of sorting out the for loop as I want see how can handle multiple values in a container.

The Rust way:

pub trait IntoIterator {
    type Item;
    type IntoIter: Iterator<Item = Self::Item>;

    // Required method
    fn into_iter(self) -> Self::IntoIter;
}

pub trait Iterator {
    type Item;
    ...
}

impl<T, A: Allocator> IntoIterator for LinkedList<T, A> {
    type Item = T;
    type IntoIter = Iter<T>;

    fn into_iter(self) -> Iter<T> {
        self.iter()
    }
}

impl<T, A: Allocator> LinkedList<T, A> {

    pub fn iter(&self) -> Iter<'_, T> {
        Iter { head: self.head, tail: self.tail, len: self.len, marker: PhantomData }
    }

}

pub struct Iter<T> {
    head: Node<T>,
    tail: Node<T>,
    len: usize
}

impl<'a, T> Iterator for Iter<'a, T> {
    type Item = &'a T;

    #[inline]
    fn next(&mut self) -> Option<&'a T> {
      ...
    }

}

My idea

    List<T> has trait Iterable

    so

	var list = List<int>(); // for a list instance
	var iteratorForList = cast<Iterable>(list).iterator(); // we can have an iterator


	trait Iterable {
        type Iterator : Iterator;

        fn iterator() -> Self::Iterator;
    }

    trait Iterator
    {
        type ValueType;

        bool isEmpty();
        void setFirstValue();
        Self::ValueType getCurrentValue();
        bool hasNextValue();
        void setNextValue();
    }

2025-09-14
==========

Ok, this should work. A trait doesn't contains member definitions.

struct Map {
    traits Container; // this will be registered when impl<T> Container for List<T>
}

2025-09-23
==========

Ok, the trait concept just do the trick. I can go back to sort out the InfoTool concept. So the ide here is that an InfoTool is a tool that knows it's own effect.
The effect is written down by description. So the problem how to do this descrition. If I have a description language I can write down the effect that I want to achive
and now I can find InfoTools that do these effects.

I playing with the idea to create a Storage trait. And also I need a description of the InfoCell somehow.

The InfoCell

- can store slots
- contains an address which is an opaque type


The Slot can contains

- a name which is an InfoCellAddress
- a value which is an InfoCellAddress

```
trait Storage {
    type Item;

    fn store(item: Self::Item)
       description {
          effect {
             after(self.contains(item) == true);
          }
       }

    fn remove(item: Self::Item)
       description {
          effect {
             after(self.contains(item) == false);
          }
       }

    fn isEmpty() -> bool
       description {
           // no state change so no effect block
           match (return) {
             case true:
              var item: Self::Item;
              self.contains(item) == false;
             case false:
              var item: Self::Item;
              self.contains(item) == true;
           }
       }

    fn contains(item: Self::Item) -> bool
       description {
           // no state change so no effect block
           if (return == true) {
              before(store(item));
           } else {
              before(remove(item)) or never(store(item));
           }
       }

    fn get() -> Self::Item {
    }
}

trait AssociativeStorage {
    type Key;
    type Value;

    fn store(key: Self::Key, value: Self::Value)
       description {
          effect {
             after(self.hasKey(key) == true);
             after(self.getValue(key) == value);
          }
       }

    fn remove(key: Self::Key)
       description {
          effect {
             after(self.hasKey(key) == false);
          }
       }

    fn isEmpty() -> bool
       description {
           // no state change so no effect block
           if (return == true) {
              var item: Self::Item; // so any item
              self.contains(item) == false;
           }
       }

    fn hasKey(key: Self::Key) -> bool
       description {
           // no state change so no effect block
           var value: Unknown;
           if (return == true) {
              before(store(key, value));
           } else {
              before(remove(key)) or never(store(key, value));
           }
       }

    fn getValue(key: Self::Key) -> Self::Value
       description {
          if (hasKey(key) == false) {
             #error
          }
          var value: Unknown;
          before(store(key, value));

          return == value;
       }
}

```

The trait Storage is implemented for Slot and InfoCell also.


2025-09-25
==========

1. still not fully satisfied with the descriptions. I am thinking on the microcode way, so creating a descriptor thing just
   to explcitliy stating the what cell and what slot changed from this to that. So this will be some kind of transition language.

1. Maybe I should use the "return" or "result" names instead of "value". There is name collision with SET. There we have cell, name (role, key), value.
   But that value is not a result value.

```
concept Storage {
    type Item;
    enum State { Empty, Store }; // when capacity is 1

    premise store(item: Self::Item) {
        self.contains(item) == true;
        self.get() == item;
        reason(self.store(item));
    }

    premise missing(item: Self::Item) {
        self.contains(item) == false;
        reason(self.remove(item) or never(self.store(item)));
    }

    premise empty() {
        any_var item;
        self.contains(item) == false;
        reason(self.remove(item) or never(self.store(item)));
    }

    fn store(item: Self::Item)
       description {
          consequence(premise_(store(item)));
       }

    fn remove(item: Self::Item)
       description {
          consequence(premise_(empty()) and premise_(missing(item)));
       }

    fn getState() -> State
       description {
           var item = return_();
           match item {
             State::Empty => premise_(empty());
             State::Store => premise_(store(item));
           }
       }

    fn contains(item: Self::Item) -> bool
       description {
           match return_() {
               true => premise_(store(item));
               false => premise_(missing(item));
           }
       }

    fn get() -> Self::Item {
       description {
           if (premise_(empty())) {
              #error
           }
           var item;
           premise_(store(item));
           return_() == item;
       }
    }
}
```


2025-09-27
==========

```
concept Storage {
    type Item;
    enum State { Empty, Store }; // when capacity is 1

    statement store(item: Self::Item) {
        self.contains(item) == true;
        self.get() == item;
        reason(self.store(item));
    }

    statement missing(item: Self::Item) {
        self.contains(item) == false;
        reason(self.remove(item) or never(self.store(item)));
    }

    statement empty() {
        any_var item;
        self.contains(item) == false;
        reason(self.remove(item) or never(self.store(item)));
    }

    fn store(item: Self::Item)
       description {
          consequence(statement_(store(item)));
       }

    fn remove(item: Self::Item)
       description {
          consequence(statement_(empty()) and statement_(missing(item)));
       }

    fn getState() -> State
       description {
           any_var item;
           match return_() {
             State::Empty => statement_(empty());
             State::Store => statement_(store(item));
           }
       }

    fn contains(item: Self::Item) -> bool
       description {
           match return_() {
               true => statement_(store(item));
               false => statement_(missing(item));
           }
       }

    fn get() -> Self::Item {
       description {
           if (statement_(empty())) {
              #error
           }
           var item;
           statement_(store(item));
           return_() == item;
       }
    }
}
```

```
concept AssociativeStorage {
    type Key;
    type Value;
    enum State { Empty = empty(), Store = !empty() };

    statement init() {
        statement(empty());
    }

    statement store(key: Key, value: Self::Value) {
        self.hasKey(key) == true;
        self.getValue(key) == value;
        reason(self.store(key, value)); // Maybe this can be generated?
    }

    statement missing(key: Key) {
        self.hasKey(key) == false;
        reason(self.remove(key) or never(self.store(key, unknown(value))));
    }

    statement empty() {
        any_var item;
        statement(missing(item));
        reason(self.remove(item) or never(self.store(item)));
    }

    fn store(key: Self::Key, value: Self::Value)
       description {
          consequence(statement_(store(key, value)));
       }

    fn remove(key: Self::Key)
       description {
          consequence(statement_(missing(key)));
       }

    fn getState() -> State
       description {
           map (return_()) {
             State::Empty when statement_(empty());
             State::Store when !statement_(empty());
           }

    fn hasKey(key: Self::Key) -> bool
       description {
           map (return_())
               true => {
                   var_var value: Self::Value; // so any value
                   statement_(store(key, value));
               };
               false => statement_(missing(key));
           }
       }

    fn getValue(key: Self::Key) -> Self::Value
       description {
           if (statement_(empty())) {
              #error
           }
           var value;
           statement_(store(key, value));
           return_() == value;
       }
}
```

```
concept Activatable : AssociativeStorage {
    type OriginalStruct;
    type ResultStruct;

    enum State { Original = !activated(), Activated = activated() };

    statement activated() {
        <self As AssociativeStorage>.statement_(hasKey("result"));
    }

    fn getState() -> State
    fn activate();
    fn getOriginal() -> OriginalStruct
    fn getResult() -> ResultStruct
}

concept ArcPixel : AssociativeStorage
{
}
```

2025-09-28
==========

```
concept Activatable : AssociativeStorage {
    type OriginalStruct;
    type ResultStruct;

    enum State { Original = !activated(), Activated = activated() };

    statement activated() {
        <self As AssociativeStorage>.statement_(hasKey("result"));
    }

    fn getState() -> State
    fn activate();
    fn getOriginal() -> OriginalStruct
    fn getResult() -> ResultStruct
}
```
```
impl Storage for ArcPixel
{
    type Item = arc::Color;

}
```
```
concept Storage {
    type Item;
    enum State { Empty, Store }; // when capacity is 1

    statement store(item: Self::Item) {
        self.contains(item) == true;
        self.get() == item;
    }

    statement missing(item: Self::Item) {
        self.contains(item) == false;
    }

    statement empty() {
        any_var item;
        self.contains(item) == false;
    }

    fn store(item: Self::Item)
       description {
          consequence(statement_(store(item)));
       }

    fn remove(item: Self::Item)
       description {
          consequence(statement_(empty()) and statement_(missing(item)));
       }

    fn getState() -> State
       description {
           any_var item;
           match return_() {
             State::Empty => statement_(empty());
             State::Store => statement_(store(item));
           }
       }

    fn contains(item: Self::Item) -> bool
       description {
           match return_() {
               true => statement_(store(item));
               false => statement_(missing(item));
           }
       }

    fn get() -> Self::Item {
       description {
           if (statement_(empty())) {
              #error
           }
           var item;
           statement_(store(item));
           return_() == item;
       }
    }
}
```
```
concept Number : Storage {
    statement larger(lhs: Number, rhs: Number) {
        self.subtract(lhs) == rhs;
    }

    statement smaller(lhs: Number, rhs: Number) {
        self.add(lhs) == rhs;
    }

    fn add(number: Number) -> Number
       description {
          consequence(statement_(larger(number, Storage::get())));
       }

    fn subtract(number: Number) -> Number
       description {
          consequence(statement_(smaller(number, Storage::get())));
       }
}
```

2025-09-28
==========

```
concept Storage {
    type Item;
    enum State { Empty, Store }; // when capacity is 1

    statement store(item: Self::Item) {
        self.contains(item) == true;
        self.get() == item;
        self.getState() == State::Store;
    }

    statement missing(item: Self::Item) {
        self.contains(item) == false;
    }

    statement empty() {
        any_var item;
        self.contains(item) == false;
    }

    fn store(item: Self::Item)
       description {
          consequence(statement_(store(item)));
       }

    fn remove(item: Self::Item)
       description {
          consequence(statement_(empty()) and statement_(missing(item)));
       }

    fn getState() -> State
       description {
           any_var item;
           match return_() {
             State::Empty => statement_(empty());
             State::Store => statement_(store(item));
           }
       }

    fn contains(item: Self::Item) -> bool
       description {
           match return_() {
               true => statement_(store(item));
               false => statement_(missing(item));
           }
       }

    fn get() -> Self::Item {
       description {
           if (statement_(empty())) {
              #error
           } else {
              var item;
              reason(statement_(store(item)));
              consequence(return_().statement_(store(item)));
           }
       }
    }
}
```

2025-10-02
==========

https://abuseofnotation.github.io/category-theory-illustrated/01_set/

The empty set has some special properties, for example, it is a subset of every other set. Mathematically speaking,
 (∀A → ∅ ⊆ A  (∀means “for all”)


2025-10-06
==========

```
 // capacity is 1
 // storage for a slot.name or slot.value where always has a value
concept Storage {
    type Item;

    statement store(item: Self::Item) {
        self.get() == item;
    }

    fn store(item: Self::Item)
       description {
          consequence(statement_(store(item)));
       }

    fn get() -> Self::Item {
       description {
          var item;
          reason(statement_(store(item)));
          consequence(return_().statement_(store(item)));
       }
    }
}
```

```
concept UnlimitedStorage {
    type Item;
    enum State { Empty, Store };

    statement store(item: Self::Item) {
        self.contains(item) == true;
        self.get() == item;
        self.getState() == State::Full;
    }

    statement missing(item: Self::Item) {
        self.contains(item) == false;
    }

    statement empty() {
        any_var item;
        self.contains(item) == false;
        self.getState() == State::Empty;
    }

    fn store(item: Self::Item)
       description {
          consequence(statement_(store(item)));
       }

    fn remove(item: Self::Item)
       description {
          consequence(statement_(empty()) and statement_(missing(item)));
       }

    fn getState() -> State
       description {
           var result = statement_(empty()) ? State::Empty : State::Full;
           consequence(return_().statement_(store(result)));
       }

    fn contains(item: Self::Item) -> bool
       description {
           var result = statement_(store(item)) ? true : false;
           consequence(return_().statement_(store(result)));
       }

    fn get() -> Self::Item {
       description {
           if (statement_(empty())) {
              consequence(error());
           } else {
              var item;
              reason(statement_(store(item)));
              consequence(return_().statement_(store(item)));
           }
       }
    }
}
```




2025-10-07
==========

- I just rejected the "microcode idea" from 2025-09-25
- I use the "result" name instead of "value". There is name collision with SET. There we have cell, name (role, key), value.
   But that value is not a result value.
- I don't know how to express that the "concept InfoCell" is just exist for every infocell.

```
concept InfoCell {
    type Key: InfoCell;
    type Value: InfoCell;

    statement store(key: Key, value: Self::Value) {
        self.has(key) == true;
        self.get(key) == value;
    }

    statement exist(key: Key) {
        self.has(key) == true;
    }

    statement missing(key: Key) {
        self.has(key) == false;
    }

    fn set(key: Self::Key, value: Self::Value)
       description {
          consequence(self().statement_(store(key, value)));
       }

    fn has(key: Self::Key) -> bool
       description {
           consequence(return_().statement_(store("result", statement_(exist(key)))));
       }

    fn get(key: Self::Key) -> Self::Value
       description {
           if (statement_(empty())) {
              consequence(error());
           } else {
              var value;
              reason(self().statement_(store(key, value)));
              consequence(return_().statement_(store("result", value)));
           }
       }

    fn remove(key: Self::Key)
       description {
          consequence(self().statement_(missing(key)));
       }

}
```

```
statement MemberStruct()
{
    InfoCell::store("key", Slot("key", InfoCell));
    InfoCell::store("value", Slot("value", Struct));
}

statement ListNodeStruct()
{
    InfoCell::store("previous", Member("previous", ListItem));
    InfoCell::store("next", Member("next", ListItem));
    InfoCell::store("value", Member("value", InfoCell));
}

statement ListHeadStruct()
{
    InfoCell::store("first", Member("previous", ListItem));
    InfoCell::store("last", Member("next", ListItem));
    InfoCell::store("size", Member("size", Number));
}

concept List {
    type Value;
    type Node;

    statement empty() {
        InfoCell::has("first") == true;
    }

    statement connect(from: Infocell, name: Infocell, value: Self::Value) {
        <from As InfoCell>.has(name) == true;
        <from As InfoCell>.get(name).get(value) == value;
    }

    fn add(value: Self::Value) -> Node
       description {
          var lastNode = self().statement_(empty()) ? self() : last();
          consequence(self().statement_(connect(lastNode, "next", value)));
       }

    fn empty() -> bool
       description {
          consequence(return_().statement_(store("result", statement_(empty()))));
       }

    fn size() -> Number
       description {
          consequence(return_().statement_(store("result", statement_(count()))));
       }
}
```

```
concept Iterable {
    type Value;

    fn isEmpty() -> bool;

    fn setFirstValue();

    fn getCurrentValue() -> Value;

    fn hasNextValue() -> bool;

    fn setNextValue();
}
```

2025-10-31
==========

- Maybe I shouldn't reject the microcode idea yet
- I started focus on one cell -> more cells transition
- So during storage in one cell we can say we exchange place for a value
- For a multicell data-structure we still exchange place for a value where every value will have a uniwue place (a path)

```
concept InfoCell {
    type Place: InfoCell;
    type Value: InfoCell;

    statement store(place: Place, value: Self::Value) {
        self.has(place) == true;
        self.get(place) == value;
    }
    ...
```

```
concept List {
    type Value: InfoCell;

    statement add(value: Self::Value) {
        self.contains(value) == true;
    }
    ...
}
```
```
concept ListIterator {
    type Value: InfoCell;

    ...
}
```

2025-11-07
==========

- I started focus on single linked list methods
- in this case we have only an add() method and an iter
- somehow we have to take into account the time as we can call the add(method multiple times)

```

concept Iterator {
    type Value: InfoCell;

    ...
}

concept List<T> {
    type Value: InfoCell;
    type Iterator: Iterator<T>;

    statement contains(value: Self::Value) {
        ???
    }

    void add(value: Self::Value) {
    }

    fn getIterator() -> Self::Iterator
    ...
}
```

2025-11-08
==========

- I try describe the method calls with gherkin like DSL, the idea is that creating a repeated, but numbered scenarios and
  referencing the unknow values X from the add(X) scenario to the usage scenario.

```
Given
   list = List<T>
IndexedWhen(1)
   { X=unknown; list.add(X); }
And Repeated(N times)
   { X=unknown; list.add(X); }
Then
   iter = list.iter();
   iter.isEmpty() == false;
After
   iter.setFirstValue();
Then
   iter.getCurrentValue() == IndexedWhen(1).X;
And Repeated(N, i)
{
   iter.hasNextValue() == true;
   iter.getCurrentValue() == IndexedWhen(i).X;
After
   iter.setFirstValue();
}

Then
   iter.hasNextValue() == false;
```


2025-11-10
==========

- I dont have to index anything as I can just reference everything

```
addScenario()
.given(
   member("list", tt_("List", "valueType", tp_("valueType")))
.when(
   var_("item") = unknown(),
   list.add(X);
)
.when(N times)( // TODO
   var_("item") = unknown(),
   list.add(X);
)
.then(
   var_("iter") = list.iter(),
   var_("iter")("isEmpty")() == false
)
After
   iter.setFirstValue();
Then
   iter.getCurrentValue() == IndexedWhen(1).X;
And Repeated(N, i)
{
   iter.hasNextValue() == true;
   iter.getCurrentValue() == IndexedWhen(i).X;
After
   iter.setFirstValue();
}

Then
   iter.hasNextValue() == false;
```

- an other idea is to use control cells (if, do, while, ...) for struct description
- so a list can be

```
struct List<T>
{
    struct ListItem<T>
    {
        value -> T;
    };
    size -> Number; number of connected ListItems
    first -> ListItem<T>; the first element of connected ListItems
             ListItem<T>*(connection: next) // the '*' is regexp like zero or more kleenstar
             repeated(name: first, type: ListItem<T>, amount: zeroOrMore, connection: next)

    last -> ListItem<T>; the last element of connected ListItems
};
```

2025-11-11
==========

- The scenario way doesn't seems to work as it can not be composed but the structure description way seems promising.
- XML DTD kinda similar but now I can use the indicative mood like statements
- Maybe I should just define extension points where the structure can grow (where you can add connections to new cells
  that will be part of the structure)
- This way I can represent a binary tree as every node can be extended at two extension points where you can add extra two
  nodes for every node.
- Now the task, EXACTLY how can I express this thing
- I can use true statements for this and I can use get/has + controls do, while, if ...

2025-11-12
==========

- So I am thinking on where to store this data member information. So list.first is only exists if the add(x) method creates it.
  Why not just describe this member in the add(x) then? list.size is always exists so I can document it in the description of ListHead.
- An other point is, how and where to document the reason of this data structure. The short reason is that I want to make reachable
  N amount of unknown X cells from the ListHead node and modifying the unknown X cells are not allowed. So this is the original problem.
  And one solution to this problem is that the ListHead
    - represent an empty list if size is 0 and first is missing
    - represent a list with one element if size is 1 and the first element connects to a ListNode cell. The listNode.value cell will contains
      the value that we want to store
    - represent a list with more then one element if the first element connects to a ListNode cell and ...

2025-11-15
==========

- I'm thinking on the reachability of cells in case of composed cells. So every stored value in a datastructure can be reached from the entry node of the
  datastructure. We can express this thing a statement.
  ```
  reachable(from: Cell, to: Cell, path: Cell) -> bool
  {
     get(from, path) == to;
  }

  // ex.: list.first.next.value reachable(list, value, { first, next })
  statement reachable(from: Cell, to: Cell, path: List<Cell>)
  {
     var currentNode = from;
     for (link in path) {
        currentNode = get(currentNode, link);
     }
     currentNode == to;
  }
  ```

2025-11-16
==========

- Maybe I need a reachability plan?
- How to express first element?
  - For the first element it is true, that there is no previous element
  - For the last element it is true, that there is no next element
  - From first element the last element is always reachable through repeated "next" edges
- Ok, so for linked nodes we have to know the first element, and the edge for the next element


```
pub trait SingleLinkedList {
    type First;
    type Last;
    type Previous;
    type Next;

    statement next(from, to)
    {
       get(from, Next) == to;
    }

    statement first(from, to)
    {
       has(from, Previous) == false;
    }

    statement last(from, to)
    {
       has(from, Next) == false;
    }
}

statement next(from, to)
{
   get(from, next) == to;
}
statement first(from, to)
{
   has(from, previous) == false;
}
statement last(from, to)
{
   has(from, next) == false;
}
```

2025-11-17
==========

- We can say that a
  - ListHead represent a group
  - ListNode.value represent an item inside a group
  - a "next" between listNode1 and listNode2 represent and order between listNode1.value and listNode2.value
- Actually I can use a cell that hold numbered items with the following
  ```
  inputValues
    type -> Index
    1 -> apple   // started from 1
    2 -> banana  // increased by 1
    3 -> carrot  // last element as 4 is missing
  ```
  but Index use List under the hood so nevermind ...


2025-11-18
==========

- Thinking about the "in". When we can say that an element is in the group.We should state that every element is in the group.

2025-11-23
==========

- I'm a little bit optimistic now. Looks like I can express the one statement from multiple infocells problem with reassigning or creating new variables.
  - by setting new infocell value to a variable we can say that we are switching to an other infocell so the statements will be true for that variable. So we
    we can create some kind of sequence points. So I can just stepping a variable in a do oor while loop.
- I can't see more problems now, so I can switch back to thinking on implementing the tool usage algorithm (where the x.set(y, z) consequence is x.get(y) == z so I can
  write a request to let this pixel green, so pixel.get(color) == green and the algorithm should generate a pixel.set(color, green)).

```
Expr := | Data | Get | Has | Equal;

Set :=
cell: Get(cursor, type) == ast.Equal &
role: Get(cursor, cell) == ast.Expr &
value: Get(cursor, type) == ast.Expr

        InfoCellGrammar() : Grammar("InfoCell")
        {
            Data;
            Expr | Data | Get | Has | Equal;
            Stmt | Set | If | Do | While;

            Get & .cell(Expr)
                & .role(Expr)

            Set & Equal
                & .lhs(Get)
                & .rhs(Expr)
                ;

            Prec1 | Mul | Div | DecimalLiteral;

            Mul & DecimalLiteral
                & '*'
                & Prec1
                ;

            Div & DecimalLiteral
                & '/'
                & Prec1
                ;

            Prec2 | Add | Sub | Prec1;

            Add & Prec1
                & '+'
                & Prec2
                ;

            Sub & Prec1
                & '-'
                & Prec2
                ;

            Expr | Equal | NotEqual | Prec2;

            Equal
                & Prec2
                & "=="
                & Expr
                ;

            NotEqual
                & Prec2
                & "!="
                & Expr
                ;
        }
```

2025-12-02
==========

- trying to create a lookup structure for `x.set(y, z)` => `x.get(y) == z`

```
ids.struct_: std.op.Equal
ids.lhs:     { ids.struct_: std.op.Get, ids.cell: var("x"), ids.role: var("y") }
ids.rhs:     var("z")
```

So this is bad as `var("x")`, `var("y")` and `var("z")` is only meaningful in a `x.set(y, z)` context. So the `x, y, z` is come frome the query and it shouldn't be
in the lookaup table. But we should emit a query where we can express the following: whatever is here put me that value to `var("x")`. So we need two structure,
the query and the lookup one.

```
<ids.struct_, std.op.Equal>: [](this, key, value) { key == ids.struct_; value == std.op.Equal; }
<ids.lhs, *>:     [](this, key, value) {
                     key == ids.lhs;
                     child = this / value; pair = firstPair(child);
                     <ids.struct_, std.op.Get>: [](this = child, key = pair / key, value = pair / value) { key == ids.struct_; value == std.op.Get; }
                     <ids.cell, *>: [](this = child, key = pair.key, value = pair.value) { key == ids.cell; }
                     <ids.role, *>: [](this = child, key = pair.key, value = pair.value) { key == ids.role; } }
<ids.rhs, *>:     [](this, key, value) { key == ids.rhs; }

=>

set(this / ids.lhs / ids.cell, this / ids.lhs / ids.role, this / ids.rhs)
```

2025-12-11
==========

Created a proof of concept tool finder for `x.set(y, z)` => `x.get(y) == z`


2025-12-12
==========

Ok so the variable names should be started with capital as in prolog. So `X.set(Y, Z)` => `X.get(Y) == Z` but `pixel.get(green) == 5`
To extending the idea I want ot express the request of `pixel.get(currentTheme / color) == 5`. In this case `currentTheme / color` is a `get`
but it is equals to an output variable. So the `currentTheme / color` will be searched as a `currentTheme / color == $output`

2026-01-04
==========

To moving forward I want to experiment with numbers.
So the description of `x.add(1)` is that the future value of x is larger by 1 from the current value. And the statement will have two parameters.
so the description is something like `x.greater(future(x), by=1)` and the `x.greater(than, by)` statement will make true the following expression `x.subtract(by) == than`.

2026-01-16
==========

I think the `add` operation can be expressed as `x.add(y) == z` => `z.subtract(y) == x`. With a matcher of
`struct ast::Equal lhs op push struct ast::Subtract lhs op variable rhs op variable op pop rhs op variable `.
To enforce some effect there needs to be an output like variable, probably `output` where we can put a value for example to `output.value` so output is just a variable.
In this case we have to mark the original request, for example `x + 2 == 3` as a context, and add `output.get(value) == x` as a request.

After thinking on numbers there are some problem. First the x + x == 2 can't be solved without dividing. Second, the known - unknown problems, so in case
of `x.add(y) == z` this is only relevant if and only if the `x` and `y` are known. Otherwise `x + x == 2` leads to `x == 2 - x` which is not really useful.

2026-02-14
==========

Ok, so math tools are kinda working now. At least the `x + 2 = 4` can be solved if we write it as `equal(add(get(x, value), 2)), 4)` but
`2 + x = 4` == `equal(add(2, get(x, value))), 4)` doesn't work. There are two problem here.

In the first case `equal(add(get(x, value), 2)), 4)` will match with `subtract` effect of `equal(add(return_(), m_("rhs")), m_("lhs"))` so we go forward with
`equal(get(x, value), subtract(4, 2))` (basically `x = 4 -2`) will match with `set` effect of `equal(m_("cell") / m_("role"), m_("value"))` so we end up with
a good tool `set(x, value, subtract(4, 2))`.

In the second case `equal(add(2, get(x, value))), 4)` will also match with `subtract` effect of `equal(add(return_(), m_("rhs")), m_("lhs"))` so we go forward with
`equal(2, subtract(4, get(x, value)))` (basically `2 = 4 - x`) which is a dead end.
- First there is no `equal(variable, fnX())` pattern registered as variable is on the right side now.
- Second `2 = 4 - x` is mathematically doesn``t bring closer to the solution as `x` and constant values are not separated.

```
2 + x + 2 + x + x + 2 + 2 + 2 + x
add(2, add(x, add(2, add(x, add(x, add(2, add(2, add(2, x))))))))
...
add(2, add(x, add(2, add(x, add(x,         add(2, add(2, add(x, 2))))))))
add(2, add(x, add(2, add(x, add(x,         add(2, add(x, add(2, 2))))))))
add(2, add(x, add(2, add(x, add(x,  add(x, add(2, add(2, 2))))))))
add(2, add(x, add(2, add(x, add(mul(2, x), add(2, add(2, 2)))))))
add(2, add(x, add(2, add(mul(3, x),        add(2, add(2, 2))))))
add(2, add(x, add(mul(3, x), add(2,        add(2, add(2, 2))))))
add(2, add(mul(4, x),        add(2,        add(2, add(2, 2)))))
add(mul(4, x), add(2,        add(2,        add(2, add(2, 2)))))
```

Sooo I need to add some types to the matchers...

- `x + 2 = 4` =>
    - `equal(add(return_():Any, m_("rhs"):Number), m_("lhs"):Number)` match
    - `equal(add(m_("rhs"):Number, return_():Any), m_("lhs"):Number)` doesn''t match
- `2 + x = 4` => `equal(add(return_():Any, m_("rhs"):Number), m_("lhs"):Number)` doesn''t match
    - `equal(add(return_():Any, m_("rhs"):Number), m_("lhs"):Number)` doesn''t match
    - `equal(add(m_("rhs"):Number, return_():Any), m_("lhs"):Number)` match

We can do this with a precondition check for every tool effect
```
if_(and(equal(m_("lhs") / _(ids.struct_), _(std.Number)), equal(m_("rhs") / _(ids.struct_), _(std.Number))).then_(
   `equal(add(return_():Any, m_("rhs"):Number), m_("lhs"):Number)`
)
```

Other problems

- need a forest diff kinda thing, idea here is to find a tool that do a transformation

  The first pair of tree in forest contains two number `pair1.number = 1` and `pair2.number = 3`. The known tools that input two numbers and output one are
  `add`, `subtract`, `divide`, `multiply`.

  - for `add` => `1 + x = 3` so the transformation rule candidate `add(pair1.number, 2)` as `x = 2`
  - for `subtract` => `1 - x = 3` so the transformation rule candidate `subtract(pair1.number, -2)` as `x = -2`
  - for `divide` => `1 / x = 3`so the transformation rule candidate `divide(pair1.number1, 1/3)` as `x = 1/3`
  - for `multiply` => `1 * x = 3` so the transformation rule candidate `multiply(pair1.number, 3)` as `x = 3`

  The second pair of tree in forest contains two number `pair1.number = 3` and `pair2.number = 5`. The known tools that input two numbers and output one are
  `add`, `subtract`, `divide`, `multiply`.

  - for `add` => `3 + x = 5` so the transformation rule candidate `add(pair1.number, 2)` as `x = 2`
  - for `subtract` => `3 - x = 5` so the transformation rule candidate `subtract(pair1.number, -2)` as `x = -2`
  - for `divide` => `3 / x = 5`so the transformation rule candidate `divide(pair1.number1, 3/5)` as `x = 3/5`
  - for `multiply` => `3 * x = 5` so the transformation rule candidate `multiply(pair1.number, 5/3)` as `x = 5/3`

  So the add/subtract and divide/multiply solutions are connected.

- if/do/while cells ...

  I need a good request example for these

- the list

  maybe time for iteration trait

2026-02-17
==========

For the list, there is a simple problem idea:

- given an empty list
- result described as
  - every list item is 1
  - the list size is 5

Expressing every item without iterator can be

```
Given an empty list

var node = list(ids.first) // TODO: what is an empty node?!
while (has(node, ids.value)) {
   get(node, ids.value) == _(_1_);
   get(node, ids.value) == get(node, ids.next);
}
list(ids.size) == 5

for (var listValue : list) {
   listValue.value == 1;
}
```

As `list.size` defined as increase a number on every item and `every list item is ..` also involve the same iteration we have to unify the two thing.


2026-02-22
==========

`1 + 2 + x` = `1 + x + 2` = `2 + 1 + x` = `2 + x + 1` = `x + 1 + 2` = `x + 2 + 1`

How to prove that `1 + 2 + x` equals `x + 2 + 1`?
- `1 + 2 + x` can be written as `add(1, add(2, x))` and also `add(add(1, 2), x)` as we can swap lhs and rhs the followings are also true:
  - `add(1, add(2, x))` with swapped lhs and rhs is `add(add(2, x), 1)`
  - `add(add(1, 2), x)` with swapped lhs and rhs is `add(x, add(1, 2))` so

- But how to prove that `1 + 2 + x` can be written as `add(1, add(2, x))` and also `add(add(1, 2), x)`?
  - `add(1, add(2, x))` with swapped lhs and rhs is `add(add(2, x), 1)`
  - `add(add(1, 2), x)` with swapped lhs and rhs is `add(x, add(1, 2))`


2026-07-07
==========

Add
    (1) return - m_rhs == m_lhs  => * - * == *  symmetry of (2)
    (2) m_lhs == return - m_rhs  => * == * - *  symmetry of (1)
	return m_lhs + m_rhs     => return * + *
	return m_rhs + m_lhs     => return * + *

Subtract
    (1) return + m_rhs == m_lhs  => * + * == *  symmetry of (3)
    (2) m_rhs + return == m_lhs  => * + * == *  symmetry of (4)
    (3) m_lhs == return + m_rhs  => * == * + *  symmetry of (1)
    (4) m_lhs == m_rhs + return  => * == * + *  symmetry of (2)
    return m_lhs - m_rhs     => return * - *


       k   u       == k
input: 2 + x.value == 4

  match in Subtract
    *      + *       == *
    return + m_rhs   == m_lhs

    unify return with 2

    created tool:
	k    k   u
    2 == 4 - x.value

  match in Add
    *     == *      - *
    m_lhs == return - m_rhs

    unify return with 4

    created tool:
	k    k   u
    4 == 2 + x.value

S1   ->      S2         ==   S3                  ==  S4
Add.before   Add.after       Sub.after               Add.after
m_lhs        m_lhs           m_lhs  = S2.return      m_lhs  = S3.return = S2.m_lhs
m_rhs        m_rhs           m_rhs  = S2.m_rhs       m_rhs  = S3.m_rhs  = S2.m_rhs
             return          return = S2.m_lhs       return = S3.m_lhs  = S2.return



input: 2 + x.value == 4
unify return with 2
input: return x.value
pattern match for return + m_rhs == m_lhs with tool m_lhs - m_rhs
created tool: 2 == 4 - x.value
unify return with 4
input: return x.value
pattern match for m_lhs == return - m_rhs with tool m_lhs + m_rhs
created tool: 4 == 2 + x.value
unify return with 2
input: return x.value
pattern match for m_lhs == return + m_rhs with tool m_lhs - m_rhs
created tool: 2 == 4 - x.value
unify return with 4
input: return x.value
pattern match for m_lhs == return - m_rhs with tool m_lhs + m_rhs
created tool: 4 == 2 + x.value

2026-07-09
==========

Constant values can be readable but not writable, marked as c or const
Variables are writable but not readable (they are unknown values). can be marked as v or var

set(cell: v, key: c, value: c) => equal(get(cell: v, key: c), value: c)
In case of a variable the key is always "value".

We can write an algorith which calculates which equivalent transformations should be used to separate the variable from the constants.

We can input the tools and the effects

Add
    return - m_rhs == m_lhs  => * - * == *  (builder #1)
	m_lhs + m_rhs            => * + *       (builder #2)
	m_rhs + m_lhs            => * + *       (builder #3)

Subtract
    return + m_rhs == m_lhs  => * + * == *  (builder #1)  // 3 - 2 = 1 => 1 + 2 = 3
    m_rhs + return == m_lhs  => * + * == *  (builder #2)  // 3 - 2 = 1 => 2 + 1 = 3
    m_lhs - m_rhs            => * - *       (builder #3)

We can identify the inverse functions and we can identfy the transformation steps that needed to separate variables and constants

S1   ->      S2         ==   S3
Add.before   Add.after       Sub.after
m_lhs        m_lhs           m_lhs  = S2.return
m_rhs        m_rhs           m_rhs  = S2.m_rhs
             return          return = S2.m_lhs

Add
---

Let's consider the expression
equal(lhs: add(lhs: v, rhs=2), rhs=3)   // x + 2 = 3

if look it up this as an effect for a tool we can end up in tool Subtract
we have two candidate effect Subtract effect #1 and #2.

There are two case

 - builder #1: equal(lhs: subtract(lhs=3, rhs=2), rhs: v)  // which is ok
 - builder #2: equal(lhs: subtract(lhs=3, rhs: v), rhs=2)  // which is not ok

For equal(lhs: add(lhs=1, rhs: v), rhs=3)   // 1 + x = 3

 - builder #1: equal(lhs: subtract(lhs=3, rhs: v), rhs=1)  // which is not ok
 - builder #2: equal(lhs: subtract(lhs=3, rhs=1), rhs: v)  // which is ok


And we can calculate this things during adding the tools to ToolFinder
So we can create a lookup table for

equal(lhs: add(lhs: var, rhs: const), rhs: const) => Subtract.builder#1
equal(lhs: add(lhs: const, rhs: var), rhs: const) => Subtract.builder#2

Subtract
--------

equal(lhs: subtract(lhs: v, rhs: c), rhs: c)

if look it up this as an effect for a tool we can end up in tool Add
we have one candidate effect: return - m_rhs == m_lhs

equal(lhs: add(lhs: c, rhs: c), rhs: v) // ok, separated
so
equal(lhs: add(lhs: c, rhs: c), rhs: v) => Add.builder#1

but

equal(lhs: subtract(lhs: c, rhs: v), rhs: c) // 3 - x = 2, leads to
equal(lhs: add(lhs: c, rhs: v), rhs: c)      // 2 + x = 3 - only possible transform, but not enough, but in previous section we can see that this leads to
  Subtract.builder#2 = m_rhs + return == m_lhs so we end up
equal(lhs: subtract(lhs: c, rhs: c), rhs: v) // 3 - 2 = x  here we should detect that we can swap eq.rhs with subtract.rhs

2026-07-12
==========

// TODO

            if_(equal(m_("lhs") / "__type__", _(addPrimitive))).then_(
                equal(add(add(p_("lhs") / _("lhs"), p_("lhs") / _("rhs")), p_("rhs")), add(p_("lhs") / _("lhs"), add(p_("lhs") / _("rhs"), p_("rhs")))))
            )
            if_(equal(m_("rhs") / "__type__", _(addPrimitive))).then_(
                equal(add(add(p_("lhs"), p_("rhs") / _("lhs")), p_("rhs") / _("rhs")), add(p_("lhs"), add(p_("rhs") / _("lhs"), p_("rhs") / _("rhs")))))
            )
    addPrimitive.addMethod("add")
        .parameters(
            parameter("lhs", _("Add")),
            parameter("rhs", _(std.Number)))
        .description(
            equal(add(add(p_("lhs") / _("lhs"), p_("lhs") / _("rhs")), p_("rhs")), add(p_("lhs") / _("lhs"), add(p_("lhs") / _("rhs"), p_("rhs")))))
        .returnType(_(std.Number));

    addPrimitive.addMethod("add")
        .parameters(
            parameter("lhs", _(std.Number)),
            parameter("rhs", _("Add")))
        .description(
            equal(add(add(p_("lhs"), p_("rhs") / _("lhs")), p_("rhs") / _("rhs")), add(p_("lhs"), add(p_("rhs") / _("lhs"), p_("rhs") / _("rhs")))))
        .returnType(_(std.Number));

for conclusion, the next state of this tool (after activation) can be measured with the tool add
subtract(lhs:3, rhs:2) == return:1
return + rhs = lhs means
1      + 2   = 3
and
rhs + return = lhs means
2   + 1      = 3

for reason, the previous state of add, can be measured with this tool subtract
add(lhs:1,   rhs:2) == return:3
    return + rhs    =  lhs   means we can build a subtract expression from the add expression
subtract.lhs    can be found in add.return:3
subtract.rhs    can be found in add.rhs:2
subtract.return can be found in add.lhs:1
so we can build the following:
subtract(lhs=add.return:3, rhs=add.rhs:2) == add.lhs:1
3 - 2 = 1
the expression
add(lhs:1,   rhs:2) == return:3
    rhs +    return =  lhs
means we can build a subtract expression from the add expression
subtract lhs    can be found in add.return:3
subtract rhs    can be found in add.lhs:1
subtract return can be found in add.rhs:2
so we can build the following:
subtract(lhs=add.return:3, rhs=add.lhs:1) == add.rhs:2
3 - 1 = 2

2026-08-12
==========

Ok, so the plan is to distinguish between self variants (symmetries) and conclusions. So currently we put both to the matching database (ToolFinder). It has a sideeffect of that the `equal` tool's builder will match
with every equations, so basically we get back the original equation. Instead, we should separate the self bulders from conclusions. We can do this something like this:

```
    Cell.addPrimitiveFunction(std.Cell.Equal, op.Equal, "equal")
        ...
        .description(
            selfBuilders(
                equal(self(), p_("other"))),
                equal(p_("other"), self()))
            )
        ...

    Number.addPrimitiveFunction(std.Number.Add, op.Add, "add")
        ...
        .description(
            conclusions(
                equal(subtract(return_(), p_("other")), self())
             // equal(subtract(return_(), self()), p_("other")), // this conclusion can be discovered during the discovery phase
            )
            selfBuilders(
                add(self(), p_("other")),
                add(p_("other"), self()))
            )
        ...
```

So the new thing is to introduce sub sections to the description segment. The plan is that the missing conclusions can be discovered during a discovery phase.
So the idea is to rebuild the original request by using the new `selfBuilders` subsegment and then finding conclusions. After this step we should check that a new state was found or not.
For the first step we excpect new states. For every additional step we can go back to an already existing state. So we can discover inverse functions or other cyclical operations. For
example in case of a Rubik's Cube we can consider the start state, when every color is on the right place and the operation when we twist one layer. 4 twist on the same layer will gives back the
original state, or just twist back and forth, and so on.

Round 1 Start with `add`

- Equation: `2 + X == 4`  or `equal(add(2, X), 4)`
- Matching: in `subtract` with matcher: `equal(add(return_(), p_("other")), self())`
- Builders: `subtract` has only one builder `subtract(self(), p_("other"))` so we can not rebuild the matcher
```
                               |input    |  |input      |   |input |
   original request: equal(add(|2        |, |X          |), |4     |)
matcher in subtract: equal(add(|return_()|, |p_("other")|), |self()|)
```

- unify `return()` with `2`
- unify `p_("other")` with `X`
- unify `self()` with `4`

so building from matcher `equal(subtract(self(), p_("other"), return())` leads to `equal(subtract(2, X), 2)` which is `4 - X == 2`

- Results:
  - `4 - X == 2` or `equal(subtract(4, X), 2)`

Round 2. Level `subtract`

- Equations:
  - `4 - X == 2` or `equal(subtract(4, X), 2)`
- Matching:
  - in `add` with matcher: `equal(subtract(return_(), p_("other")), self())`
- Builders for:
  - `subtract`
    - `subtract(self(), p_("other"))`
- Builders for:
  - `add`
    - `add(self(), p_("other"))`
    - `add(p_("other"), self())`

here we can rebuild with `add`
```
    where return_() is 2, p_("other") is X, self() is 4
    equal(add(return_(), p_("other")), self())    // orig add
              2          X             4          // 2 + X == 4
    equal(add(p_("other"), return_()), self())    // add rebuild
              X            2           4          // X + 2 == 4
```

- Results:
  - `2 + X == 4` or `equal(add(2, X), 4)`
  - `X + 2 == 4` or `equal(add(X, 2), 4)`

Round 3. Go back to `add`

- Equations:
   - `2 + X == 4` - hey thats the original, do nothing
   - `X + 2 == 4`
- Matching:
  - in `subtract` with matcher: `equal(add(return_(), p_("other")), self())`
- Builders for:
  - `subtract`
    - `subtract(self(), p_("other"))`

```
        original request: equal(add(x             , 2          )    ,           4)
     matcher in subtract: equal(add(return_()     , p_("other"))    , self())
                                    return_() is x, p_("other") is 2, self() is 4
     so building subtract(self(), p_("other")) == return() leads to
                          4     - 2            == X
```

So here we precalculated that `const p1 + unknown p2 == const p3` can go to `const p3 - const p1 == unknown p2` and the route is:

- rebuild original `add` with builder `add(p_("other"), self())` to get `unknown p2 + const p1 == const p3`
- rebuild `unknown p2 + const p1 == const p3` with matcher `equal(subtract(return_(), p_("other")), self())` to get
  `const p3 - const p1 == unknown p2` then execute the `const p3 - const p1` to get a simpler state.

  So we are looking for simplification steps.

  `equal(add(const_(_2_), unknown_(x) / const_(id.value)), const_(_4_))` =>
  `equal(subtract(const_(_4_), const_(_2_)), unknown_(x) / const_(id.value))` =>
  `equal(const_(_2_), unknown_(x) / const_(id.value))` =>
  `set(unknown_(x), const_(id.value), const_(_2_))`

  So in case of:

  - `equal(add(const 2, unknown X), const 4)`
    - with builder `add(p_("other"), self())` in `subtract` => `equal(add(unknown X, const 2), const 4)`
    - with matcher `equal(subtract(return_(), p_("other")), self())` in `add` => `equal(subtract(const_(_4_), const_(_2_)), unknown_(x))`

2026-08-16
==========

What bothers me is the lack of node for OneOrMore like things, like this Description node

```
    if (&ast.__type__() == &std.ast.Description) {
        // do nothing just traverse and copy the AST nodes
        CellI& list          = ast;
        auto& ret = *new Object(w, ast.__type__(), ast.label());
        if (ast.has(id.prompt)) {
            auto& resolvedPrompt = *new List(w, std.ast.Base);
            for (CellI& prompt : ast[id.prompt]) {
                resolvedPrompt.add(resolve(prompt));
            }
            ret.set(id.prompt, resolvedPrompt);
        }
        if (ast.has(id.conclusions)) {
            auto& resolvedConclusions = *new List(w, std.ast.Base);
            for (CellI& conclusion : ast[id.conclusions]) {
                resolvedConclusions.add(resolve(conclusion));
            }
            ret.set(id.conclusions, resolvedConclusions);
        }
        if (ast.has(id.selfBuilders)) {
            auto& resolvedSelfBuilders = *new List(w, std.ast.Base);
            for (CellI& selfBuilder : ast[id.selfBuilders]) {
                resolvedSelfBuilders.add(resolve(selfBuilder));
            }
            ret.set(id.selfBuilders, resolvedSelfBuilders);
        }
        return ret;
```

The other thing is, the hard coded slot list for serialize / find cells in ToolFinder, like this:

```
        if (&key == &id.__type__) { // &key == &id.__type__ hardcoded, maybe ok
            serializeKeyWithConstValue(ret, key, current.__type__());
        } else {
            if (&key == &id.method) { // but hardcoded &key == &id.method seems bad
                serializeKeyWithConstValue(ret, key, current[key]);
            } else if (&key == &id.parameters && current.has(key)) { // this is just straight up awful
```


2026-08-19
==========

Current log messages:
```
equation: 2 + X == 4
  1. result: 4 - X == 2
    2. result: 2 + X == 4
```

Expected:
```
  equation: 2 + X == 4
recombined: X + 2 == 4
recombined: 4 == 2 + X
recombined: 4 == X + 2 *
  1. result: 4 - X == 2
  1. result: 4 - 2 == X
  1. result: 2 == 4 - X
  1. result: X == 4 - 2 *
    2. result: 2 + X == 4
```

2026-08-20
==========

The case with `value` and `return_()` also bothers me.

For `Set` we have `cell`, `key`, and `value` parameters. But the `value` parameter here is an input one.
On the other hand in `Add` or `Get` and also in `ConstVar` the `value` is the output parameter.
For describing consequences we use the `ast.return_()`.
Maybe we should introduce the dunder value `__value__` for `(Const)Var` and every function that returns something.
So we can keep the `Set` parameters as it is now `Set(cell, key, value)` but we will have `var.__value__`

2026-09-01
==========

Equation solving almost working now.

```
input: 2 + X == 4
  1. result: X == 4 - 2

input: X + 2 == 4
  1. result: X == 4 - 2

input: 2 / X == 4
  2. result: X == 2 / 4

input: X / 2 == 4
  1. result: X == 4 * 2

input: 2 * X == 4
  1. result: X == 4 / 2

input: X * 2 == 4
  1. result: X == 4 / 2

input: 2 - X == 4
  2. result: X == 2 - 4

input: X - 2 == 4
  1. result: X == 4 + 2
```

1. Still there are some issues. Recombined input doesn't added back to the consequences.

2. `ToolFinder::getSolver` bails out on input `equal(add(unknown_(x) / const_(id.value), const_(_2_)), const_(_4_))` as the `add(...)` "inherits" an unknown state so handle it as an unknown variable, so we basicaly try to find a simpler case for `equal(X, 4)` and we didn't find any.

   I will try to handle both case in this if ... else

   ```
     if (memberValue.has(id.state) && (&memberValue[id.state] == &std.op.State.missingInput)) {
        ...
     } else {
        ...
     }
   ```

2026-09-21
==========

What is a tool? A tool is a runnable code with a description segment. So we can actually know hot to use that code.
The description segment can contain conclusions or selfBuilder. The selfBuilder is for symmetries when the
input parameters can be swapped. For example `2 * 3` produce the result as `3 * 2`.

What is a primitive tool? The primitive tool is the assembly instructions for InfoCells. We can compine primitive tools
and we get an op.function. But an op.function must be called with a `Call` primitive tool.

Complications:
--------------

- Function call vs. PrimitiveTool (asm instructions).

  In the InfoCells world the only executable thing is an op (operation) cell. AST (source code) cells wich forms a language compiles to OP (ASM, machine code) cells. This is the same distinction as the source code vs compiled machine code. At source code level, there is no ASM instruction.

  In the InfoCell source the only way to call a function is to use the `CALL` AST cell. The `CALL` requires a function/method. This is true also for descxription segment and also for regular instruction code. This come with some problems.

  Some function, such as `ADD` or `GET` can be directly compiled to an OP cell. The `AST.ADD` is a function. The compiled `AST.ADD` is dedicated OP cell (a single ASM instruction). The problem is that the ToolFinder work with compiled OP cells. When we define a description segment for example for `ADD` it is member function (method) in the `Number` struct. So it directly operates on a `Nunmber` typed cell. So it has a `self` pointer (which is the same as C++ `this` pointer). Following this logic, it has one parameter the `other` Number. The compiled OP on the other hand is not a method, so it doesn't have a `self` parameter. It follows the ASM intruction argument logic. So it has left hand side (lhs) and right hand side (rhs) arguments. So the compiled OP cell is one single cells but the input parameter names are different, we have a map for it.

  Regular methods doesn't have this problems, but the issue is that an op.Function has a dedicated `parameters` member where the parameters are. So a function call consist of multiple cells.

  - primitve constructor

    In the `SET` op instruction (or `Cell::set` method) we have three input parameter: `cell`, `key` and `value`. Before compilation these input parameters arre called `self`, `key` and `value`. The interesting thing in the first parameter `cell` is that it can be uninitialized, Doesn't have to contain a value. Actually this OP will initialized it.

```
    Number.addPrimitiveFunction(std.Number.Add, op.Add, "add")
        .memberMapping(
            kvPair(id.self, "lhs"),
            kvPair("other", "rhs"))
        .parameters(
            parameter("other", "Number"))
        .descriptionBegin()
            .consequences(
                equal(subtract(return_(), p_("other")), self()))
    ...
```

Use cases:

- `List& ToolFinder::serializeEffect`

  I want to serialize a description segment. It can be a conclusion, a self builder or a prompt
   - maybe should give back an object with a print method?

- `void ToolFinder::add(CellI& tool)`

  I want to add a tool with description segment to the ToolFinder. Description segment can contain
  a conclusion and/or a self builder. It creates a receipt for the builder.

- `List& ToolFinder::createBuilder(CellI& tool, Map& memberIds, bool hasReturnInEffect)`

  Creates a builder for a conclusion and/or a self builder. MemberIds are the input fields.

- `List& ToolFinder::findToolsByDescription(CellI& effect, DescriptionKind descriptionKind)`

  Find a conclusion and/or a self builder in the ToolFinder and actually builds the tools also.

- `std::unique_ptr<List> ToolFinder::findBuildersForDescription(CellI& description, DescriptionKind descriptionKind)`

  Find a conclusion and/or a self builder in the ToolFinder

- `List* ToolFinder::solve(CellI& equation)`

  Simplify a prompt by solvers found by `exploreSlotManipulations()`

- `void ToolFinder::addSolver(CellI& description, std::list<BuilderChainNode>& solver)`

  When a simplified case found we save it to the solver segment.

- `std::list<std::list<ToolFinder::BuilderChainNode>*> ToolFinder::getSolvers(CellI& description)`

  Retrieve simplified case builders for a prompt which contains unknowns.

- `void ToolFinder::addPermutation(Node* rootNode, CellI& description)`

  During `recombine()` we store a permutation

- `bool ToolFinder::hasPermutation(Node* rootNode, CellI& description)`

  During `recombine()` we check a permutation

- `bool ToolFinder::isConstantFoldingPossible(CellI& description)`

  During `recombine()` we check a permutation that its input parameters are only consist constant independent known values.

- `CellI& ToolFinder::doConstantFolding(CellI& description)`

  Actually do the constant folding.

- `std::list<ToolFinder::RecombineResult> ToolFinder::recombine(Node* rootNode, CellI& description)`

  When multiple selfBuilder is given we build all of them.

- `void ToolFinder::buildTool(const BuildToolInfo& buildToolInfo)`

  Builds a tool from a receipt.

- `void ToolFinder::exploreSlotManipulations()`

  Discover tool interactions for a simplified case.

2026-12-13
==========

I plan to launch a developer blog on substack for greater visibility, see `https://infocell.substack.com/` also in hungarian `https://infocellhun.substack.com/`. Currently there is nothing there.

Synthesizing for-loops is a problem now. What is working is the searching part. We can create an expression

```
for (X in set1.contains(X) == true) { // this is the for loop header, here the X filled by the truth table
   set2.cotains(X) == true;           // this is the for loop body, here we can use the X value
}
```

It does the search in the context. But when we search for a builder the matcher is in `set::iterator()` as

```
implIterableTraitForSetT.addMethod("iterator")
        .returnType(at_("Iterator"))
        .descriptionBegin()
            .consequences(
                for_(unknown_(var_("value"))).in(equal(self()("contains")("value", unknown_(w.id.value)), true_()))(self()))
```

And actually we can find this but the problem is that we got back this call as a result. Hmm.. actually I hacked a fake builder also, so we can actually build a for loop head part (?), so we can end up with `for (x : set.iterator())`. I have to check this. Actually I never tried to build the result.

There are multiple problem with this.

1. the for loop is inheretly a multi part thing, so the we have to create a builder on-the fly in `ToolFinder`. Actually we already doing this in case of captured variables.
2. We need a body for the for loop.

My current idea is to split the mather part to sub parts, and the `ToolFinder` will assemble a for-loop builder.

One component is to put the connection to the `Iterator::getCurrentNodeValue()`. ( Hmm.. looks like the `Self` is currently now implemented... Maybe I need a separate TODO section. )

```
    implIteratorTraitForSetT.addMethod("getCurrentNodeValue")
        .returnType(at_("ValueType"))
        .descriptionBegin()
            .consequences(equal(self()("contains")("value", return_()), true_()))
        .descriptionEnd()
```

So we can express that if we see a `set.conatins(X) == true` then it is interacting with a for loop iterator. So when `ToolFinder` see a `for set.contains(X) == true` expression it can search for it. Maybe we need a separate context for for-loop iterator for this. Currently this doesn't compile sadly as the compiler doesn't see the `contains` method (`Compiler::compileDescriptionInFunctionAst`). Also we need a block support as the body can contain multiple expression.

2026-12-28
==========

Maybe I should just ditch the idea of hierarchical equations. So currently I use the default parameter syntax for known parameter values in a function calls. What if I just create a "default values syntax" thing for for loops?

So we can write, that already:
```
obj.fn(param=value)
```

I can just write down every value of X in the for header. I have to extend the `Ast::For` class with a parameter value list or something.

```
for X = [1, 2, 3, 4] in set1;
      ^^^^^^^^^^^^^^
                    just prefilling the ToolFinder for the set1 container with these values
```

the search part is just

```
for (X in set1) {            // this is the for loop header, here the X filled by the truth table
   set2.cotains(X) == true;  // this is the for loop body, here we can use the X value
}
```

Serializing this list maybe need a new `op next` op cell or something like that. Probably the the first value can remain `op value`.

2027-01-01
==========

Looks like the concept works, but...We need a local variable handling part for ToolFinder, so we need a stack ...But we already have a stack thing in the `Compiler` maybe we should use that.
The problem I started implementing the ToolFinder in C++ to iterate faster. But now it is a problem as a I can't reuse the parts from the Compiler.
What I doing in `ToolFinder` is a shadow compilation of the already compiled `prompt` and `description` structures to

- in `ToolFinder::serialize*` to List::add commands
- in `ToolFinder::add*` to TrieMap::add commands
- in `ToolFinder::find*` to TrieMap node check and capture commands (see `ToolFinder::checkConst*`)

But I can do those commands with regular InfoCells instead of those `SolverStateNode` nodes. This thing is already looks like a shitty InfoCell compiler and InfoCell OP node emulator.
So I need to eliminate these.

What I really need is a Compiler hook, similar to

```
template <typename Transform>
static Ast::For& transformFor(CellI& source, Transform transform)
```

where I just provide the transform function to the Compiler.

I started experimenting with Codex and I started vibe coding a Visual InfoCell Studio thing. Maybe I will write a blog post about it soon.