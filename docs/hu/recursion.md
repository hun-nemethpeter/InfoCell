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

## Lokális változók a promptban

A `compileAsPrompt` minden hívása saját hatókört kap. Egy `ast::Description` promptlistájának elemei közösen használják ezt a hatókört. A példában a `contains` argumentuma a ciklus fejlécéből örökli az `x` típusát.

```cpp
auto& loop = compiler.compileAsPrompt(
    ast.for_(ast.var_("x", std.Number)).in(ast._(set1))(
        ast.equal(ast.call(ast._(set2), "contains")(id.value, ast.var_("x")),
                  ast.true_())));

auto& item = loop[id.variable];
auto& argument = loop[id.statement][id.lhs][id.parameters][id.value];
assert(&item[id.symbol] == &argument[id.symbol]);
```

A két `op::Var` sejt ugyanarra a `std::LocalSymbol` sejtre mutat. Mindegyiknek saját `state` és `ast` éle van. A ciklus konténerét és az alapértékeket a külső hatókörben oldja fel a fordító. A ciklusváltozó a törzsben látható, és egy belső ciklus árnyékolhatja. Az `unknown_` továbbra is külön ismeretlent jelöl. A prompt fordítása nem futtatja a ciklust, és a `let_` kezdőértékét is kifejezésként őrzi meg.

### A ciklusváltozó értéke illesztéskor

A fenti ciklust a ToolFinder a regisztrált fejléc értékeire ellenőrzi. Az alábbi példában a két halmaz üres is lehet. Az illesztés a `knowledge` indexben tárolt tényeket vizsgálja.

```cpp
ToolFinder finder(w);
auto& values = w.list(ast._(w._3_), ast._(w._1_));
auto& header = compiler.compileAsPrompt(ast.for_("item", values).in(ast._(set1)));
finder.addPrompt(header);
auto addFact = [&](CellI& value) {
    auto& fact = ast.equal(ast.call(ast._(set2), "contains")(id.value, ast._(value)),
                           ast.true_());
    finder.addPrompt(compiler.compileAsPrompt(fact));
};
auto kind = ToolFinder::DescriptionKind::knowledge;
addFact(w._3_);
assert(finder.matchEntries(loop, kind)->empty());
addFact(w._1_);
auto result = finder.matchEntries(loop, kind);
assert(result->size() == 1);
assert(&(*result)[id.first][id.value][id.effect] == &header);
```

A `[3, 1]` fejléc csak akkor találat, ha a törzs a 3 és az 1 behelyettesítésével is illeszkedik. A külön regisztrált `[3]` fejléc már az első tény alapján találat. Az üres lista feltétele automatikusan teljesül, hiányzó fejléc esetén nincs találat.

Egy iteráción belül az összes alternatíva ugyanazt a `std::MatchFrame` sejtet látja. A `localScope` él a ciklus hatókörére mutat. A `localVars` indexben az `x` szimbóluma a kulcs, a hozzá tartozó érték a bejegyzett adatsejt. A keret az iteráció végén felszabadul. A találati listában a fejléc eredeti `ToolEntry` sejtje marad.

### Blokkok és árnyékolás a Match során

Folytassuk az előző példát. A külső ciklus a `[3, 1]` értékeket járja be. A belső ciklus saját `x` változója a 2 értéket kapja. A blokk utolsó feltételében az `x` ismét a külső változóra hivatkozik.

```cpp
auto& two = w.list(ast._(w._2_));
finder.addPrompt(compiler.compileAsPrompt(ast.for_("item", two).in(ast._(set2))));
auto contains = [&](CellI& value) -> Ast::Base& {
    return ast.equal(ast.call(ast._(set2), "contains")(id.value, value), ast.true_());
};
auto& x = ast.var_("x");
auto& inner = ast.for_(x).in(ast._(set2))(contains(x));
auto& nested = compiler.compileAsPrompt(
    ast.for_(x).in(ast._(set1))(ast.block(inner, contains(x))));

assert(finder.matchEntries(nested, kind)->empty());
addFact(w._2_);
auto nestedResult = finder.matchEntries(nested, kind);
assert(nestedResult->size() == 1);
assert(&(*nestedResult)[id.first][id.value][id.effect] == &header);
```

Minden külső értékhez teljesülnie kell a blokk összes feltételének. A belső ciklushoz elég egy teljesen illeszkedő regisztrált fejléc. Az illesztő a belső konténert és a fejlécben megadott értékeket a külső keretben oldja fel. A törzs már az új keretet használja. A `parent` éllel a külső szimbólumok kötései is elérhetők.

Önálló blokk vagy promptlista esetén a `matchEntries` az összes feltétel teljesülésekor adja vissza a megfelelő `ToolEntry` sejteket, a feltételek sorrendjében, ismétlés nélkül. A blokk első sikertelen feltételénél az eredmény üres. A `let_` kezdőértéke lehet konstans vagy már megkötött változó. Az illesztés nem hajt végre számítást a kezdőérték előállításához.

### Közös ismeretlen több feltételben

