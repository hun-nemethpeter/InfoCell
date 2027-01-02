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

## Azonos nevű változók egy hívásban

Az alábbi C++ példában az `AstHelper` függvényei egy függvény törzsét építik fel. A függvény **1**-et ad vissza. A belső blokkban a második `a` értéke 2-ről 3-ra változik. A ciklus minden lépésben a harmadik `a`-ba teszi az aktuális elemet.

```cpp
fn.instructions(
    let_("a", _(_1_)),
    block(
        let_("a", _(_2_)),
        var_("a") = _(_3_)),
    for_("a").in(_(items))(block(
        var_("last") = *var_("a"))),
    return_(*var_("a")));
```

A `let_` az aktuális blokkban deklarál változót. A kezdőérték még a külső változóra hivatkozhat. Ugyanabban a blokkban egy név csak egyszer deklarálható. A `let_("a")` kezdőérték nélkül minden belépéskor törli az előző értéket. A `var_` a legközelebbi látható változót használja. A korábbi programokkal való kompatibilitás érdekében ismeretlen névnél a függvény hatókörében hoz létre egy változót. A példában ilyen a `last`.

A feloldott AST-ben a blokk `localScope` éle egy `std::LocalScope` sejtre mutat. A `symbols` térképben a névhez tartozó `std::LocalSymbol` sejtet találod, a `parent` éllel pedig a külső hatókört éred el. Az `ast::Var.symbol` közvetlenül a szimbólumra mutat. Ugyanez a sejt a kulcs a `Function.localVars` és a `StackFrame.localVars` tárolóban. Rekurzív híváskor a szimbólum közös, az értéket tároló `op::Var` minden keretben külön sejt.

[Vissza a Get példához](./index.md)
