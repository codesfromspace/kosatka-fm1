# Kosatka

Mřížka jazyka [ORCA](https://github.com/hundredrabbits/Orca) na kapesním syntezátoru M-VAVE FM-1. Písmena jsou na
klávesách, kurzor na kolečkách.

**Stav: zdrojový kód 0.1, na skutečném FM-1 zatím nikdy neběžel.**

| Ovladač | Co dělá |
| --- | --- |
| černé klávesy | A až J, ve druhé vrstvě 0 až 9; poslední černá přepíná vrstvu |
| bílé klávesy | K až Z, ve druhé vrstvě `. * # : % ! ?` a na čtyřech posledních šipky |
| SELECT, ALGO, PRESET | tempo, barva zvuku, ukázky a vlastní mřížky |
| KNOB 1 až 4 | kurzor do stran, nahoru a dolů, změna znaku, dozvuk |
| FX, SEL, ENV, LFO, EDIT, GLO | hvězdička, výběr, smazat, zpět, kopírovat, vložit |
| HOME, SAVE, ARP, SEQ, PLAY, REC | zoom, uložit, počítadlo od nuly, krok, start/stop, posun kurzoru po znaku |
| OCT−, OCT+ | malá a velká písmena |

Šest ukázek, šest míst na vlastní mřížky. Neuložená mřížka vypnutím zmizí, svítí u ní SAVE. Noty jdou i ven přes
USB MIDI, kanály 0 až F. MIDI dovnitř, hodiny a Bluetooth zatím nejsou.

## Části

- `app/core/` jazyk, zvuk, ovládání a displej, bez hardwaru. Testuje se na počítači: `tests/run_tests.sh`
- `app/app.c` napojení na FM-1 přes [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`)
- `.github/workflows/firmware.yml` sestaví balíček `.fwsc` a pustí ho v emulátoru FM-1 s oběma typy flash čipu

## Licence

MPL-2.0. Písmo displeje je rastr z Press Start 2P (CodeMan38, SIL OFL 1.1). Jazyk ORCA vymysleli Hundred Rabbits,
interpret je napsaný znovu podle jeho dokumentace.
