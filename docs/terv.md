# Terv

## Cél

Wolfenstein 3D jellegű játék, amelyet egy ISOBUS ECU futtat. A bemenet AUX-N joystick vagy soft key, a megjelenítés egy Virtual Terminal. A játéklogika az ECU-é, a VT csak azt mutatja, amit az ECU kér.

## Miért Wolfenstein és nem Doom

- A pálya csempe-rács, egy lépés egy csempe, egy fordulás 90 fok. Így véges sok falrész létezik, és mind előre feltölthető.
- Teljes képkockák küldése nem járható: 320×200 képpont 8 biten 64 kB, ami 250 kbit/s-on több másodperc.

## Hogyan rajzol

- A pool minden lehetséges falrészt tartalmaz: szemközti és oldalsó falakat 4 csempe mélységig. Ez 44 Container, egyenként kitöltött sokszögekkel.
- A Containerek távolról közelre sorrendben vannak a poolban, ezért a közelebbi fal magától takarja a távolabbit.
- Lépésenként az ECU kiszámolja, mi látszik, és csak a különbséget küldi Hide/Show parancsokkal. A teljesen takart falakat nem mutatja meg.
- A teljes pool kb. 9,5 kB.

## Mi a szűk keresztmetszet

Nem a busz sávszélessége. Az AgIsoStack++ kliens minden parancs után megvárja a VT válaszát, ezért az oda-vissza utak száma számít. Az alappályán egy lépés átlagosan 9, legrosszabb esetben 15 Hide/Show parancs.

Emiatt a makrók hasznosak: egy Execute Macro egyetlen oda-vissza út, bármennyi parancs van benne.

## Makrók

| Makró | Mit csinál |
|---|---|
| `MACRO_INIT` | Mindent elrejt. Csatlakozáskor fut |
| `MACRO_FIRE_ON` | Torkolattűz és hang (Control Audio Signal) |
| `MACRO_FIRE_OFF` | Torkolattűz elrejtése 120 ms múlva |

## Eltérések az eredeti vázlattól

- **Nincs külön nézet a négy égtájra és nincs `M_TURN_*` makró.** Ugyanaz a 44 falrész szolgál ki minden irányt, a fordulás is csak egy új láthatósági lista.
- **Nincs takaró kép.** Lépésenként kevés parancs megy ki. Ha a VT-n zavaró a részleges frissítés, ez az első, amit érdemes visszahozni.
- **Sokszögek vannak textúrák helyett.** Kicsi a pool, és a VT méretéhez torzítás nélkül skálázható. A téglamintát is sokszögek adják.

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

- Csak az egyenesen előttünk, legfeljebb 3 csempére álló ellenség látszik. Oldalról is lőhet, mielőtt meglátnánk.
- Az ellenségek nem mozognak.
- Négy csempénél távolabb minden sötét.
- Az AUX-N hozzárendelést a játék nem jegyzi meg újraindítás után.

## Következő lépések

1. Próba AUX-N joystickkal.
2. A joystick → ECU → VT késleltetés mérése.
3. Oldalt álló és mozgó ellenségek, ajtók, lőszer és életerő a pályán.
4. Futtatás ESP32-n.
