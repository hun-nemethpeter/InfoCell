# Hogyan olvas ki egy értéket a `Get`?

Az InfoCellben egy él kulcsa és célja is egy-egy sejt. A példában a **csúcs1** objektum **érték** kulcsa az **1** számra mutat. Figyeld meg, melyik él jelenik meg a gráfon, amikor a `get1` kiolvassa ezt a számot.

<CellLab example="Get" />

## Öt lépés a kiolvasásig

1. Nyomd meg a **Lépés** gombot. A `Get` átadja a vezérlést a `cell` él céljának, az `objRef` sejtnek.
2. Az `objRef` passzív `ConstVar`. A következő lépésben visszaadja a vezérlést.
3. A `Get` most a `key` él céljára lép.
4. A `kulcsRef` szintén passzív. A saját `value` éle már a kulcsot jelöli.
5. A `Get` kiolvassa a célt. Megjelenik a `get1.value` él, és ugyanarra az 1-es sejtre mutat, mint a `csúcs1.érték`.

A **Sejtböngészőben** nyisd meg a két célsejtet, és hasonlítsd össze az azonosítójukat. A környíllal újrakezdheted a példát.

## Get kifejezés szerkesztése

Nyisd meg a gráf feletti **AST / OP** szerkesztőt. A kezdő fa a `pixel.green = 5` kifejezést mutatja. Írd át a számot, majd kattints a **compileAsPrompt** gombra. Az OP fülön megjelenik az `op::Equal` sejt, amelynek `lhs` bemenete az `op::Get` sejtre mutat. A **ToolFinder** gombbal ezt a kifejezést adhatod át bemenetként.

Ha a függvényparaméterek kiolvasása érdekel, az **AST** fül **Minták** listájában válaszd a **Block · If · Erase** példát, majd kattints a **compile** gombra. Nyisd ki az egyik összecsukott `Get` ágat, és kövesd a veremkereten át vezető útvonalat.

Következő példa → [Függvényhívás és verem](./call.md)
