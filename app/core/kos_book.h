/* SPDX-License-Identifier: MPL-2.0
 * The manual and the lessons inside the instrument. A page's text: rows of at most 30 characters; a row that begins with
 * > is an example (EDIT copies a page's example), with ^ a hint. tests/book_test.c checks every row and plays every one. */
#pragma once

/* ----------------------------------------------------------------- the manual --- */
typedef struct { char op; const char *title, *text; } kos_page_t;   /* op: the sign it is about, 0 none; no title: kosatka.c's help */
static const kos_page_t kos_pages[] = {
    {0, "Nápověda",
     "Stiskni klávesu a uvidíš,\nco její znak dělá.\n\n"
     "Poslední černá klávesa\npřepíná písmena a znaky.\n\n"
     "^KNOB 1  listuje\n^EDIT    zkopíruje příklad\n^GLO     vloží ho do mřížky\n^HOME    zavře nápovědu\n\n"
     "Otevřeš ji kdykoli klávesou T\nve vrstvě 123. Když je kurzor\nna operátoru, ukáže se rovnou\njeho stránka."},
    {0, "Kolečka",
     "^SELECT\n tempo\n^ALGO\n barva, tmavá až jasná\n^PRESET\n ukázky a vlastní mřížky\n"
     "^KNOB 1\n kurzor do stran\n^KNOB 2\n kurzor nahoru a dolů\n^KNOB 3\n změní znak pod kurzorem\n^KNOB 4\n dozvuk"},
    {0, "Tlačítka",
     "^PLAY  hraje a zastaví\n^SEQ   jeden krok\n^ARP   počítadlo od nuly\n^FX    napíše hvězdičku\n^SEL   začne výběr\n"
     "^EDIT  zkopíruje\n^GLO   vloží\n^ENV   smaže\n^LFO   vrátí změnu\n^HOME  zvětší mřížku\n^SAVE  uloží\n"
     "^REC   kurzor jde za znakem\n^OCT-  malá písmena\n^OCT+  velká písmena"},
    {0, "Klávesy",
     "Černé klávesy jsou A až J,\nbílé K až Z.\n\n"
     "Poslední černá přepne na\nvrstvu 123. Tam jsou číslice\n0 až 9, znaky a:\n\n"
     "^T  nápověda\n^U  lekce\n^V  barvy displeje\n^W X Y Z  šipky\n\n"
     "Velký operátor běží pořád,\nmalý jen vedle hvězdičky."},
    {0, "Jak to běží",
     "Mřížka se čte po krocích,\nčtyři na jednu dobu. V každém\nkroku udělá svou práci každé\nvelké písmeno.\n\n"
     "Operátor čte znaky vedle sebe\na výsledek píše pod sebe.\n\n"
     "Počítá se ve 36 znacích:\n0 až 9, pak a = 10, b = 11\na tak dál až z = 35.\n\n"
     ">.D4...\n>..:03C"},
    {':', "Nota",
     "^: zvuk oktáva tón síla délka\n\n"
     "zvuk    0 až f\noktáva  0 až 8\ntón     C D E F G A B,\n        malé je o půltón výš\nsíla    1 až g, jinak f\ndélka   v krocích, jinak 1\n\n"
     "Zazní vedle hvězdičky.\n\n>.D8.....\n>..:03Cf4"},
    {0, "Zvuky",
     "^0 zvon\n^1 piano\n^2 bas\n^3 plocha, pomalý nástup\n^4 sklo\n^5 varhany, dlouhý nástup\n^6 kopák\n^7 činel\n"
     "^8 rozladěná plocha\n^9 vítr\n^a struna\n^b hlubina\n\nPlochy chtějí dlouhou notu,\ntřeba délku w, to je 32 kroků."},
    {0, "Tóniny",
     "Za $k je základní tón a číslo\nstupnice. Pak ladí všechno,\ni náhoda.\n\n"
     "^1 dur       2 moll\n^3 pentatonika dur\n^4 pentatonika moll\n^5 dórská    6 frygická\n^7 lydická   8 harm. moll\n^9 celotónová\n^$k0 tóninu zruší\n\n"
     ">.Dw...0R8.........\n>.*$KD2............\n>.....D4.8TCDEFGABC\n>......:a4."},
    {'$', "Příkazy",
     "^$b90  tempo 90\n^$t9   barva 0 až c\n^$r8   dozvuk 0 až a\n^$kD2  tónina D moll\n^$m2   mřížka Moje 2\n^$f0   skok na krok 0\n^$s    stop\n\n"
     "Pustí ho hvězdička vedle $\na končí první tečkou.\n\n>.D80Rc.\n>.*$T..."},
    {'=', "Akord",
     "Píše se jako nota, jen s =.\n\nV tónině zahraje trojzvuk\nz jejích tónů. Bez tóniny\nzáklad, kvintu a oktávu.\n\n"
     ">.Dw.......\n>.*$KC2....\n>..........\n>..wC4.....\n>gD2.4TCGaF\n>..=83.6w.."},
    {0, "Ukládání",
     "PRESET dojeď na volné místo,\nPrázdná 1 až 6, a piš.\n\n"
     "SAVE svítí, dokud máš něco\nneuložené. Neuložená mřížka\nvypnutím zmizí.\n\n"
     "SAVE na ukázce ji uloží do\nprvního volného místa.\n\n"
     "Mřížky na sebe navážeš\npříkazem $m. Obě musí být\nuložené:\n\n>.Dw....\n>.*$M2.."},
    {0, "Když nic nehraje",
     "^1 Svítí PLAY? Má být u tempa\n   vpravo nahoře šipka.\n^2 MASTER není na nule?\n"
     "^3 Objevuje se vedle dvojtečky\n   hvězdička?\n^4 Má nota zvuk, oktávu i tón?\n   Tón musí být písmeno.\n"
     "^5 Je operátor velkým písmenem?\n\nNajeď kurzorem na znak. Dole\nse ukáže, kdo ho čte a k čemu."},
    /* the signs */
    {'*', 0,
     "Platí jeden krok a pustí to,\nco je těsně vedle: nahoře,\ndole, vlevo i vpravo.\n\n"
     "Většinou ji píše operátor,\ntřeba D. Když ji napíšeš sám\ntlačítkem FX, pustí jednou\nto, co je vlevo nebo nad ní.\n\n>.:03C\n>.*..."},
    {'#', 0, "Text mezi dvěma # se nehraje.\n\n>#MOJE.POZNAMKA#"},
    {'%', 0, "Jako nota, ale na jednom zvuku\nzní vždy jen jedna. Nová utne\ntu předchozí. Hodí se na bas.\n\n>..4C4.....\n>.D4.4TCCaF\n>..%22.f8.."},
    {'!', 0, "^! kanál knob hodnota\n\nPošle CC ven přes USB MIDI.\nV samotném FM-1 nic nezmění."},
    {'?', 0, "^? kanál jemně hrubě\n\nPošle ohyb tónu ven přes USB\nMIDI. V samotném FM-1 nic\nnezmění."},
    {'A', 0, "^a A b\n\nSečte čísla vlevo a vpravo.\n\nPočítadlo tu dává 0 1 2,\ns trojkou jsou to oktávy\n3 4 5.\n\n>.4C3.\n>D4.A3\n>.:0.C"},
    {'B', 0, "^a B b\n\nRozdíl obou čísel, bez minusu.\n\nTady oktáva klesá a zase\nstoupá.\n\n>.4C8.\n>D4.B5\n>.:0.C"},
    {'C', 0, "^tempo C kolik\n\nPočítá od nuly a pořád dokola.\n4C5 dá 0 1 2 3 4, každé číslo\ndrží 4 kroky.\n\n>D44C5\n>.:0.E"},
    {'D', 0, "^krát D kroků\n\nHvězdička v pravidelném rytmu.\nD4 každé 4 kroky, 2D4 každých\n8 kroků.\n\n>.D4...\n>..:03C"},
    {'E', 0, "Jede doprava. Když narazí,\nzmění se v hvězdičku a pustí,\nco je vedle.\n\nTady D každých 8 kroků\nvypustí nové E a to dojede\nk notě.\n\n>.D8H.......\n>..xE.......\n>.......:03C"},
    {'F', 0, "^a F b\n\nHvězdička, když jsou oba znaky\nstejné.\n\nTady jednou za 8 kroků, když\nje počítadlo na trojce.\n\n>.1C8....\n>...F3...\n>....:03C"},
    {'G', 0, "^x y délka G znaky\n\nOpíše znaky vpravo od sebe na\njiné místo, o x doprava a o y\na řádek dolů.\n\n>..4GCEGa\n>........"},
    {'H', 0, "Zastaví, co je pod ním. Znak\npod H se nespustí.\n\nTady drží D, takže je ticho.\nSmaž H a začne hrát.\n\n>.H....\n>.D4...\n>..:03C"},
    {'I', 0, "^krok I do\n\nKe svému číslu přičítá krok\na po dosažení hranice začne\nznovu.\n\n>D4.I7\n>.:0.C"},
    {'J', 0, "Přenese znak shora dolů.\nVíc J pod sebou funguje jako\ndrát.\n\n>.D4...\n>......\n>.J....\n>..:03C"},
    {'K', 0, "^kolik K názvy\n\nPřečte víc proměnných najednou\na napíše je pod názvy.\n\n>oV4..\n>tVE..\n>D2Kot\n>.:0.."},
    {'L', 0, "^a L b\n\nMenší z obou čísel.\n\nTady se oktáva zastaví na 5.\n\n>.4C8.\n>D4.L5\n>.:0.C"},
    {'M', 0, "^a M b\n\nVynásobí obě čísla.\n\n>.4C3.\n>D4.M2\n>.:0.C"},
    {'N', 0, "Jede nahoru. Když narazí,\nzmění se v hvězdičku.\n\nPříklad najdeš u písmene E."},
    {'O', 0, "^x y O\n\nPřečte znak o x doprava a o y\ndolů, počítáno od místa vpravo\nvedle sebe.\n\n>D4.O....5\n>.:0.C...."},
    {'P', 0, "^pozice délka P znak\n\nZapíše znak do řady pod sebou,\npokaždé na danou pozici.\n\n>4C8........\n>..8P5......\n>..........."},
    {'Q', 0, "^x y délka Q\n\nPřečte řadu znaků odjinud\na napíše ji pod sebe.\n\n>..3QCEG\n>......."},
    {'R', 0, "^od R do\n\nV každém kroku náhodné číslo.\nHorní mez už nepadne: 3R6 dá\n3, 4 nebo 5.\n\n>D43R6\n>.:0.C"},
    {'S', 0, "Jede dolů. Když narazí, změní\nse v hvězdičku.\n\n>.D8H..\n>..xS..\n>......\n>......\n>......\n>..:03C"},
    {'T', 0, "^pozice délka T znaky\n\nVybere z řady znak na dané\npozici. S počítadlem C je\nz něj melodie.\n\n>..4C4.....\n>.D4.4TCEGa\n>..:04....."},
    {'U', 0, "^úderů U z kroků\n\nRozloží údery co nejrovnoměr-\nněji. 3U8 jsou tři údery\nna osm kroků.\n\n>..3U8...\n>....:62C"},
    {'V', 0, "^název V hodnota\n^      V název\n\nS názvem vlevo uloží, bez něj\nvpravo přečte. Číst se musí\npod místem, kde se ukládá.\n\n>oV4..\n>D4.Vo\n>.:0.C"},
    {'W', 0, "Jede doleva. Když narazí,\nzmění se v hvězdičku.\n\nPříklad najdeš u písmene E."},
    {'X', 0, "^x y X znak\n\nZapíše znak jinam: o x doprava\na o y a řádek dolů.\n\n>20X5...\n>......."},
    {'Y', 0, "Přenese znak zleva doprava.\nVíc Y vedle sebe funguje jako\ndrát.\n\n>.D4.....\n>..Y.:03C"},
    {'Z', 0, "^krok Z cíl\n\nČíslo pod ním plynule dojede\nk cíli. Tady se cíl mění\nkaždých 16 kroků.\n\n>...gC8\n>D4.Z..\n>.:0.C."},
};
#define KOS_NPAGE (sizeof kos_pages / sizeof kos_pages[0])

