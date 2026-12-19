# Kosatka

Mřížka jazyka [ORCA](https://github.com/hundredrabbits/Orca) na kapesním syntezátoru M-VAVE FM-1. Písmena jsou na
klávesách, kurzor na kolečkách.

**Stav: 0.3. Verze 0.1 a 0.2 běží na skutečném FM-1 (od 19. prosince 2026), 0.3 zatím jen v emulátoru.**

| Ovladač | Co dělá |
| --- | --- |
| černé klávesy | A až J, ve druhé vrstvě 0 až 9; poslední černá přepíná vrstvu |
| bílé klávesy | K až Z, ve druhé vrstvě `. * # : % ! ? = $`, pak T nápověda, U lekce, V barvy a na čtyřech posledních šipky |
| SELECT, ALGO, PRESET | tempo, barva zvuku, ukázky a vlastní mřížky |
| KNOB 1 až 4 | kurzor do stran, nahoru a dolů, změna znaku, dozvuk |
| FX, SEL, ENV, LFO, EDIT, GLO | hvězdička, výběr, smazat, zpět, kopírovat, vložit |
| HOME, SAVE, ARP, SEQ, PLAY, REC | zoom, uložit, počítadlo od nuly, krok, start/stop, posun kurzoru po znaku |
| OCT−, OCT+ | malá a velká písmena |

21 skladeb s rozborem, 14 lekcí, nápověda ke každému znaku a osm barevných motivů, jeden vlastní. Šest míst na vlastní mřížky. Neuložená mřížka vypnutím zmizí, svítí u ní SAVE. Noty jdou i ven přes
USB MIDI, kanály 0 až F. MIDI dovnitř, hodiny a Bluetooth zatím nejsou.

## Co přidává Kosatka k ORCE

| Zápis | Co dělá |
| --- | --- |
| `=33D` | akord na kanálu 3, oktáva 3, od tónu D; podle tóniny, bez ní základ, kvinta a oktáva |
| `$b140` nebo `$bpm:140` | tempo |
| `$t9`, `$ra` | barva zvuku 0 až c, dozvuk 0 až a |
| `$kD2`, `$k0` | tónina: D moll; zrušit. 1 dur, 2 moll, 3 a 4 pentatonika dur a moll, 5 dórská, 6 frygická, 7 lydická, 8 harmonická moll, 9 celotónová |
| `$m3` | přejde na mřížku Moje 3 |
| `$f0`, `$stop` | skok na krok, zastavení |

Příkaz končí tečkou a spustí ho hvězdička vedle `$`. V ORCE `=` posílá OSC, to Kosatka neumí.

## Části

- `app/core/` jazyk, zvuk, ovládání a displej, bez hardwaru. Testuje se na počítači: `tests/run_tests.sh`
- `app/app.c` napojení na FM-1 přes [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`)
- `.github/workflows/firmware.yml` sestaví balíček `.fwsc` a pustí ho v emulátoru FM-1 s oběma typy flash čipu

## Licence

MPL-2.0. Písmo displeje je rastr z Press Start 2P (CodeMan38, SIL OFL 1.1). Jazyk ORCA vymysleli Hundred Rabbits,
interpret je napsaný znovu podle jeho dokumentace.
