# Rekurzió lépésenként

Miért kell hat keret az 5 faktoriálisához? Kattints ötször a **Keretlépés** gombra. A **Veremgráfban** keresd meg a keretek bemeneteit 5-től 0-ig.

<CellLab example="RecursiveCall" />

## Az alapeset

A `factorial(0)` értéke 1. A többi hívás megszorozza a visszakapott értéket a saját bemenetével. A dupla háromszöggel futtasd végig a példát, majd próbáld ki az `n = 3` bemenetet is.

| Bemenet | Legnagyobb veremmélység | Eredmény |
| ---: | ---: | ---: |
| 0 | 1 | 1 |
| 3 | 4 | 6 |
| 5 | 6 | 120 |

A **17 teszt** gombbal összehasonlíthatod az eredeti C++ tesztfüggvény elvárt és tényleges eredményeit.

[Vissza a Get példához](./index.md)
