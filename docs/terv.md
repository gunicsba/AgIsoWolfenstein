# Terv

## Cél

Wolfenstein 3D jellegű játék, amelyet egy ISOBUS ECU futtat. A bemenet AUX-N joystick vagy soft key, a megjelenítés egy Virtual Terminal. A játéklogika az ECU-é, a VT csak azt mutatja, amit az ECU kér.

## Miért Wolfenstein és nem Doom

- A pálya csempe-rács, egy lépés egy csempe, egy fordulás 90 fok. Így véges sok falrész létezik, és mind előre feltölthető.
- Teljes képkockák küldése nem járható: 320×200 képpont 8 biten 64 kB, ami 250 kbit/s-on több másodperc.

## Hogyan rajzol

- A poolban minden falról és ellenségről van egy rajz (Container), minden lehetséges relatív helyről nézve, kb. 7 csempe távolságig.
- A kép két keretből áll. Egy keret 40 Object Pointer, a legtávolabbi elöl, ezért a közelebbi fal magától takarja a távolabbit.
- Az ECU kiszámolja, mi látszik, és a rejtett keret mutatóit állítja át. Ha kész, egyetlen parancs cseréli meg a két keretet, így félkész kép sosem látszik.
- Egy nézet átlagosan 8, legfeljebb 20 rajz. Csak a megváltozott mutatók mennek ki.

## Animáció

- Egy lépés három kép: egyharmad, kétharmad, megérkezés.
- Egy fordulás három kép: 30, 60 és 90 fok.
- A hátralépés és a balra fordulás ugyanezek a képek visszafelé.
- Álló helyzetben az ECU előre elkészíti az előrelépés első képét, így az azonnal megjelenhet.
- A következő kép akkor jön, ha a VT visszaigazolta az előzőt, és eltelt legalább 80 ms.

## Mi a szűk keresztmetszet

- Az AgIsoStack++ kliens minden parancs után megvárja a VT válaszát, ezért az oda-vissza utak száma számít, nem a sávszélesség.
- Az AgIsoVirtualTerminal minden változásnál újraépíti a képernyőt, a rejtett objektumokkal együtt. Ezért vannak Object Pointerek a sok rejtett Container helyett.
- A pool kb. 210 kB. Az első feltöltés ezért hosszabb, utána a VT a mentett változatot tölti be.

## Falak és képek

- A téglaminta minden távolságban ugyanaz.
- A képek helyét a fal koordinátája és oldala dönti el, így egy fal mindig ugyanúgy néz ki.
- Kép csak a játékostól balra és jobbra eső falon látszik, a szemköztin soha. Ebből látni, hogy előre vagy oldalra nézünk.

## Találatjelzés

Piros sáv azon az oldalon, ahonnan a lövés jött, és két sípolás, egyetlen makróval. Alarm Mask azért nem lett, mert az eltakarná a játékot épp akkor, amikor lőnek ránk.

## A nyitott kérdések válaszai

Az AgIsoVirtualTerminal és az AgIsoStack++ kódja alapján (2026 december):

- **VT-verzió:** beállítható, 2-től 6-ig.
- **Pool-méret:** az AgIsoVirtualTerminal nem korlátozza, a memória-lekérdezésre mindig igennel felel. Más VT-knél ez szűkebb lehet.
- **Hide/Show és Execute Macro:** mindkettő támogatott, makróban is.
- **Színpaletta:** a Colour Map objektum támogatott. A játék a szabványos palettát használja.
- **Graphics Context:** az AgIsoVirtualTerminal nem hirdeti támogatottként, ezért közvetlen rajzolásra nem lehet építeni.
- **Makró-méret:** a hossz 16 bites, tehát legfeljebb 65535 bájt. Egy Hide/Show 8 bájt. Egymásba legfeljebb 16 makró ágyazható.
- **AUX-N:** a joystick (AgIsoAuxInputs) saját poolt tölt fel, a VT hozzárendelő képernyője köti össze a játék funkcióival, az állapotát pedig a kliens `AuxiliaryFunctionEvent` eseménye adja át. A hozzárendelő képernyő az AgIsoVirtualTerminal #286-os, még nyitott PR-jében van.

## Ismert korlátok

- Az ellenség csak egyenes vonalban lő, legfeljebb 4 csempéről.
- Az ellenségek nem mozognak.
- Kb. 7 csempénél távolabb minden sötét.
- Az AUX-N hozzárendelést a játék nem jegyzi meg újraindítás után.

## Következő lépések

1. Próba AUX-N joystickkal.
2. A joystick → ECU → VT késleltetés mérése.
3. Mozgó ellenségek, ajtók, lőszer és életerő a pályán.
4. Futtatás ESP32-n.