A következő lekérdezés olyan `X` értéket keres, amely mindkét halmazban szerepel a regisztrált tények szerint. A második halmazhoz már ismert az 1, a 2 és a 3. Az elsőhöz kezdetben csak a 4 tartozik, ezért nincs közös érték. A 2 felvétele után a két, 2-re vonatkozó tényt kapjuk vissza.

```cpp
Object unknown(w, std.Number, "X");
auto inFirst = [&](CellI& value) -> Ast::Base& {
    return ast.equal(ast.call(ast._(set1), "contains")(id.value, value), ast.true_());
};
auto& common = compiler.compileAsPrompt(ast.block(
    inFirst(ast.unknown_(unknown)), contains(ast.unknown_(unknown))));
finder.addPrompt(compiler.compileAsPrompt(inFirst(ast._(w._4_))));
assert(finder.matchEntries(common, kind)->empty());

auto& shared = compiler.compileAsPrompt(inFirst(ast._(w._2_)));
finder.addPrompt(shared);
auto both = finder.matchEntries(common, kind);
assert(both->size() == 2);
assert(&(*both)[id.first][id.value][id.effect] == &shared);
```

Az `unknown_(unknown)` két külön kifejezésben is ugyanazt az ismeretlent jelöli, mert a két `op::UnknownVar.value` él ugyanarra a sejtre mutat. Két azonos nevű, különálló sejt egymástól függetlenül köthető meg.

A kötés egy keresési ágon belül a teljes lekérdezésre érvényes, a `for` összes iterációjára is. A ciklusváltozó közben minden iterációban új értéket kaphat. A regisztrált helyettesítő minta önmagában nem ad értéket az ismeretlennek. A már megkötött értéket a `let_` és a ciklus fejléce is felhasználhatja. Az illesztés végén a keresés belső állapota megszűnik, a prompt változatlan marad.

## A MatchResult bejárása {#a-matchresult-bejarasa}

Hogyan ad két találat egyetlen megoldást? Az előző példában mindkét tény ugyanazt az `X = 2` kötést igazolja. A `match` egyetlen kereséssel adja vissza a két listát.

```cpp
auto match = finder.match(common);
assert(match.entries->size() == 2);
assert(match.results->size() == 1);

auto& solution = (*match.results)[id.first][id.value];
assert(&solution.__type__() == &std.MatchResult);
assert(&solution[id.input] == &common);
auto& binding = solution[id.bindings][id.first][id.value];
assert(&binding[id.key] == &unknown);
assert(&binding[id.value] == &w._2_);
assert(&solution[id.entries][id.first][id.value][id.effect] == &shared);
```

Minden `std::MatchResult` sejtnek három adatkapcsolata van.

| Él | Cél | Mit érdemes megnézni? |
| --- | --- | --- |
| `input` | `Cell` | Az eredeti lekérdezés, akár egy teljes blokk vagy ciklus. |
| `bindings` | `List<KVPair>` | A `key` arra a sejtre mutat, amelyre az `UnknownVar.value` is. A `value` a megtalált konkrét sejt. |
| `entries` | `List<ToolEntry>` | Az `effect` éleken érhetők el az igazoló tények. Ciklusnál az illeszkedő fejlécek szerepelnek a listában. |

A Tudás indexben az azonos kötéseket adó teljes illesztések közös eredménysejtbe kerülnek. Pontos egyezésnél vagy helyettesítő mintánál a kötéslista üres is lehet. Sikertelen kereséskor maga az eredménylista üres. A lokális változók az illesztőben maradnak. A Megoldók index keresése megtalálja a megoldót, futtatására ilyenkor nem kerül sor.

A `matchResults(query)` csak a megoldáslistát, a `matchEntries(query, kind)` a bejegyzések összesített listáját adja vissza. A megoldáslista birtokolja az eredménysejteket, a kötéseket tároló párokat és a listacsomópontokat. A lekérdezésnek, a hivatkozott sejteknek és a keresőnek az olvasás végéig élniük kell.

### Próbáld ki a laborban

1. A **ToolFinder → 16 oktatópélda** listából válaszd a **9. Három ismeretlen lánca** példát. Melyik A és B sorban közös az Y? Indítsd el a **Match** műveletet.
2. Válaszd az **X = 1 · Y = 5 · Z = 3** megoldást. Nyisd meg az Y sorában a `KVPair` sejtet. Kövesd a `value` élt az 5-ös számhoz. A **Logikai nézet** a két igazoló útvonalat mutatja.
3. Kattints a **Mind** gombra, majd nézd meg a másik megoldást is. Miért hiányzik mindkettőből a `B[8] = 9` tény? Az **Előtte** és az **Utána** gombbal összehasonlíthatod a kérdést és az eredményeket.
4. Hasonlítsd össze az 5., a 6. és a 16. példát. Az utolsóban a két kulcs azonos feliratú. Figyeld meg a különböző sejtazonosítókat.

Minden példa külön, csak olvasható keresőt kap az aktuális Worldben. A **Példány** listával térhetsz vissza a saját adataidhoz. A következő Serialize, Register vagy Match művelet lecseréli az előző kimeneti sejteket, így az ezekre mutató kitűzések is megszűnnek.