/* ---------------------------------------------------------------- the lessons --- */
#define KOS_LROWS 13                         /* a lesson's grid; under it its text, seven rows */
typedef struct { const char *name; unsigned char bpm, x, y; const char *grid, *text; } kos_lesson_t;   /* x, y: the cursor, on what to change */
static const kos_lesson_t kos_lessons[] = {
    {"První tón", 120, 2, 1, "\n.D4\n..:03C\n",
     "D4 dělá hvězdičku každé\n4 kroky a ta pustí notu vedle.\n\n^PLAY pustí zvuk.\n^Zkus: místo 4 napiš 8.\n\nPRESET další lekce, HOME konec"},
    {"Nota", 120, 3, 2, "\n.D8\n..:03Cf4\n",
     "Za dvojtečkou je zvuk 0,\noktáva 3 a tón C. Pak síla f\na délka 4 kroky.\n\n^Zkus: místo 0 napiš a,\n^to je struna."},
    {"Počítadlo", 120, 5, 1, "\n.D44C4\n..:0.C\n",
     "4C4 počítá 0 1 2 3 a každé\nčíslo drží 4 kroky. Píše ho\npod sebe, tady do oktávy.\n\n^Zkus: místo 4 za písmenem C\n^napiš 6."},
    {"Melodie", 112, 6, 2, "\n..4C8\n.D4.8TCEGaCGED\n..:04.\n",
     "8T drží osm tónů. Počítadlo\nnad ním říká, který zrovna\nhraje.\n\n^Zkus: přepiš písmena za T.\n^Malé písmeno je o půltón výš."},
    {"Náhoda", 100, 4, 1, "\n..0R7\n.D4.7TCDEGaCD\n..:a4.\n",
     "R místo počítadla losuje.\n0R7 dává čísla 0 až 6,\nsedmička už nepadne.\n\n^Zkus: místo 7 napiš 3, bude\n^vybírat jen z prvních tří."},
    {"Rytmus", 110, 2, 1, "\n..3U8\n....:62C\n\n..5U8\n....:73C\n",
     "U rozloží údery rovnoměrně:\n3 na osm kroků pro kopák,\n5 na osm pro činel.\n\n^Zkus: místo 3 napiš 5."},
    {"Dva hlasy", 100, 3, 3, "\n..8C4\n.D8.4TCCaF\n..:22.a4\n\n..4C8\n.D4.8TCEGaCGED\n..:04.\n",
     "Dvě melodie pod sebou hrají\nspolu. Nahoře bas na zvuku 2,\ndole zvon na zvuku 0.\n\n^Zkus: u basu místo 2 napiš 1."},
    {"Dlouhé tóny", 60, 3, 3, "\n..wC4\ngD2.4TCGaF\n..:82.8w\n",
     "w je 32 kroků, takže se tón\nmění pomalu a drží celou dobu.\nZvuk 8 je rozladěná plocha.\n\n^Zkus: místo 8 napiš 9 nebo b.\n^KNOB 4 přidá dozvuk."},
    {"Akordy", 60, 2, 3, "\n..wC4\ngD2.4TCGaF\n..=83.6w\n",
     "Znak = zahraje místo jednoho\ntónu akord. Zbytek je stejný\njako u noty.\n\n^Zkus: místo = napiš : a pak\n^zase zpátky."},
    {"Tónina", 96, 5, 2, "\n.Dw\n.*$KC2\n\n..0R8\n.D4.8TCDEFGABC\n..:a4.\n",
     "Příkaz $KC2 zapne C moll.\nNáhodné tóny se posunou tak,\naby ladily.\n\n^Zkus: místo 2 napiš 4, to je\n^pentatonika. 1 je dur."},
    {"Příkazy", 96, 3, 2, "\n.D80Rc\n.*$T.\n\n..4C8\n.D4.8TCEGaCGED\n..:14.\n",
     "$T mění barvu zvuku. Číslo\nmu každých 8 kroků vylosuje R.\n\n^Zkus: místo T napiš R, bude\n^se měnit dozvuk."},
    {"Proměnné", 108, 4, 1, "\n..4C4\n.oV.\n\nD4.Vo.D8.Vo\n.:0.E..:a.G\n",
     "oV uloží číslo do proměnné o.\nVo si ho přečte, kolikrát\nchceš. Tady ho sdílí dva\nhlasy jako oktávu.\n\n^Zkus: místo 4 vpravo napiš 6."},
    {"Poslíček", 120, 2, 1, "\n.D8H\n..xE\n.......:03C\n",
     "D vypustí E. To jede doprava,\nnarazí do noty a promění se\nv hvězdičku.\n\n^Zkus: místo 8 napiš 5."},
    {"Skladba", 76, 5, 2, "\n.Dw......3U8\n.*$KD2.....:62C\n\n..wC4\n8D4.4TDaFG\n..=83.6w\n\n..0R8\n3D4.8TDEFGaCDF\n..:a4.94\n",
     "Tónina, rytmus, akordy\na náhodná melodie dohromady.\n\n^SAVE tu lekci zkopíruje. Pak\n^HOME, PRESET na prázdné místo\n^a GLO ji vloží. Dál je tvoje."},
};
#define KOS_NLESSON (sizeof kos_lessons / sizeof kos_lessons[0])

