# InfoCell a böngészőben

A két önálló belépési pont a `doc/OpActivator.hu.html` és a `doc/OpActivator.en.html`. Nyisd meg valamelyiket egy modern, WebAssembly-t és Web Workert támogató böngészőben. A fejléc EN vagy HU gombja a fájl megnyitása után is vált nyelvet. A futtatás és a JSON-fájlok beolvasása helyben történik.

## Első próbák

1. A Get példán nyomd meg a **Lépés** gombot. A kék keret a következő aktiválandó sejtet mutatja. Öt lépés után a Get saját `value` éle ugyanarra az 1-es számra mutat, mint a csúcs1 érték éle.
2. Válaszd a **RecursiveCall** példát. A **Keretlépés** a következő hívásnál vagy visszatérésnél áll meg. Öt hívás után a **Veremgráf** hat keretet mutat. A dupla háromszög a végéig futtat. Az 5 faktoriálisa 120. A **17 teszt** az eredeti C++ TestLib fordított metódusát ellenőrzi.
3. Saját függvényhez válassz egy Function sejtet, hozz létre vermet a tulajdonságoknál, és kérd a bemenet beolvasását is. A létrejövő utolsó Get sejtre kösd a Return `result` élét. A Function `op` éle mutasson a Return sejtre. Ugyanezt kézzel is felépítheted ListNode, StackFrame és Index sejtekből.
4. A **Sejtböngésző** az összes élő C++ sejtet listázza. Kereshetsz címke, típus, #azonosító és 0x kezdetű WASM-memóriacím alapján. Mind az él kulcsa, mind a célja megnyitható. A „Külső hivatkozás nélkül” szűrő a más sejtektől érkező típus-, kulcs- és célhivatkozásokat számolja. A „Csak típuséllel” a kimenő élek alapján szűr. A **Stabilitásteszt** két teljes beolvasást hasonlít össze további utasítás nélkül.
5. Az **ARC-AGI** gombnál válaszd a mintát vagy tölts be egy vagy több JSON-fájlt. Egyedi feladat, azonosító szerint rendezett challenges csomag és külön solutions fájl is használható. A megoldást az azonosító és a teszt sorszáma társítja. Egyedi fájlnál a fájlnév kiterjesztés nélküli része az azonosító. A teszt kimenete elhagyható. A megadott eredményt a **Megoldás** gomb fedi fel. A pixelre kattintva az adott hibrid sejt színe, koordinátái és szomszédai látszanak.
6. Az automatikus futás megállítható. A környíl az aktiválás előtti szerkesztett gráfot állítja vissza. A Ctrl+Z a szerkesztésre vonatkozik. A fájlmenü az aktiválás előtti programot exportálja JSON-ként.

## AST és OP bevitele

Az **AST / OP** gomb a főgráf fölött és a ToolFinder bemeneténél is elérhető. A két fülnek külön vázlata és visszavonási előzménye van. Az **Új** üres gyökeret ad. A **Minták** listában a főgráf teljes primitív kifejezései is megjelennek. A ToolFinderből érkezve a **Bemenet másolása** a kiválasztott kifejezést hozza át. Az eszközleírás paraméterei ilyenkor ismeretlenek lesznek.

