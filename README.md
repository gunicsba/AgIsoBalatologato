# Bálatologató

*A bale-pushing puzzle that runs as an ISOBUS ECU and is drawn by a Virtual Terminal. Push every bale onto a red dot with the tractor. For a virtual or test bus only, don't connect it to a tractor. The object pool is drawn by the program at start, from the maps in `levels.txt`. The screens are in Hungarian.*

Raktáros jellegű kirakós ISOBUS Virtual Terminalra: a traktorral a bálákat a piros pontokra kell tolni. Húzni nem lehet, és egyszerre csak egy bála mozdul.

> Csak virtuális vagy próbabuszra. Traktorra ne kösd.

![Az első pálya](docs/screenshot.png)

## Indítás

1. Töltsd le és csomagold ki a ZIP-et a [kiadások](https://github.com/gunicsba/AgIsoBalatologato/releases) közül, vagy fordítsd le a programot (lásd lent).
2. Indítsd el a hubot és a VT-t, például a [can-tcp-hub](https://github.com/gunicsba/can-tcp-hub) és az [AgIsoVirtualTerminal](https://github.com/Open-Agriculture/AgIsoVirtualTerminal) programot. A VT-ben a Proemion CANlink meghajtót válaszd, a hub címével.
3. Indítsd el a `balatologato.bat` fájlt. Más hubhoz: `balatologato.bat --interface 192.168.1.50:30000`

| Művelet | Softkey | Billentyű a konzolablakban |
|---|---|---|
| Mozgás, tolás | nyilak | nyilak |
| Visszavonás | VISSZA | Backspace |
| Pálya újra | ÚJRA | R |
| Következő / előző pálya | TOVÁBB, ELŐZŐ | N vagy Enter, P |

## Pályák

A `levels.txt` szövegfájl, legfeljebb 12 × 11 mezős pályákkal. Átírás után elég újraindítani a programot, mert az object poolt induláskor rajzolja meg.

## Fordítás

```sh
cmake -S . -B build
cmake --build build --config Release
```

## Tesztek

- `build/Release/game_test.exe levels.txt`: a szabályok, és hogy minden pálya megoldható
- `tests/bus_test.py`: végigjátszik két pályát saját hubon, képernyő nélküli VT-vel. Ehhez a can-tcp-hub és az [AgIsoKrumpliulteto](https://github.com/gunicsba/AgIsoKrumpliulteto) HeadlessVT programja kell

Eddig csak Windowson fordítottuk és próbáltuk, valódi terminálon még nem.

## Licenc

[WTFPL](LICENSE), a pályákra is. A fordításkor letöltött [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus) MIT licencű: ha lefordított programot adsz tovább, annak a licencét mellékeld.