### Oktatópéldák szerkesztése az AST nézetben {#edit-lessons}

Nyisd meg az **AST / OP → AST → 16 oktatópélda** listát. A ToolFinder bemenete melletti **AST / OP** gombbal is ide jutsz. A **Szerkesztés** listában a kérdést és az egyes tényeket is kiválaszthatod. A gráf fölötti kifejezésben egy változóra, táblára vagy értékre kattintva rögtön a hozzá tartozó sejtet szerkesztheted.

- A **compileAsPrompt** a kiválasztott részt fordítja le. Az eredmény azonosítójára kattintva bejárhatod a lefordított sejteket. A példák lokális változói és ciklusai a prompt részei.
- A **Kérdés a ToolFinderbe** a kérdést fordítja le, majd megnyitja a Tudás fülön. Indítsd el a **Match** műveletet. Ha csak a kérdést írod át, az eredeti tényekkel kereshetsz. Ha tényt is módosítasz, a szerkesztő a példa összes tényét a módosításokkal együtt külön ToolFinderbe regisztrálja ugyanabban a Worldben.
- A módosított részt pont jelzi. Az **Eredeti** gomb a kiválasztott részt állítja vissza. Minden résznek saját visszavonási előzménye van a World újraépítéséig.

| Példa | Módosítás | Várt eredmény |
| --- | --- | --- |
| 12. | Az utolsó feltételt írd át `A[i] = 7` helyett `A[i] = 8` alakra. | `X = 3`. Nevezd át a `let` változóját is, és figyeld meg a hivatkozását az A táblában. |
| 13. | Az első tényben az `[1, 2]` listából töröld a második értéket. | Az `X = 3` és az `X = 5` is illeszkedik. Az eredeti példa továbbra is csak 5-öt ad. |
| 14. | A kérdésben az **Értéklista**, majd az **Érték** gombokkal add meg az 1-et és a 2-t. | Csak a teljes fejléc illeszkedik. A kifejezetten megadott `[]` üres fejlécet keres. Az összes fejléc kereséséhez töröld az egész listát. |
| 15. | Nevezd át a belső ciklusváltozót `j`-re. | A belső feltétel `B[j] = X` lesz. A külső `A[i] = X` marad. |
| 16. | A második X sorszámát állítsd ₂-ről ₁-re. | A közös ismeretlennek egyszerre kellene 5-nek és 7-nek lennie. Nincs megoldás. |

Új promptot a sejttípus menüjéből építhetsz. A **let · VarDecl** lokális változót deklarál, a **Var** hivatkozik rá, a **for · For** ciklust hoz létre. A fejlécnek lehet rendezett értéklistája törzs nélkül. A törzzsel rendelkező ciklusból az értéklista elhagyható. A **Table** az A és B tábla eredeti sejtjei közül választ.

### Saját oktatópélda mentése és betöltése {#my-lessons}

1. Nyisd meg az **AST / OP → AST → Saját példák → Új példa** menüt. Adj címet a példának. A mellette lévő mezőben megadhatod a feladat szövegét.
2. A kezdő kérdés `pixel.green = X`, az első tény `pixel.green = 5`. A **+ Tény** gombbal adj hozzá még egy tényt, és írd át az értékét 7-re. A **Szerkesztés** listában válthatsz a kérdés és a tények között. A kijelölt tényt másolhatod, előrébb hozhatod vagy törölheted.
3. Kattints a **Mentés** gombra. Töltsd újra az oldalt, majd a **Saját példák → Mentett példák** alatt nyisd meg a címet. A **Kérdés a ToolFinderbe → Match** két külön kötést ad, `X = 5` és `X = 7`. A **Tudás** fülön a tényekre kattintva megvizsgálhatod a sejteket.
4. Próbáld ki a **Saját példák → Másolat készítése** gombot a 15. oktatópéldán is. A másolat megőrzi a beágyazott ciklust és mindkét fejlécet. Módosítsd a belső ciklus változóját, majd mentsd el az új változatot.

**Hol marad meg a példa?** A Mentés az aktuális böngésző helyi tárába írja a címet, a feladatot, a kérdés AST-jét és az 1–16 tény rendezett listáját. Az újabb mentés ugyanazt a példát frissíti. A nem mentett vázlatok a World újraépítéséig érhetők el. A saját példa tényeit az AST nézetben módosíthatod. A keresés ugyanabban a Worldben, külön ToolFinderben fut.

**Átvitel másik gépre.** A **JSON** gomb letölti az aktuális példát. A **Saját példák → JSON betöltése** új vázlatként nyitja meg a fájlt. Kattints a **Mentés** gombra, ha a helyi tárban is meg szeretnéd őrizni. A fájl a ciklusok értéklistáit és az ismeretlenek sorszámát is tartalmazza. A program élő sejtazonosítói csak az aktuális Worldben érvényesek, ezért a szerkesztő betöltés után a kereséshez újra lefordítja a kifejezéseket. Ha a böngésző tiltja a helyi tárolást, a JSON-fájl akkor is használható.

[Vissza a Get példához](./index.md)