- A színes fejlécre kattintva név szerint kereshetsz a típusok között. Az OP nézet a főgráf színeit és ikonjait használja. Az értéket a sejtbe írd be. A mínusz és a plusz összecsukja és kinyitja az ágat. A kijelölt részfa köré új műveletet építhetsz, a **Kiemelés** az egyik gyereket teszi a helyére. A **Csere** felcseréli a két bemenetet. A **Block** utasításai hozzáadhatók, rendezhetők és eltávolíthatók. A Ctrl+Z és Ctrl+Y a szerkesztést vonja vissza vagy ismétli meg.
- Az **AST létrehozása** létrehozza az AST-sejteket a Worldben. A **compile** az önálló utasításokat a `studio` könyvtár új függvényében fordítja le. Az azonos nevű `Parameter` előfordulások ugyanazt a `Cell` paramétert használják. A **Block · If · Erase** minta fordítása után a veremhez vezető `Get` láncok külön kinyithatók. A **compileAsPrompt** kifejezést fordít, és `UnknownVar` is szerepelhet benne. Mindkét gomb közvetlenül használható az AST előzetes létrehozása nélkül is.
- Az OP fül a fordítás után a tényleges OP-gráf szerkeszthető vetületét mutatja. Az **OP létrehozása** közvetlenül hoz létre sejteket. A primitív műveleteknél az AST hívás paramétereit és az OP bemeneteit a StdLib `memberMapping` táblája kapcsolja össze. A **Reference** a főgráf egy meglévő adatsejtjére mutat. A `Key` név alapján a World közös kulcsát választja ki.
- Az eredmény azonosítóival megnyithatod a sejteket a **Sejtböngészőben**. A létrehozott AST és OP gyökeréről az **AST / OP** gombbal visszatérhetsz a szerkesztéshez. A módosított változat új sejteket kap, a korábban regisztrált bemenet érvényes marad.
- Próbáld ki az `1 + 2` mintát. Fordítás után a **Főgráfra** gombbal a létrejött OP-t ugyanabban a Worldben aktiválhatod és léptetheted. Az **Élő OP** sorban az azonosítóra kattintva megnyithatod a sejtet a böngészőben. A saját ToolFinderek, regisztrációk és vázlatok megmaradnak.
- Az élő nézetben a gráf szerkezete csak olvasható. A futtatás módosíthatja a programmal közös adatsejteket. A **Vissza a programhoz** megőrzi a befejezett futás hatását. Az **Aktiválás visszaállítása** (R) visszavonja a legutóbbi futást. Megszakított hívásnál a beágyazott veremkereteket is felszabadítja.
- Ha a program részeként szeretnéd szerkeszteni a sejteket, válaszd a **Másolat… → Hozzáadás** műveletet. Megerősítés után új World indul, a vázlatok és a saját ToolFinderek megszűnnek.
- A **ToolFinder** gomb ugyanabban a Worldben választja ki a létrehozott primitív kifejezést. A **Tudás** fülön regisztráld a `pixel.green = 5` állítást. Az AST fülön válaszd a `pixel.green = X` mintát, majd a **compileAsPrompt** és a **ToolFinder** gombot. A **Match** megmutatja a korábbi bejegyzést.

A szerkesztő a primitív műveleteket, a konstansokat, a paramétereket, az ismeretleneket, valamint a `Block`, `If`, `While` és `Return` szerkezeteket kezeli. Az AST legfeljebb 256 csomópontból és 32 szintből állhat. Az OP határa 2304 csomópont és 40 szint, hogy a paraméterekből generált műveletek is elférjenek. Az egész számok 32 bitesek. A kulcsok és paraméternevek karakterkészletét a World határozza meg.

### Az Index::remove szerkesztése

1. Az **AST → Minták** listában válaszd az **Index::remove(key: Cell)** függvényt. Üres fából is indulhatsz a **Function** típussal. A függvény az Index saját példányán dolgozik. A paraméter nevének átírása a törzsben lévő hivatkozásokat is frissíti.
2. A `SampleASTs.svg` rajzon a `struct` mező és a `hasSlot`, `removeSlot` metódusok szerepelnek. A jelenlegi StdLibben a `Member` a `self.__type__` sejtre mutat. A blokk első utasítása `If(Not(self.__type__.hasMember(key)), Return())`. Ezt az `Erase(self, key)`, majd a `self.__type__.removeMember(key)` hívás követi.
3. A **compile** a saját metódusdeklarációt fordítja le, a beépített Index metódusai érintetlenek maradnak. Az **OP** fülön a `Function` törzsét, a két `Call` paramétereit és a `Get` láncokat láthatod. A felső sorban egy utasításra kattintva rögtön a hozzá tartozó sejthez ugorhatsz. A futtatás előtt válassz próbakulcsot. Az `other` név a megmaradó ellenőrző bejegyzésé.
4. A **Főgráfra** az eredeti függvényhez hoz létre veremkeretet és valódi StdLib Indexet. A keretben és az Indexben ugyanaz a kulcssejt szerepel. A **Lépés** egyetlen átmenetet mutat. A **Keretlépés** a következő hívásnál vagy visszatérésnél áll meg. A **Teljes gráf** az összes operandust megmutatja. Futtatás után a főgráf jelzi, hogy törlődött-e a kulcs. Hiányzó kulcs esetén a `Return` miatt az utolsó két utasítás kimarad.

