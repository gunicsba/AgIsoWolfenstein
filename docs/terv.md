# Terv

## Cél

Wolfenstein 3D jellegű játék, amelyet egy ISOBUS ECU futtat. A bemenet AUX-N joystick vagy soft key, a megjelenítés egy Virtual Terminal. A játéklogika az ECU-é, a VT csak azt mutatja, amit az ECU kér.

## Miért Wolfenstein és nem Doom

- A pálya csempe-rács, egy lépés egy csempe, egy fordulás 30 fok. Így véges sok falrész létezik, és mind előre feltölthető.
- Teljes képkockák küldése nem járható: 320×200 képpont 8 biten 64 kB, ami 250 kbit/s-on több másodperc.

## Hogyan rajzol

- A poolban minden falról és ellenségről van egy rajz (Container), minden lehetséges relatív helyről nézve, kb. 7 csempe távolságig.
- A kép két keretből áll. Egy keret 40 Object Pointer, a legtávolabbi elöl, ezért a közelebbi fal magától takarja a távolabbit.
- Az ECU kiszámolja, mi látszik, és a rejtett keret mutatóit állítja át. Ha kész, egyetlen parancs cseréli meg a két keretet, így félkész kép sosem látszik.
- Egy nézet átlagosan 8, legfeljebb 20 rajz. Csak a megváltozott mutatók mennek ki.

## Animáció

- Egy lépés három kép: egyharmad, kétharmad, megérkezés. A ferde lépés négy kép, és egy-egy kép tovább látszik, mert az út is 2,2-szer hosszabb.
- Egy fordulás 30 fok, két képben. Három gombnyomás a derékszög.
- A ferde irányokban a lépés lóugrás: kettőt előre, egyet oldalra. Ha fal van az útban, csak a szomszéd csempére lép, köztes kép nélkül.
- Lépés közben csak az utolsó gombnyomás várakozik, és 200 ms után elévül. Így a játékos hamar megáll.
- A hátralépés és a balra fordulás ugyanezek a képek visszafelé.
- Álló helyzetben az ECU előre elkészíti az előrelépés első képét, így az azonnal megjelenhet.
- A következő kép akkor jön, ha a VT visszaigazolta az előzőt, és eltelt legalább 80 ms.

## Mi a szűk keresztmetszet

- Az AgIsoStack++ kliens minden parancs után megvárja a VT válaszát, ezért az oda-vissza utak száma számít, nem a sávszélesség.
- Az AgIsoVirtualTerminal minden változásnál újraépíti a képernyőt, a rejtett objektumokkal együtt. Ezért vannak Object Pointerek a sok rejtett Container helyett.
- A pool kb. 825 kB. Az első feltöltés ezért hosszabb, utána a VT a mentett változatot tölti be.

## Falak és képek

- A téglaminta minden távolságban ugyanaz.
- A képek helyét a fal koordinátája és oldala dönti el, így egy fal mindig ugyanúgy néz ki.
- Arra a falra, amelyikre merőlegesen nézünk, soha nem kerül kép. Ebből látni, hogy szemben állunk vele.

## Célzás

- A lövés a legközelebbi látható ellenséget találja el, aki a nézési iránytól legfeljebb 16 fokra van, vagy közel áll és legfeljebb fél csempével tér el.
- 30 fokos fordulásokkal így minden látható ellenség eltalálható.

## Utánpótlás

- Étel: +15 lőszer, legfeljebb 99. Ital: +30 életerő, legfeljebb 100. Aki tele van, az nem veszi fel.
- Az ellenségek és az utánpótlás alakjai méretenként egyszer vannak a poolban, a rajzok csak elhelyezik őket.

## Témák

- Három téma van: madárijesztők puskával, zöld szőrmók hógolyóval, vagy a szervizes villáskulccsal. A szervizesek overallja véletlenszerűen zöld, kék, piros, sárga, fekete vagy fehér. A Mode gomb vált, a választást a `theme.txt` őrzi.
- Minden ellenségrajz után közvetlenül a másik téma rajza következik, ezért a váltás csak eggyel nagyobb azonosító.
- A hátteret, a fegyvert és a lövést egy-egy Object Pointer váltja. A hógolyó három képben repül el.

## Találatjelzés

Piros sáv azon az oldalon, ahonnan a lövés jött, és két sípolás. Alarm Mask azért nem lett, mert az eltakarná a játékot épp akkor, amikor lőnek ránk.

## A nyitott kérdések válaszai

Az AgIsoVirtualTerminal és az AgIsoStack++ kódja alapján (2026 december):

- **VT-verzió:** beállítható, 2-től 6-ig.
- **Pool-méret:** az AgIsoVirtualTerminal nem korlátozza, a memória-lekérdezésre mindig igennel felel. Más VT-knél ez szűkebb lehet.
- **Execute Macro:** nem használjuk, mert csak a 4-es VT-verziótól létezik (F.48). A régebbi terminál nem válaszol rá, és ilyenkor a stack 1,5 másodpercig semmit sem küld.
- **Színpaletta:** a Colour Map objektum támogatott. A játék a szabványos palettát használja.
- **Graphics Context:** az AgIsoVirtualTerminal nem hirdeti támogatottként, ezért közvetlen rajzolásra nem lehet építeni.
- **Makró-méret:** a hossz 16 bites, tehát legfeljebb 65535 bájt. Egy Hide/Show 8 bájt. Egymásba legfeljebb 16 makró ágyazható.
- **AUX-N:** a joystick (AgIsoAuxInputs) saját poolt tölt fel, a VT hozzárendelő képernyője köti össze a játék funkcióival, az állapotát pedig a kliens `AuxiliaryFunctionEvent` eseménye adja át. A hozzárendelő képernyő az AgIsoVirtualTerminal #286-os, még nyitott PR-jében van.

## Ismert korlátok

- Az ellenség bármilyen irányból lő, ha rálát a játékosra, legfeljebb 4,5 csempéről.
- Az ellenségek nem mozognak.
- Kb. 7 csempénél távolabb minden sötét.
- Az AUX-N hozzárendelést a játék nem jegyzi meg újraindítás után.

## Következő lépések

1. Próba AUX-N joystickkal.
2. A joystick → ECU → VT késleltetés mérése.
3. Mozgó ellenségek, ajtók, lőszer és életerő a pályán.
4. Futtatás ESP32-n.
