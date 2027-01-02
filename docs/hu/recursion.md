# Rekurzió lépésenként

Miért kell hat keret az 5 faktoriálisához? Kattints ötször a **Keretlépés** gombra. A **Veremgráfban** keresd meg a keretek bemeneteit 5-től 0-ig.

<CellLab example="RecursiveCall" />

## Mit őriz meg a felfüggesztett hívás?

Az első **Keretlépés** után a **Verem** fülön nyisd meg a legfelső keretet. A `factorial(4)` futásához létrejött keretben a **Felfüggesztett hívás** rész a `factorial(5)` folytatásához szükséges éleket mutatja. Keresd meg a szorzás bal operandusát adó `Get` sejtet. A mentett `value` az 5-re mutat.

A `StackFrame.ops` lista minden `op::SavedState` sejtje egy élt ír le. A `target` a módosítandó sejt, a `key` az él kulcsa, a `value` a korábbi érték. A **Hiányzó él** azt jelzi, hogy visszatéréskor ezt a kulcsot törölni kell. A sor végén lévő azonosítóra kattintva megnyithatod a mentést a sejtböngészőben.

## Az alapeset

A `factorial(0)` értéke 1. A többi hívás megszorozza a visszakapott értéket a saját bemenetével. A dupla háromszöggel futtasd végig a példát, majd próbáld ki az `n = 3` bemenetet is.

| Bemenet | Legnagyobb veremmélység | Eredmény |
| ---: | ---: | ---: |
| 0 | 1 | 1 |
| 3 | 4 | 6 |
| 5 | 6 | 120 |

A **17 teszt** gombbal összehasonlíthatod az eredeti C++ tesztfüggvény elvárt és tényleges eredményeit.

[Vissza a Get példához](./index.md)