### Élő sejtek a főgráfon

A **Kitűzés** megtartja az éppen futó Worldöt. A sejtböngészőből, a ToolFinder élő nézetéből, az ARC feladatból, a veremkeretből és az AST eredményéből is elérhető. A program meglévő sejtjét kijelöli, a többi élő sejtet csak olvasható kártyán jeleníti meg. A tulajdonságoknál egy kulcsra vagy célra kattintva azt is kitűzheted. A **Kitűzés levétele** csak a kártyát távolítja el. A kitűzések nem kerülnek a mentett programba, és a World újraépítésekor megszűnnek.

## ToolFinder

A **ToolFinder** gomb az AST / OP mellett nyitja meg a kereső gráfját. A **Példány** listában válassz könyvtári keresőt, vagy hozz létre sajátot az **Új üres ToolFinder** gombbal. Mindegyik példányhoz saját eszközlista és négy külön index tartozik. A saját keresők a párbeszédablak bezárásakor megmaradnak. Az élő OP futtatása és visszaállítása megőrzi a saját keresőket. A szerkeszthető program átépítése, annak visszaállítása vagy másik ARC-feladat betöltése új Worldöt indít, ekkor a saját keresők megszűnnek.

- A **Logikai nézet** az éppen kiválasztott indexet mutatja. A pluszjellel kinyithatod az ágakat. Az egymást követő, elágazás nélküli kulcselemek közös kártyán jelennek meg. A zöld kártya regisztrált bejegyzést jelöl. Kattints rá a teljes kulcs és a `ToolEntry` megtekintéséhez. A kulcs bármelyik elemével a hozzá tartozó csomópontra léphetsz.
- A **Részletes sejtnézet** ugyanannak a csomópontnak a tényleges éleit mutatja. Kattints a gráf fölött a **ToolFinder** feliratra a teljes keresőhöz, az index nevére a **TrieMap** sejtjéhez vagy a **rootNode** feliratra a gyökérhez. Az él kulcsa és célsejtje külön is megnyitható. Egy bejegyzésnél a `data → value → key` útvonalon találod az eltárolt kulcslistát, a `data → value → value` útvonalon pedig a `ToolEntry` sejtet.

### Serialize, Register és Match

1. Nyiss egy üres keresőt. A **Következmények** fülön válaszd az `op::Set` leírását. A **Serialize** megmutatja a kulcsot alkotó sejtek sorrendjét. A **Kulcs** feliratra kattintva magát a létrehozott listát is bejárhatod.
2. A **Register** felveszi a kiválasztott eszközt az összes következményével és önépítőjével. Egy már regisztrált eszköz ismételt felvétele nem hoz létre másolatot. Az **Előtte** és **Utána** gombbal összehasonlíthatod a két állapotot. Az előző gráf csak olvasható, a váltás nem vonja vissza a műveletet.
3. Válaszd a `pixel.green = 5` példát, majd nyomd meg a **Match** gombot. A találat az `op::Set` bejegyzése. Kattints a találatra az útvonal és az építők megtekintéséhez. Az illesztés nem aktiválja az eszközt, a pixel változatlan marad.

A **Tudás** fülön regisztráld külön a `pixel.green = 5` és a `pixel.green = 7` állítást. A `pixel.green = X` lekérdezés mindkét bejegyzést megtalálja. A **Megoldók** fülön a **Register** a keresőben lévő eszközökből állít elő megoldókat. A `std.toolFinder` példányon ezt az `X + 2 = 5` egyenlettel próbálhatod ki.

A **Bemenet** mellett a kocka ikonnal megnyithatod a bemeneti sejtet. A legördülő listában az adott indexhez tartozó eszközleírások, példák, saját AST / OP bemenetek és a szerkesztett program teljes, legfeljebb 128 elemből álló primitív kifejezései közül választhatsz. A kereső mindig a legutóbbi művelet két állapotát őrzi. Másik bemenet vagy példány választásakor, illetve a World gráfjának újabb beolvasásakor az összehasonlítás lezárul.

