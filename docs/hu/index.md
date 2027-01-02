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

## Milyen értéket kaphat X?

Nyisd meg a **ToolFinder → 16 oktatópélda** listát, és válaszd a 2. példát. Kattints a **Match** gombra, majd az **X = 5** vagy az **X = 7** megoldásra. A gráfon megnézheted a kiválasztott megoldást és az azt igazoló tényt. Az 5. példában két ténynek kell ugyanazt az értéket igazolnia. [Kövesd a kötéseket a gráfon](./recursion.md#a-matchresult-bejarasa).

[Mind a 16 példát szerkesztheted az AST nézetben](./recursion.md#edit-lessons), majd kipróbálhatod a saját kérdéseidet és tényeidet. [Saját példát is menthetsz és betölthetsz](./recursion.md#my-lessons).

## Get kifejezés szerkesztése

Nyisd meg a gráf feletti **AST / OP** szerkesztőt. A kezdő fa a `pixel.green = 5` kifejezést mutatja. Írd át a számot, majd kattints a **compileAsPrompt** gombra. Az OP fülön megjelenik az `op::Equal` sejt, amelynek `lhs` bemenete az `op::Get` sejtre mutat. A **ToolFinder** gombbal ezt a kifejezést adhatod át bemenetként.

### Az Index::remove léptetése

1. Az **AST → Minták** listában válaszd az **Index::remove(key: Cell)** függvényt. Átírhatod a fejlécét és a blokk három utasítását. A `SampleASTs.svg` két metódusának mai neve `hasMember` és `removeMember`. Mindkettőt a `self.__type__` sejten hívjuk meg.
2. Kattints a **compile** gombra. Az **OP** fülön megjelenik a lefordított függvény. Kattints egy utasításra a gráf fölött, hogy a megfelelő sejthez ugorj. Nyisd ki az egyik összecsukott `Get` ágat, és kövesd a veremkereten át vezető útvonalat. A színes fejlécre kattintva név szerint is kereshetsz műveletet.
3. Válassz próbakulcsot, és állítsd be, hogy szerepeljen-e az Indexben. A **Főgráfra** gomb az eredeti függvényt nyitja meg ugyanabban a Worldben. Az **Élő OP** sorban a lefordított törzs azonosítója látszik. Próbáld ki a **Lépés**, a **Keretlépés** és a **Futtatás a végéig** gombokat. A meglévő kulcs az Indexből és a típusleírásból is eltűnik. Hiányzó kulcsnál a függvény azonnal visszatér. Az `other → 7` bejegyzés mindkét esetben megmarad.
4. Az **Aktiválás visszaállítása** (R) az utolsó indítás előtti állapothoz visz vissza, akár egy hívás közepén is. A **Vissza a programhoz** gombbal futás vagy visszaállítás után visszatérhetsz a szerkesztőbe. A saját ToolFinderek és regisztrációik megmaradnak.

Az élő nézetben a gráf szerkezete csak olvasható. A megosztott adatokat a futó OP módosíthatja. Szerkeszthető példányhoz a külön **Másolat… → Hozzáadás** műveletet válaszd. Ez új Worldöt indít, és törli a saját ToolFindereket.

A **Kitűzés** gombbal a sejtböngészőből, a ToolFinderből vagy az ARC nézetből élő sejtet tehetsz a főgráfra. A tulajdonságoknál egy kulcsra vagy célra kattintva tovább követheted az éleket. A kitűzött sejtek az adott Worldben láthatók, csak olvashatók és kimaradnak a mentett programból.

Következő példa → [Függvényhívás és verem](./call.md)