/* ----------------------------------------------------------------- the themes --- */
/* 0xRRGGBB in the order of PC_*: ground, dot, text, operator, what it reads, what it writes, dim, cursor, selection, bar */
typedef struct { const char *name; uint32_t c[10]; } kos_theme_t;
static const kos_theme_t kos_themes[] = {
    {"Kosatka", {0x061214, 0x24474B, 0xF2EAD8, 0xFF9A5C, 0x79CFC6, 0xFFFFFF, 0x5C8A8A, 0xF4702A, 0x1D5A62, 0x0D4A52}},
    {"Papír", {0xF4EFE4, 0xC4BAA6, 0x2B2A28, 0xB93C08, 0x0F6E6A, 0x7C2D92, 0x7A7366, 0xD9480F, 0xF3CFA8, 0xE0D7C4}},
    {"Jantar", {0x120A00, 0x4A2E05, 0xFFC266, 0xFFA000, 0xD98E1F, 0xFFE9B8, 0x9A6C22, 0xFFB000, 0x4D3000, 0x2B1A02}},
    {"Fosfor", {0x001205, 0x0B4420, 0x9CF5B5, 0x3DFF7A, 0x35C765, 0xE6FFEC, 0x2F8A4D, 0x3DFF7A, 0x0A4A22, 0x062A12}},
    {"Noc", {0x0A0000, 0x3D0A0A, 0xE07A6A, 0xFF4B3A, 0xC4483C, 0xFFB3A6, 0xA8433A, 0xFF4B3A, 0x4A0F0B, 0x220505}},
    {"Led", {0x0A1020, 0x2B3D68, 0xE6EEFF, 0x7DB7FF, 0x8FE3FF, 0xFFFFFF, 0x6C80AE, 0x4C8DFF, 0x1E3A78, 0x162445}},
    {"Kontrast", {0x000000, 0x555555, 0xFFFFFF, 0xFFFF00, 0x00FFFF, 0xFF80FF, 0xB0B0B0, 0xFFFF00, 0x0000C0, 0x202020}},
};
#define KOS_NREADY (sizeof kos_themes / sizeof kos_themes[0])   /* the player's own comes after them */