### A 16 oktatópélda és a megoldások

Válassz példát a **ToolFinder** felső sorában. A tényekre kattintva még a keresés előtt bejárhatod a bemeneteket. Tippeld meg az eredményt, majd kattints a **Match** gombra. A kérdés helyén megjelenik a magyarázat. A **Következő** gombbal folytathatod a sorozatot.

| Példák | Mit figyelj meg? |
| --- | --- |
| 1–4 | Egy vagy több konkrét érték, pontos egyezés, hiányzó tény. A 3. példában üres a kötéslista, a 4.-ben üres a megoldáslista. |
| 5–8 | Két feltétel közös X-e, ellentmondás, összetartozó kulcs és érték, azonos ismeretlen két helyen. |
| 9–12 | Három ismeretlen összekapcsolása, szűrés, helyettesítő minta és egy lokális változó kezdőértéke. |
| 13–16 | Az összes iterációra érvényes kötés, két fejléc, árnyékolás és két azonos nevű, különböző sejt. |

A **Találatok** lista az összes érintett `ToolEntry` sejtet tartalmazza. A **Megoldások** sorban egy értékcsoportra kattintva a `MatchResult` sejt nyílik meg. Az `input` az eredeti lekérdezés. A `bindings → first → value` útvonalon egy `KVPair` sejthez jutsz, amelyben a `key` az ismeretlen azonosítósejtje, a `value` a konkrét érték. Az `entries` az adott megoldáshoz tartozó bejegyzések listája. A **Logikai nézet** kiemeli az igazoló ágakat, a **Mind** visszaállítja az összes találatot. A következő művelet lecseréli a kimeneti sejteket.

### Oktatópéldák szerkesztése az AST nézetben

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

### Saját oktatópélda mentése és betöltése

1. Nyisd meg az **AST / OP → AST → Saját példák → Új példa** menüt. Adj címet a példának. A mellette lévő mezőben megadhatod a feladat szövegét.
2. A kezdő kérdés `pixel.green = X`, az első tény `pixel.green = 5`. A **+ Tény** gombbal adj hozzá még egy tényt, és írd át az értékét 7-re. A **Szerkesztés** listában válthatsz a kérdés és a tények között. A kijelölt tényt másolhatod, előrébb hozhatod vagy törölheted.
3. Kattints a **Mentés** gombra. Töltsd újra az oldalt, majd a **Saját példák → Mentett példák** alatt nyisd meg a címet. A **Kérdés a ToolFinderbe → Match** két külön kötést ad, `X = 5` és `X = 7`. A **Tudás** fülön a tényekre kattintva megvizsgálhatod a sejteket.
4. Próbáld ki a **Saját példák → Másolat készítése** gombot a 15. oktatópéldán is. A másolat megőrzi a beágyazott ciklust és mindkét fejlécet. Módosítsd a belső ciklus változóját, majd mentsd el az új változatot.

**Hol marad meg a példa?** A Mentés az aktuális böngésző helyi tárába írja a címet, a feladatot, a kérdés AST-jét és az 1–16 tény rendezett listáját. Az újabb mentés ugyanazt a példát frissíti. A nem mentett vázlatok a World újraépítéséig érhetők el. A saját példa tényeit az AST nézetben módosíthatod. A keresés ugyanabban a Worldben, külön ToolFinderben fut.

**Átvitel másik gépre.** A **JSON** gomb letölti az aktuális példát. A **Saját példák → JSON betöltése** új vázlatként nyitja meg a fájlt. Kattints a **Mentés** gombra, ha a helyi tárban is meg szeretnéd őrizni. A fájl a ciklusok értéklistáit és az ismeretlenek sorszámát is tartalmazza. A program élő sejtazonosítói csak az aktuális Worldben érvényesek, ezért a szerkesztő betöltés után a kereséshez újra lefordítja a kifejezéseket. Ha a böngésző tiltja a helyi tárolást, a JSON-fájl akkor is használható.

## Futtatási modell

