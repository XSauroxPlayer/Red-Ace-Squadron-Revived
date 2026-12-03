# Red Ace Squadron Revived

*[Read in English](README.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![Missione alleata 1 in 21:9 a 3440x1440](docs/screenshot.png)

**Red Ace Squadron** (Small Rockets), il gioco di combattimento aereo della prima guerra mondiale, su Windows 10 e 11.
Il gioco era fatto per DirectDraw e Direct3D 6 su Windows 98/XP; su Windows 11 non apre nemmeno la finestra. Questo
progetto gli dà un nuovo `ddraw.dll`: DirectDraw e Direct3D, scritti da zero, che disegnano il 3D del gioco con
Direct3D 11 alla risoluzione del monitor, anche in widescreen.

Il gioco sul disco resta com'è. La correzione è una DLL accanto ad `acenet_client_release.exe` e un file di
impostazioni; Windows carica la DLL insieme al gioco, che si avvia come sempre.

## Giocare

1. Scarica `RedAceSquadron-Revived.zip` dalla pagina [Releases](../../releases) ed estrailo.
2. Avvia `Red Ace Squadron\acenet_client_release.exe`.

Non serve installare nulla, né una chiave di licenza: questa è la versione 1.09 ("v1.10 Pro"), che non ne ha. Il gioco
va in una finestra senza bordi a tutto schermo, adattata al monitor, senza cambiare la risoluzione dello schermo.

Scrivi il nome del pilota, scegli un volto, poi **Missions**: due campagne (Alleati e Imperi centrali) e tre missioni
di addestramento.

**Widescreen:** un pilota nuovo vola nella forma del tuo monitor, alta 600 righe (1432x600 su un monitor 3440x1440);
il 3D è disegnato comunque alla risoluzione del monitor. Options > Video Modes la cambia per il pilota attuale: la
modalità a 480 righe ingrandisce gli strumenti e la mappa, 800x600 dà l'immagine 4:3 originale. I menu vanno nella
stessa modalità panoramica e il gioco allarga le sue pagine 640x480 su di essa; `menus=4:3` nelle impostazioni le lascia
a 640x480.

Comandi: il mouse pilota l'aereo (tasto sinistro mitragliatrici, destro razzi o bombe), Shift / Ctrl (o `.` / `,`)
motore, Spazio turbo, le frecce muovono la telecamera. Ogni comando si può cambiare in Options.

## Cosa corregge

- **Si avvia.** Con il DirectDraw di Windows il gioco si blocca all'avvio senza mostrare una finestra.
- **Grafica.** Il nuovo `ddraw.dll` implementa ciò che il gioco usa di DirectDraw 4 e Direct3D 6 (e delle interfacce
  più vecchie). Il 3D è disegnato dalla scheda video alla grandezza che ha sullo schermo o più (1432x600 su un monitor
  1440p è disegnato a 4296x1800 e ridotto); resta un renderer software di riserva.
- **Widescreen.** Il 3D del gioco allarga già la visuale con lo schermo; l'elenco Video Modes offriva solo quattro
  modalità 4:3, i piloti nuovi partivano a 800x600 e i menu andavano a 640x480. Il nostro DirectDraw offre modalità
  con la forma del monitor, tutte selezionabili, i piloti nuovi partono in una di queste e i menu riempiono lo schermo.
- **Schermo intero.** Il gioco riempie il monitor come finestra senza bordi e resta in primo piano. Quando riprendeva
  il fuoco, il gioco riduceva la finestra alla grandezza della modalità video; ora resta a tutto schermo.
- **Registro.** Il gioco scrive un identificativo della macchina in `HKEY_LOCAL_MACHINE`, cosa che Windows 10/11 nega
  agli utenti normali. Il port tiene le chiavi di registro del gioco in `registry.ini` nella cartella del gioco.
- **Suoni.** L'installer convertiva i suoni da MP3 durante l'installazione; la release li contiene già convertiti,
  con il convertitore del gioco stesso.
- **Il mouse.** Il gioco prendeva il mouse in modo esclusivo, che su Windows 11 blocca il cursore.
- **Frame rate.** Al massimo 60 fotogrammi al secondo, come nel port di The Red Ace (stesso motore), dove sopra i 60
  i comandi di volo col mouse andavano fuori passo.

Il multiplayer richiede i server di Small Rockets, che non esistono più. `acenet_server_release.exe` (con
`modem.bat`) può ancora ospitare una partita; questo port non lo cambia e non è stato provato.

## Impostazioni

`RedAceSquadronRevived.ini`, accanto al gioco:

| Sezione | Chiave | Valori (il predefinito per primo) | Effetto |
| --- | --- | --- | --- |
| `[display]` | `mode` | `fullscreen`, `window` | fullscreen è una finestra senza bordi adattata al monitor |
| `[display]` | `menus` | `wide`, `4:3` | menu allargati sullo schermo nella forma del monitor, o 640x480 come l'originale |
| `[display]` | `topmost` | `1`, `0` | tiene la finestra del gioco sopra le altre |
| `[display]` | `filter` | `sharp`, `smooth` | ridimensionamento dell'immagine 2D (menu, strumenti) |
| `[display]` | `integer_scale` | `0`, `1` | 1 = ingrandisce l'immagine solo per numeri interi |
| `[display]` | `render_scale` | `0`, `1`..`8` | risoluzione 3D: 0 = la più alta che lo schermo permette, 1 = la modalità del gioco, n = n volte |
| `[display]` | `renderer` | `gpu`, `cpu` | Direct3D 11, o il renderer software se la scheda video dà problemi |
| `[display]` | `fill_cracks` | `1`, `0` | chiude le sottili fessure tra i poligoni che si vedono ad alta risoluzione |
| `[display]` | `max_fps` | `60`, *n*, `0` | massimo di fotogrammi al secondo; 0 = la frequenza del monitor |
| `[mouse]` | `capture` | `auto`, `on`, `off` | tiene il cursore nel gioco (auto = solo a schermo intero) |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 niente, 1 problemi, 2 tutto |
| `[keys]` | *TastoGioco* | *TuoTasto*`, `*TuoTasto*... | rimappa i tasti, es. `Space = LCtrl, Enter`; nomi come in `wrapper\src\input.c` |

Le impostazioni del gioco (distanza visiva, dettagli, suono, comandi) sono in `redace.ini`, i piloti e la loro
modalità video in `characters.ini`; si cambiano entrambe dalle Options del gioco.

A schermo intero, se la finestra del gioco perde il fuoco (Alt+Tab), il gioco si riduce a icona, come ha sempre
fatto; cliccalo nella barra delle applicazioni.

## Compilare

Servono Python 3 (con Pillow solo per `tools\grid.py` e `capstone` solo per `tools\disasm.py`), 7-Zip e Visual Studio
2022 con C++. Il gioco non è in questo repository: `tools\build.py` prende l'installer 1.09,
`sr-squadron-pro-demo-v01.exe` (il suo `acenet_client_release.exe` ha MD5 `33037eb0681408dcbb59c8115642c926`), o un
RAR che lo contiene, o una cartella del gioco installato, e lo estrae con 7-Zip senza eseguirlo. Senza `-Src` /
`--src` cerca l'installer (o un RAR) nella cartella del progetto.

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 -Src "percorso\di\sr-squadron-pro-demo-v01.exe"
```

Esegue `build.bat` (la DLL), `tools\build.py` (la cartella del gioco, con i suoni convertiti come faceva l'installer e
senza i file dell'installer), poi scrive `dist\Red Ace Squadron\` e `dist\RedAceSquadron-Revived.zip`. Per lo
sviluppo, `python tools\build.py --src ...` crea `game\` e `build.bat` ci mette la DLL.

| Percorso | Contenuto |
| --- | --- |
| `wrapper\src\` | i sorgenti di `ddraw.dll` (C); `game.c` contiene le patch del gioco, `registry.c` il registro in un ini |
| `wrapper\RedAceSquadronRevived.ini` | le impostazioni predefinite |
| `tools\` | `build.py`, `make_dist.ps1`, `run_test.ps1` (test automatici), `grid.py` (fotogrammi dei test affiancati), `run_raw.ps1`, `disasm.py`, `fn.py`, script di esportazione `ghidra\` |
| `NOTES.md` | come funzionano il gioco e il port, e le scoperte dietro ogni correzione |

`wrapper\build\logger\Release\ddraw.dll` è una seconda DLL con lo stesso nome: un proxy diagnostico che registra ogni
chiamata DirectDraw / Direct3D e la passa al DirectDraw di sistema (la usa `run_test.ps1 -Original`).

## Test

`tools\run_test.ps1` avvia il gioco, esegue tasti e movimenti del mouse ai secondi indicati, lo chiude e stampa cosa è
successo. Durante il test tastiera e mouse reali sono ignorati. Le posizioni del mouse sono nelle coordinate 640x480
dei menu. Da un pilota nuovo alla prima missione alleata:

```
powershell -File tools/run_test.ps1 -Seconds 45 -FrameShots 5 -Keys "8:P 8.5:I 9:L 9.5:O 10:T 11:Enter 14:MouseTo=224,287 15:Click 19:MouseTo=60,133 20:Click 23:MouseTo=221,261 24:Click 28:MouseTo=528,400 29:Click"
python tools/grid.py 0 9 3
```

Variabili d'ambiente lette da `ddraw.dll`:

| Variabile | Effetto |
| --- | --- |
| `RAW_LOG_LEVEL=n` | livello del log, al posto di `[debug] log` (3 registra anche ogni file aperto) |
| `RAW_LOG=percorso` | file di log al posto di `ddraw_log.txt` |
| `RAW_BACKGROUND_INPUT=1` | input da tastiera e mouse anche quando la finestra non è in primo piano |
| `RAW_TEST_KEYS=...` | tasti e mouse scriptati (vedi `wrapper\src\input.c`) |
| `RAW_SHOTS=n` | salva il fotogramma del gioco ogni n secondi in `shots\` |
| `RAW_DUMP_FRAME=n` / `key` / `t<ms>` | scrive ogni disegno 3D del fotogramma n (o dopo F12, o dopo ms) in `dump_frame.txt` |
| `RAW_TEST_CLOSE_AT=s` | chiude la finestra dopo s secondi, come fa Alt+F4 |

## Licenza

Il codice di questo repository è sotto [licenza MIT](LICENSE). Red Ace Squadron e i suoi dati appartengono ai
rispettivi titolari dei diritti.

## Supporto

Questo progetto è gratuito. Se ti è utile, puoi [offrirmi un caffè su Ko-fi](https://ko-fi.com/xsauroxplayer).
