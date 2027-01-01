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

Következő példa → [Függvényhívás és verem](./call.md)