- Az Emscripten által előállított motor és az Embind híd egy külön Workerben él. Az `OpActivator::activate()` a `step()` metódust ismétli. A kezelőfelület ugyanezt a metódust használja. A gyorsfuttatás a következő megálláskor készít teljes pillanatképet.
- Az `INFOCELL_GRAPH` fordítási kapcsolóval a `CellRegistry` az összes élő CellI példányt követi a konstruktoroktól a destruktorig. A nullás azonosító üres hivatkozás. Egy Worldön belül egy felszabadult cím új példánya új azonosítót kap. A szerkesztő 0x kezdetű azonosítói a JSON-fájlhoz tartoznak. A valódi WASM-címet a sejtböngésző külön jelzi.
- A pillanatkép a `__type__` élből és a `membersList()` kulcsai alapján, `has()` szűréssel készül. A CellI interfész nem kapott élbejáró metódust. A kísérleti ActivationPointer belső mutatói kimaradnak. Az első olvasáskor létrejövő segédsejtek miatt a bejárás stabilizálódásig ismétlődik. A `src/wasm/Snapshot.h` dokumentálja a tömb formátumát.
- A JavaScript a teljes pillanatképet megkapja. A vásznon az épített program, a veremnézetben annak veremútvonalai látszanak. A különleges típusnézetek a `web/views.js` fájlban regisztrálhatók a `registerView` függvénnyel. Más típusokhoz a típus saját taglistája alapján készül nézet.
- Az élő OP megnyitása, aktiválása, visszaállítása és bezárása ugyanazt a Workert használja. A szerkeszthető program átépítése vagy ARC-feladat váltása új Worldöt indít, így a futásidejű azonosítók csak az adott munkamenetben érvényesek. A betöltött ARC-csomag a böngészőben marad, és egyszerre a kiválasztott feladat kerül az `infocell::arc::TaskSet` objektumba. A felület a rácsokat megjeleníti és vizsgálhatóvá teszi. Automatikus feladatmegoldás nincs benne.
- A szerkesztő határa 500 felvett sejt, 64 egymásba ágyazott hívás és aktiválásonként 20 000 lépés. A programgráf módosítása futás közben zárolt. A szerkesztő által kínált Delete a New művelettel létrehozott objektumokat törölheti. A teljes pillanatkép mérete már a kezdőpéldánál is nagyjából 19 MB, ezért a lépésenkénti lejátszás tényleges sebessége a géptől függ.

## Fordítás a projekt gyökeréből

A tesztelt változat Emscripten 4.0.10-et, C++20-at, legalább 3.27-es CMake-et, Ninját és Python 3-at használ. Az emsdk környezet aktiválása után futtasd a következő parancsokat.

```sh
emcmake cmake -S web -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG"
cmake --build build-wasm -j 2
python3 web/build.py build-wasm
```

A generátor a Worker kódját, a WASM binárist, az aktuális OpActivator.cc műveleteit és a nyelvváltót mindkét HTML-be beágyazza. A webes CMake-cél önálló, a natív alkalmazás Conan-konfigurációját nem igényli. A CMake a fmt, nlohmann/json és utf8cpp megadott verzióját használja. A forráscsomagban ezek a third_party könyvtárban is megtalálhatók. A webes cél az ARC adatmodelljét és a World inicializálásához szükséges könyvtárakat fordítja. A terminálos felület, a teljes ARC-megoldó és a ToolFinder induláskori feltérképezése kimarad.

## Ellenőrzés

```sh
cmake -S web -B build-native -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG"
cmake --build build-native -j 2
node web/test.cjs build-wasm build-native/infocell
python3 web/browser_test.py
```

A Node-teszt a natív eredményeket is ellenőrzi, ha megadod a második útvonalat. Összeveti az activate és a step eredményeit és lépésszámát, tízszer újraaktiválja a szerkesztett rekurzív programot teljes gráffrissítéssel, és ellenőrzi az ARC-rács kapcsolatait. A C++ próba a cím újrafelhasználását, a névtelen kulcsot, az árva sejtet, a megosztott célt, a ciklust, az Index módosítását és a hibrid konténereket is vizsgálja. A böngészőteszt Python Playwrightot és Chromiumot igényel, és hálózat nélküli böngészőben nyitja meg a generált HTML tartalmát.
