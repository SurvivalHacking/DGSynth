> **Web security update / Aggiornamento sicurezza web:** web access requires
> a configured device key for APIs and SD files. An empty key disables access.
> See [SECURITY.md](SECURITY.md) for setup and plain-HTTP limitations.
> L'accesso web richiede una chiave per API e file SD; vuota significa accesso disabilitato.

<div align="center">

# DG-SYNTH

### 🌍 Scegli la lingua / Choose your language

🇮🇹 **[Italiano](#italiano)** &nbsp;&nbsp;|&nbsp;&nbsp; 🇬🇧 **[English](#english)**

</div>

---

<a name="italiano"></a>

# 🇮🇹 DG-SYNTH — Italiano

🇬🇧 *[Go to the English version](#english)*

**Sintetizzatore polifonico su ESP32-P4, con touchscreen da 4,3" e case stampato in 3D**

Progetto di **Davide Gatti ([www.survivalhacking.it](https://www.survivalhacking.it))** e **Marco Prunca**
Firmware versione **1.0** — 17 novembre 2026

🎬 **Video del progetto:** [DG029 - Ho costruito un sintetizzatore con un ESP32 e la stampa 3D!](https://youtu.be/GCtIBCy4dyo)

<img width="702" height="508" alt="Screenshot 2026-12-05 alle 23 29 59" src="https://github.com/user-attachments/assets/96d5b2ec-9f70-4732-9ad3-d7cd8a48d8f8" />

---

## Indice

- [Cos'è](#cosè)
- [Caratteristiche](#caratteristiche)
- [Materiale necessario](#materiale-necessario)
- [Case stampato in 3D](#case-stampato-in-3d)
- [Schema elettrico](#schema-elettrico)
- [Montaggio](#montaggio)
- [Programmazione](#programmazione)
- [Primo avvio](#primo-avvio)
- [Uso](#uso)
- [WiFi e controllo dal browser](#wifi-e-controllo-dal-browser)
- [MIDI](#midi)
- [microSD](#microsd)
- [Più DG-SYNTH insieme](#più-dg-synth-insieme)
- [Diagnostica e risoluzione dei problemi](#diagnostica-e-risoluzione-dei-problemi)
- [Opzioni avanzate del firmware](#opzioni-avanzate-del-firmware)
- [Crediti](#crediti)

---

## Cos'è

DG-SYNTH è un sintetizzatore completo costruito attorno al modulo **Guition JC4880P443**. Il modulo ha a bordo un ESP32-P4, un display touch da 4,3" e un ESP32-C6 per il WiFi. Il case è **stampato in 3D**, con fianchi effetto legno e manopole su misura.

Il pannello di controllo è disegnato sullo schermo e si regola **con il dito** oppure con **cinque manopole fisiche** (una principale e quattro assegnabili). Il suono esce dall'**altoparlante integrato** e, in parallelo, da un'**uscita stereo di qualità** su DAC PCM5102A.

Si suona dalla **tastiera sullo schermo**, da una **tastiera MIDI** collegata via USB o presa DIN, oppure con il **sequencer a 16 passi**, la **drum machine** e il **lettore di file MIDI** integrati.

<!-- ![Pannello](images/dgsynth_pannello.jpg) -->

---

## Caratteristiche

### Motore sonoro
- **Polifonia fino a 8 voci**, con modalità **mono**, **unison** e **polifonica**
- **Due oscillatori** con più forme d'onda (impulso compreso), **sub-oscillatore** e **generatore di rumore**
- **Cross-modulazione** tra gli oscillatori
- **Filtro** stile Moog (passa-basso) o **passa-banda**, con risonanza e inviluppo dedicato
- **Inviluppo ADSR** per l'ampiezza
- Campionamento a **48 kHz**
- **Limitatore di voci automatico**: all'avvio il firmware misura quanto costa ogni voce e ogni effetto sulla scheda reale, e regola il numero di voci in modo che il suono non si interrompa mai. Il limite cambia solo quando c'è silenzio, mai a metà di una nota.

### Effetti
- **Chorus**, **flanger**, **eco** (anche ping-pong) e **riverbero**, attivabili insieme
- Le linee di ritardo usano la PSRAM, così non pesano sulla memoria principale

### Preset
- **99 preset di fabbrica** sempre disponibili, integrati nel firmware
- Salvataggio dei **preset personali**, che hanno la precedenza su quelli di fabbrica
- L'**ultimo suono** usato si salva da solo dopo alcuni secondi di calma e viene ripristinato all'accensione
- **Ripristino di fabbrica** dal menu SETTINGS
- Cambio preset anche da MIDI (Program Change)

### Interfaccia
- **Pannello touch** con manopole e pulsanti virtuali
- Due modelli di pannello selezionabili da **SETTINGS → SYNTH MODEL**: **DG-SYNTH** e **Prophet-5**
- **Oscilloscopio** in tempo reale accanto al titolo
- **VU meter** con più stili (si cambiano tenendo premuto il meter)
- **Tastiera a schermo** multi-touch, per suonare anche accordi
- **Sequencer a 16 passi**, con trasposizione dalla tastiera
- **DRUM STATION** (scorrendo il dito verso l'alto): drum machine con pattern salvabili
- **MIDI PLAYER** (scorrendo il dito verso il basso): suona i file MIDI dalla microSD
- Menu in **inglese** e **italiano** (SETTINGS → LANGUAGE)
- Manopole a schermo regolabili trascinando il dito (SETTINGS → TOUCH KNOBS)

### Controlli fisici
- **Manopola principale** (MASTER DIAL), encoder EC11 con pulsante: regola il controllo selezionato
- **4 controller** (CTR1–CTR4), assegnabili a qualunque parametro da **SETTINGS → CONTROLLER ASSIGN**. Al primo avvio sono assegnati a cutoff, risonanza, quantità di inviluppo del filtro e volume.
- I valori girati con le manopole arrivano al suono con una rampa morbida, senza scatti né scricchiolii

### Uscite audio
- **Altoparlante** integrato (mono) tramite il codec ES8311 della scheda, con volume dedicato (manopola **SPK**)
- **Uscita stereo** a 32 bit su DAC **PCM5102A**, con volume separato (manopola **OUT**)

### Connettività
- **USB-MIDI nativo**: il computer vede la scheda come periferica MIDI, senza driver
- **WiFi** con **pannello web** per controllare il synth dal browser e **file manager** per la microSD
- Più DG-SYNTH sullo stesso computer o in rete, ciascuno con il proprio nome

---

## Materiale necessario

| Componente | Q.tà | Link |
|---|---|---|
| Modulo Guition **JC4880P443** (ESP32-P4, display 4,3" touch, ESP32-C6) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4UY8F81) |
| DAC audio **PCM5102A** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4nlW14J) |
| Encoder **EC11** con albero da 15 mm | 5 | [AliExpress](https://s.click.aliexpress.com/e/_c3yYvOKJ) |
| Altoparlante **3070** | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4NQslWX) · [Amazon](https://amzn.to/48bumpJ) |
| Connettore USB-C da pannello 6P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c4V9HRJx) |
| Connettore USB-C maschio volante 4P | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c2RgfDfL) |
| Cavetto JST 1,25 mm, 10 cm, 2 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DBzkKsz) |
| Cavetto JST 1,25 mm, 10 cm, 4 poli | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DF72N8Z) |
| Connettore femmina 26 poli (header) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c34HB69z) |
| Filamento **PLA** per il case | — | [Filamentor](https://filamentor.io/?ref=survivalhacking) |
| Stampante Anycubic Kobra S1 MAX | — | [Anycubic](https://tinyurl.com/DGS1MAXC) |


Opzionale: per la presa MIDI DIN serve un circuito di ingresso con optoisolatore.

---

## Case stampato in 3D

Il case, i fianchi e le manopole sono stampati in **PLA**. I fianchi sono in PLA effetto legno, rifiniti con **impregnante per legno**. Nel video la stampa è fatta con una **Anycubic Kobra S1 Max**.

<img width="914" height="646" alt="Screenshot 2026-12-05 alle 23 42 09" src="https://github.com/user-attachments/assets/610534ad-02a7-425f-bbf8-e710c25d5ca1" />
<img width="1255" height="853" alt="Screenshot 2026-12-05 alle 23 39 41" src="https://github.com/user-attachments/assets/8d7cbb63-73f0-4200-b6ba-4f9017aa1134" />

---

## Schema elettrico

<img width="2339" height="1654" alt="dgsynth_schema_completo" src="https://github.com/user-attachments/assets/1361fcaa-f98f-4463-8663-a519e6eca886" />

Lo schema è disponibile anche in PDF: **Schema.pdf**.

---

## Montaggio

### 1. Modulo JC4880P443: rimuovere R70 e R75

Prima di tutto vanno **dissaldate le resistenze SMD R70 e R75** sul retro del modulo, vicino al connettore JST a 4 poli (riquadro rosso nell'immagine).

<img width="1430" height="870" alt="dgsynth_schema_modulo_jc4880p443" src="https://github.com/user-attachments/assets/1c2966a3-f8a3-4b52-9d71-4e864cf9ad25" />

Nella stessa immagine si vedono:
- il **connettore JST a 2 poli** per l'altoparlante, in alto;
- il **connettore JST a 4 poli**, in basso;
- l'**header a 26 poli** su cui arrivano DAC ed encoder, a destra.

### 2. DAC PCM5102A

Il PCM5102A si collega all'header a 26 poli. Sul **retro** della schedina vanno impostati i **4 jumper H1L–H4L** come mostrato in figura.

<img width="1040" height="310" alt="dgsynth_schema_dac_pcm5102a" src="https://github.com/user-attachments/assets/aed4cd8b-70fb-4649-a474-5f65654ae32b" />

| PCM5102A | Funzione |
|---|---|
| VIN | Alimentazione |
| GND | Massa |
| LCK | Word clock (WS) |
| DIN | Dati audio |
| BCK | Bit clock |
| SCK | A massa (il DAC usa il suo PLL interno) |

All'accensione il DAC emette un breve **"bip" a 440 Hz**: se lo senti dall'uscita esterna, è collegato bene.

### 3. Encoder

Sono cinque encoder EC11: il **MASTER DIAL** (con pulsante) e i controller **CTR1–CTR4**. Il comune di ogni encoder va a **massa** e non servono resistenze, perché il firmware usa i pull-up interni.

<img width="1110" height="280" alt="dgsynth_schema_encoder" src="https://github.com/user-attachments/assets/5050eb28-0a27-40ac-bae3-5e9aa38a45ab" />

<img width="500" height="420" alt="dgsynth_schema_master_dial" src="https://github.com/user-attachments/assets/90969264-0869-4809-8672-4fb425458b29" />

Pin predefiniti dei controller:

| Controller | Pin A | Pin B |
|---|---|---|
| CTR1 | GPIO 29 | GPIO 30 |
| CTR2 | GPIO 34 | GPIO 32 |
| CTR3 | GPIO 52 | GPIO 35 |
| CTR4 | GPIO 26 | GPIO 27 |

> ⚠️ **GPIO 34 e 35 sono pin di strapping** (il 35 è anche il tasto BOOT). Se un encoder si trova con il contatto chiuso proprio all'accensione, la scheda può partire in modalità programmazione. Basta girare un po' l'encoder e riavviare.

### 4. Altoparlante e prese USB-C

L'**altoparlante 3070** va sul connettore JST a 2 poli. Le **due prese USB-C da pannello** si collegano ai connettori maschi volanti, che si innestano nelle porte USB-C del modulo: così le prese sono accessibili dall'esterno del case.

<img width="1090" height="700" alt="dgsynth_schema_usbc_altoparlante" src="https://github.com/user-attachments/assets/5dee9d53-699a-48fa-bd2e-3159385a2c44" />


### 5. microSD

Inserisci la microSD (formattata **FAT32**) nello slot del modulo.

<img width="729" height="552" alt="Screenshot 2026-12-05 alle 23 45 46" src="https://github.com/user-attachments/assets/10595f66-8128-4891-a566-9da7a4c64031" />
<img width="700" height="444" alt="Screenshot 2026-12-05 alle 23 45 59" src="https://github.com/user-attachments/assets/a71a9629-ae70-4273-8282-854512e33059" />

---

## Programmazione

### Arduino IDE

1. Installa il core **esp32** di Espressif dal Gestore schede.
2. Seleziona la scheda **ESP32P4 Dev Module**.
3. Imposta il menu **Strumenti** così:

| Opzione | Valore |
|---|---|
| USB CDC On Boot | **Disabled** |
| Chip Variant | **Before v3.00** |
| Core Debug Level | None |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Flash Frequency | 80MHz |
| Flash Mode | QIO |
| Flash Size | **16MB (128Mb)** |
| JTAG Adapter | Disabled |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** |
| PSRAM | **Enabled** |
| Upload Mode | UART0 / Hardware CDC |
| Upload Speed | 921600 |
| USB Mode | **USB-OTG (TinyUSB)** |

4. Apri `dg_synth.ino` e clicca **Upload**.

> **USB Mode deve essere "USB-OTG (TinyUSB)"**: solo così la scheda compare al computer come periferica MIDI. Con "Hardware CDC and JTAG" il MIDI USB si disattiva da solo.

### Programmazione dal browser

Il firmware si può caricare anche senza Arduino IDE, dalla pagina **WEB Programming** indicata nella descrizione del video.

https://davidegatti.altervista.org/installaEsp32.php?progetto=DGSynth 


### Ricaricare il firmware senza premere BOOT

Una volta installato il firmware, non serve più aprire il case per premere BOOT:

- tieni premuto il **titolo DG-SYNTH** sullo schermo per **3 secondi**, oppure
- invia il comando dalla pagina `dgsynth_receiver.html`.

La scheda mostra **FLASH MODE** e si riavvia in modalità programmazione. Clicca **Upload** nell'IDE e, a caricamento finito, premi **RESET**.

---

## Primo avvio

All'accensione DG-SYNTH:
1. misura le prestazioni della scheda (voci ed effetti) e calcola quante voci può suonare;
2. emette il "bip" di prova sull'uscita esterna;
3. carica il pannello e l'ultimo suono usato.

Il titolo sullo schermo mostra il nome della scheda, ad esempio **DG-SYNTH.00**.

---

## Uso

### Gesti principali

| Gesto | Azione |
|---|---|
| Tocco su una manopola o un pulsante | Seleziona o regola il controllo |
| Manopola principale | Regola il controllo selezionato |
| Scorrimento verso l'**alto** | Apre la **DRUM STATION** |
| Scorrimento verso il **basso** | Apre il **MIDI PLAYER** |
| Titolo **DG-SYNTH** tenuto premuto 3 s | Modalità programmazione (FLASH MODE) |
| Tocco sul testo di rete accanto al titolo | Schermata WiFi |
| VU meter tenuto premuto | Cambia lo stile del meter |

### Sequencer

Il sequencer a **16 passi** suona con il preset corrente. Con la trasposizione attiva, i tasti suonati sulla tastiera (a schermo o MIDI) spostano la sequenza di tonalità invece di suonare note.

### DRUM STATION

Drum machine con pattern modificabili. I pattern si salvano da soli nella memoria della scheda, a batteria ferma.

### MIDI PLAYER

Riproduce i file MIDI dalla microSD:
- la parte di batteria (canale 10) suona con il kit interno;
- il tasto **NO FX** spegne temporaneamente gli effetti senza cambiare il preset;
- un brano si può **esportare in WAV** sulla microSD, con il suono del preset scelto.

### Menu SETTINGS

| Voce | Funzione |
|---|---|
| SYNTH MODEL | Modello del pannello: DG-SYNTH o Prophet-5 |
| CONTROLLER ASSIGN | Assegna un parametro a ciascuno dei controller CTR1–CTR4 |
| DEVICE ID | Numero della scheda (00–99), che compare nel nome |
| LANGUAGE | Inglese o italiano |
| TOUCH KNOBS | Comportamento delle manopole a schermo |
| SYSTEM | Informazioni di sistema e diagnostica |
| FACTORY RESET | Riporta i preset a quelli di fabbrica |

---

## WiFi e controllo dal browser

Il WiFi passa dall'ESP32-C6 integrato nel modulo. La rete si configura in tre modi:

- **dal display**: tocca il testo di rete accanto al titolo, scegli la rete e inserisci la password con la tastiera a schermo;
- **dal computer**: con la pagina `dgsynth_receiver.html`, collegando la scheda via USB;
- **nel codice**: scrivendo nome e password della rete nel file `wifi_config.h`.

Una volta collegato, l'**indirizzo IP** compare accanto al titolo. Aprendolo nel browser si trovano:

- il **pannello web**, per regolare il suono, caricare e salvare preset e avviare il sequencer;
- il **file manager** della microSD, all'indirizzo `http://<IP>/files`.

Sulla rete la scheda si chiama **dgsynth-XX**, dove XX è il Device ID.

<!-- ![Pannello web](images/dgsynth_web.jpg) -->

---

## MIDI

| Ingresso | Note |
|---|---|
| **USB-MIDI** | Porta USB-C ad alta velocità. Il computer vede la periferica **DG-SYNTH.XX** |

Messaggi riconosciuti:
- **Note On / Note Off**, anche dalla tastiera a schermo;
- **Program Change**: richiama i preset;
- **CC 7**: volume generale;
- **CC** sui parametri del suono, che muovono anche le manopole a schermo;
- **CC 117, 118, 119**: comandi usati dalla pagina `dgsynth_receiver.html` (informazioni di rete, modalità programmazione, esportazione dei preset).

---

## microSD

La microSD (**FAT32**) serve per:
- i file MIDI del **MIDI PLAYER**;
- i file **WAV** esportati;
- il **file manager** via WiFi.

Senza microSD il sintetizzatore funziona comunque.

---

## Più DG-SYNTH insieme

Ogni scheda ha un **Device ID** da 00 a 99 (SETTINGS → DEVICE ID). Il numero compare:
- nel nome USB-MIDI (**DG-SYNTH.07**, ad esempio);
- nel nome di rete (**dgsynth-07**);
- nel titolo sullo schermo.

Ogni scheda ha anche un numero di serie USB unico, così il computer non le confonde. Con ID diversi puoi collegare più DG-SYNTH allo stesso computer e suonarli insieme come un piccolo rack.

---

## Diagnostica e risoluzione dei problemi

### Avvio pulito
Tieni premuta la **manopola principale** all'accensione: il synth parte senza ripristinare l'ultimo suono e senza WiFi né microSD. Sullo schermo compare **SAFE START** per qualche secondo.

### Protezione dai riavvii continui
Se la scheda si riavvia più volte per un errore, all'avvio successivo parte in modalità sempre più ridotta (**SAFE MODE 1, 2, 3**):
1. senza ultimo suono, WiFi e microSD, e con lo schermo meno luminoso;
2. anche senza memoria dei preset;
3. solo audio e MIDI, senza display.

### Bip diagnostici
Dopo un crash la scheda segnala cosa è successo con dei bip. Prima suona il **motivo**, poi, dopo una pausa, il **punto dell'avvio** in cui si era arrivati.

| Bip (motivo) | Significato |
|---|---|
| 1 | Alimentazione insufficiente (brownout) |
| 2 | Crash |
| 3 | Watchdog interrupt |
| 4 | Watchdog task |
| 5 | Altro watchdog |

| Bip (punto) | Fase |
|---|---|
| 1 | Avvio |
| 2 | Motore DSP |
| 3 | Audio |
| 4 | Display |
| 5 | Memoria dei preset |
| 6 | Preset di fabbrica |
| 7 | Pannello e ultimo suono |
| 8 | Touch e USB |
| 9 | In funzione |

### Schermata SYSTEM
In **SETTINGS → SYSTEM** trovi:
- versione del firmware;
- Device ID e stato del touch;
- motivo dell'ultimo reset;
- stato degli encoder (girando un encoder il suo contatore deve salire; se non sale, controlla il cablaggio);
- memoria libera, carico del processore audio e blocchi audio in ritardo;
- dati dell'ultimo crash, se registrato.

### Problemi comuni

| Problema | Cosa controllare |
|---|---|
| Lo schermo si vede ma non risponde al tocco (scritta **NO TOUCH**) | Cablaggio: un encoder o un filo in corto può bloccare il touch |
| La scheda si riavvia quando il volume dell'altoparlante è alto | Alimentazione insufficiente: usa un alimentatore migliore o abbassa `PV_SPK_MAX` |
| La scheda parte in modalità programmazione da sola | Un encoder su GPIO 34/35 è in posizione chiusa: giralo e riavvia |
| Il computer non vede il MIDI | **USB Mode** deve essere *USB-OTG (TinyUSB)*; usa la porta USB-C ad alta velocità |
| Il MIDI DIN non funziona | Controlla che il controller 3 non sia attivo (GPIO 52) |
| La scheda si riavvia di continuo con dati vecchi | Cambia `PV_STORAGE_FORMAT_ID` (vedi sotto) |

---

## Opzioni avanzate del firmware

All'inizio di `dg_synth.ino`:

| Impostazione | Funzione |
|---|---|
| `PV_STORAGE_FORMAT_ID` | Se lo cambi (es. da 0 a 1) e ricarichi il firmware, la memoria dei preset viene cancellata e ricreata con i 99 preset di fabbrica. Il WiFi salvato non si cancella |
| `PV_CTLn_A` / `PV_CTLn_B` | Pin del controller n (1–4) |
| `PV_CTLn_ON` | `0` disattiva il controller n |
| `PV_CTLn_REV` | `1` inverte il senso di rotazione del controller n |
| `PV_SCOPE` | `1` mostra l'oscilloscopio, `0` lo nasconde |
| `PV_SCOPE_POST_FX` | `0` oscilloscopio sul suono puro, `1` sul suono dopo gli effetti |
| `PV_WIFI` | `1` WiFi attivo, `0` disattivato |
| `PV_EXT_I2S` | `1` attiva l'uscita sul DAC esterno |
| `PV_EXT_BEEP` | `1` "bip" di prova all'avvio sull'uscita esterna |
| `PV_EXT_TEST_TONE` | `1` invia un La 440 continuo all'uscita esterna, per verificare disturbi |
| `PV_EXT_MCK` | Pin che fornisce il clock al PCM5102A (`-1` = nessuno, SCK a massa) |
| `PV_SPK_MAX` / `PV_EXT_MAX` | Livello massimo dell'altoparlante e dell'uscita esterna |
| `PV_DMA_COUNT` | Buffer audio: meno buffer = meno latenza |
| `PV_DIAG` | `1` attiva i contatori di diagnostica accanto al titolo |

---

## Crediti

- **Davide Gatti** — [Survival Hacking](https://www.survivalhacking.it): progetto, hardware e firmware
- **Marco Prunca**: co-autore e design

## Licenza

Questo progetto è distribuito con licenza
**Creative Commons – Attribuzione – Non Commerciale 4.0 Internazionale (CC BY-NC 4.0)**.

Puoi condividerlo e modificarlo liberamente, **citando l’autore**
(Davide Gatti / [survivalhacking](https://github.com/survivalhacking)) e **senza scopi commerciali**.

🔗 [https://creativecommons.org/licenses/by-nc/4.0/](https://creativecommons.org/licenses/by-nc/4.0/)

<br>

<p align="center">⬆️ <a href="#italiano">Torna all'inizio</a> · 🇬🇧 <a href="#english">English version</a></p>

---
---

<a name="english"></a>

# 🇬🇧 DG-SYNTH — English

🇮🇹 *[Vai alla versione italiana](#italiano)*

**Polyphonic synthesizer based on ESP32-P4, with a 4.3" touchscreen and a 3D-printed case**

A project by **Davide Gatti ([www.survivalhacking.it](https://www.survivalhacking.it))** and **Marco Prunca**
Firmware version **1.0** — November 17, 2026

🎬 **Project video:** [DG029 - Ho costruito un sintetizzatore con un ESP32 e la stampa 3D!](https://youtu.be/GCtIBCy4dyo) *(in Italian)*

<img width="702" height="508" alt="Screenshot 2026-12-05 alle 23 29 59" src="https://github.com/user-attachments/assets/96d5b2ec-9f70-4732-9ad3-d7cd8a48d8f8" />

---

## Contents

- [What it is](#what-it-is)
- [Features](#features)
- [Bill of materials](#bill-of-materials)
- [3D-printed case](#3d-printed-case)
- [Schematic](#schematic)
- [Assembly](#assembly)
- [Programming](#programming)
- [First boot](#first-boot)
- [Usage](#usage)
- [WiFi and browser control](#wifi-and-browser-control)
- [MIDI](#midi-1)
- [microSD](#microsd-1)
- [Multiple DG-SYNTHs together](#multiple-dg-synths-together)
- [Diagnostics and troubleshooting](#diagnostics-and-troubleshooting)
- [Advanced firmware options](#advanced-firmware-options)
- [Credits](#credits)

---

## What it is

DG-SYNTH is a complete synthesizer built around the **Guition JC4880P443** module. The module carries an ESP32-P4, a 4.3" touch display and an ESP32-C6 for WiFi. The case is **3D printed**, with wood-effect sides and custom knobs.

The control panel is drawn on the screen and can be adjusted **with your finger** or with **five physical knobs** (one main knob and four assignable ones). Sound comes out of the **built-in speaker** and, at the same time, from a **high-quality stereo output** on a PCM5102A DAC.

You can play it from the **on-screen keyboard**, from a **MIDI keyboard** connected via USB or DIN socket, or with the built-in **16-step sequencer**, **drum machine** and **MIDI file player**.

<!-- ![Panel](images/dgsynth_pannello.jpg) -->

---

## Features

### Sound engine
- **Up to 8-voice polyphony**, with **mono**, **unison** and **polyphonic** modes
- **Two oscillators** with several waveforms (pulse included), a **sub-oscillator** and a **noise generator**
- **Cross-modulation** between the oscillators
- Moog-style (low-pass) or **band-pass** **filter**, with resonance and its own envelope
- **ADSR envelope** for amplitude
- **48 kHz** sample rate
- **Automatic voice limiter**: at startup the firmware measures how much each voice and each effect costs on the actual board, and sets the number of voices so the sound never drops out. The limit only changes during silence, never in the middle of a note.

### Effects
- **Chorus**, **flanger**, **delay** (ping-pong too) and **reverb**, all usable at the same time
- The delay lines live in PSRAM, so they don't weigh on main memory

### Presets
- **99 factory presets**, built into the firmware and always available
- Save your own **user presets**, which take priority over the factory ones
- The **last sound** used is saved automatically after a few quiet seconds and restored at power-on
- **Factory reset** from the SETTINGS menu
- Preset changes via MIDI too (Program Change)

### Interface
- **Touch panel** with virtual knobs and buttons
- Two panel models, selectable from **SETTINGS → SYNTH MODEL**: **DG-SYNTH** and **Prophet-5**
- Real-time **oscilloscope** next to the title
- **VU meter** with several styles (long-press the meter to switch)
- Multi-touch **on-screen keyboard**, so you can play chords too
- **16-step sequencer**, with transposition from the keyboard
- **DRUM STATION** (swipe up): drum machine with savable patterns
- **MIDI PLAYER** (swipe down): plays MIDI files from the microSD
- Menus in **English** and **Italian** (SETTINGS → LANGUAGE)
- On-screen knobs adjustable by dragging your finger (SETTINGS → TOUCH KNOBS)

### Physical controls
- **Main knob** (MASTER DIAL), an EC11 encoder with push button: adjusts the selected control
- **4 controllers** (CTR1–CTR4), assignable to any parameter from **SETTINGS → CONTROLLER ASSIGN**. On first boot they are assigned to cutoff, resonance, filter envelope amount and volume.
- Values from the knobs reach the sound through a smooth ramp, with no steps or crackles

### Audio outputs
- Built-in **speaker** (mono) through the board's ES8311 codec, with its own volume (**SPK** knob)
- 32-bit **stereo output** on a **PCM5102A** DAC, with a separate volume (**OUT** knob)

### Connectivity
- **Native USB-MIDI**: the computer sees the board as a MIDI device, no drivers needed
- **WiFi** with a **web panel** to control the synth from a browser and a **file manager** for the microSD
- Multiple DG-SYNTHs on the same computer or network, each with its own name

---

## Bill of materials

| Component | Qty | Link |
|---|---|---|
| Guition **JC4880P443** module (ESP32-P4, 4.3" touch display, ESP32-C6) | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4UY8F81) |
| **PCM5102A** audio DAC | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4nlW14J) |
| **EC11** encoder with 15 mm shaft | 5 | [AliExpress](https://s.click.aliexpress.com/e/_c3yYvOKJ) |
| **3070** speaker | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c4NQslWX) · [Amazon](https://amzn.to/48bumpJ) |
| 6-pin panel-mount USB-C connector | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c4V9HRJx) |
| 4-pin USB-C male cable connector | 2 | [AliExpress](https://s.click.aliexpress.com/e/_c2RgfDfL) |
| JST 1.25 mm cable, 10 cm, 2-pin | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DBzkKsz) |
| JST 1.25 mm cable, 10 cm, 4-pin | 1 | [AliExpress](https://s.click.aliexpress.com/e/_DF72N8Z) |
| 26-pin female header | 1 | [AliExpress](https://s.click.aliexpress.com/e/_c34HB69z) |
| **PLA** filament for the case | — | [Filamentor](https://filamentor.io/?ref=survivalhacking) |
| Anycubic Kobra S1 MAX printer | — | [Anycubic](https://tinyurl.com/DGS1MAXC) |


Optional: the MIDI DIN input needs an input circuit with an optocoupler.

---

## 3D-printed case

The case, the sides and the knobs are printed in **PLA**. The sides are in wood-effect PLA, finished with **wood stain**. In the video the parts are printed on an **Anycubic Kobra S1 Max**.

<img width="914" height="646" alt="Screenshot 2026-12-05 alle 23 42 09" src="https://github.com/user-attachments/assets/610534ad-02a7-425f-bbf8-e710c25d5ca1" />
<img width="1255" height="853" alt="Screenshot 2026-12-05 alle 23 39 41" src="https://github.com/user-attachments/assets/8d7cbb63-73f0-4200-b6ba-4f9017aa1134" />

---

## Schematic

<img width="2339" height="1654" alt="dgsynth_schema_completo" src="https://github.com/user-attachments/assets/1361fcaa-f98f-4463-8663-a519e6eca886" />

The schematic is also available as a PDF: **Schema.pdf**.

---

## Assembly

### 1. JC4880P443 module: remove R70 and R75

First of all, **desolder the SMD resistors R70 and R75** on the back of the module, near the 4-pin JST connector (red box in the picture).

<img width="1430" height="870" alt="dgsynth_schema_modulo_jc4880p443" src="https://github.com/user-attachments/assets/1c2966a3-f8a3-4b52-9d71-4e864cf9ad25" />

The same picture also shows:
- the **2-pin JST connector** for the speaker, at the top;
- the **4-pin JST connector**, at the bottom;
- the **26-pin header** where the DAC and the encoders connect, on the right.

### 2. PCM5102A DAC

The PCM5102A connects to the 26-pin header. On the **back** of the small board, set the **4 jumpers H1L–H4L** as shown in the picture.

<img width="1040" height="310" alt="dgsynth_schema_dac_pcm5102a" src="https://github.com/user-attachments/assets/aed4cd8b-70fb-4649-a474-5f65654ae32b" />

| PCM5102A | Function |
|---|---|
| VIN | Power |
| GND | Ground |
| LCK | Word clock (WS) |
| DIN | Audio data |
| BCK | Bit clock |
| SCK | To ground (the DAC uses its internal PLL) |

At power-on the DAC plays a short **440 Hz "beep"**: if you hear it from the external output, it's wired correctly.

### 3. Encoders

There are five EC11 encoders: the **MASTER DIAL** (with push button) and the controllers **CTR1–CTR4**. The common pin of each encoder goes to **ground**. No resistors are needed, because the firmware uses the internal pull-ups.

<img width="1110" height="280" alt="dgsynth_schema_encoder" src="https://github.com/user-attachments/assets/5050eb28-0a27-40ac-bae3-5e9aa38a45ab" />

<img width="500" height="420" alt="dgsynth_schema_master_dial" src="https://github.com/user-attachments/assets/90969264-0869-4809-8672-4fb425458b29" />

Default controller pins:

| Controller | Pin A | Pin B |
|---|---|---|
| CTR1 | GPIO 29 | GPIO 30 |
| CTR2 | GPIO 34 | GPIO 32 |
| CTR3 | GPIO 52 | GPIO 35 |
| CTR4 | GPIO 26 | GPIO 27 |

> ⚠️ **GPIO 34 and 35 are strapping pins** (35 is also the BOOT button). If an encoder happens to rest with its contact closed at power-on, the board may start in programming mode. Just turn the encoder a little and restart.

### 4. Speaker and USB-C sockets

The **3070 speaker** goes on the 2-pin JST connector. The **two panel-mount USB-C sockets** connect to the male cable connectors, which plug into the module's USB-C ports. This way the sockets are reachable from outside the case.

<img width="1090" height="700" alt="dgsynth_schema_usbc_altoparlante" src="https://github.com/user-attachments/assets/5dee9d53-699a-48fa-bd2e-3159385a2c44" />


### 5. microSD

Insert the microSD card (formatted **FAT32**) into the module's slot.

<img width="729" height="552" alt="Screenshot 2026-12-05 alle 23 45 46" src="https://github.com/user-attachments/assets/10595f66-8128-4891-a566-9da7a4c64031" />
<img width="700" height="444" alt="Screenshot 2026-12-05 alle 23 45 59" src="https://github.com/user-attachments/assets/a71a9629-ae70-4273-8282-854512e33059" />

---

## Programming

### Arduino IDE

1. Install the Espressif **esp32** core from the Boards Manager.
2. Select the **ESP32P4 Dev Module** board.
3. Set the **Tools** menu as follows:

| Option | Value |
|---|---|
| USB CDC On Boot | **Disabled** |
| Chip Variant | **Before v3.00** |
| Core Debug Level | None |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Flash Frequency | 80MHz |
| Flash Mode | QIO |
| Flash Size | **16MB (128Mb)** |
| JTAG Adapter | Disabled |
| USB Firmware MSC On Boot | Disabled |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** |
| PSRAM | **Enabled** |
| Upload Mode | UART0 / Hardware CDC |
| Upload Speed | 921600 |
| USB Mode | **USB-OTG (TinyUSB)** |

4. Open `dg_synth.ino` and click **Upload**.

> **USB Mode must be "USB-OTG (TinyUSB)"**: only then does the board show up on the computer as a MIDI device. With "Hardware CDC and JTAG", USB MIDI turns itself off.

### Programming from the browser

You can also flash the firmware without the Arduino IDE, from the **WEB Programming** page linked in the video description.

https://davidegatti.altervista.org/installaEsp32.php?progetto=DGSynth 


### Reflashing without pressing BOOT

Once the firmware is installed, you no longer need to open the case to press BOOT:

- long-press the **DG-SYNTH title** on the screen for **3 seconds**, or
- send the command from the `dgsynth_receiver.html` page.

The board shows **FLASH MODE** and restarts in programming mode. Click **Upload** in the IDE and, when the upload is done, press **RESET**.

---

## First boot

At power-on DG-SYNTH:
1. measures the board's performance (voices and effects) and works out how many voices it can play;
2. plays the test "beep" on the external output;
3. loads the panel and the last sound used.

The title on the screen shows the board's name, for example **DG-SYNTH.00**.

---

## Usage

### Main gestures

| Gesture | Action |
|---|---|
| Tap a knob or button | Selects or adjusts the control |
| Main knob | Adjusts the selected control |
| Swipe **up** | Opens the **DRUM STATION** |
| Swipe **down** | Opens the **MIDI PLAYER** |
| Long-press the **DG-SYNTH** title for 3 s | Programming mode (FLASH MODE) |
| Tap the network text next to the title | WiFi screen |
| Long-press the VU meter | Changes the meter style |

### Sequencer

The **16-step** sequencer plays with the current preset. With transposition on, keys played on the keyboard (on-screen or MIDI) transpose the sequence instead of playing notes.

### DRUM STATION

Drum machine with editable patterns. Patterns are saved automatically to the board's memory when the drums are stopped.

### MIDI PLAYER

Plays MIDI files from the microSD:
- the drum part (channel 10) plays on the built-in kit;
- the **NO FX** button temporarily turns off the effects without changing the preset;
- a song can be **exported to WAV** on the microSD, using the sound of the chosen preset.

### SETTINGS menu

| Item | Function |
|---|---|
| SYNTH MODEL | Panel model: DG-SYNTH or Prophet-5 |
| CONTROLLER ASSIGN | Assigns a parameter to each of the CTR1–CTR4 controllers |
| DEVICE ID | Board number (00–99), shown in its name |
| LANGUAGE | English or Italian |
| TOUCH KNOBS | Behaviour of the on-screen knobs |
| SYSTEM | System information and diagnostics |
| FACTORY RESET | Restores the factory presets |

---

## WiFi and browser control

WiFi goes through the ESP32-C6 built into the module. There are three ways to set up the network:

- **from the display**: tap the network text next to the title, pick the network and enter the password with the on-screen keyboard;
- **from the computer**: with the `dgsynth_receiver.html` page, with the board connected via USB;
- **in the code**: by writing the network name and password in the `wifi_config.h` file.

Once connected, the **IP address** appears next to the title. Open it in a browser to find:

- the **web panel**, to tweak the sound, load and save presets and start the sequencer;
- the microSD **file manager**, at `http://<IP>/files`.

On the network the board is called **dgsynth-XX**, where XX is the Device ID.

<!-- ![Web panel](images/dgsynth_web.jpg) -->

---

## MIDI

| Input | Notes |
|---|---|
| **USB-MIDI** | High-speed USB-C port. The computer sees the device as **DG-SYNTH.XX** |

Supported messages:
- **Note On / Note Off**, also from the on-screen keyboard;
- **Program Change**: recalls presets;
- **CC 7**: master volume;
- **CC** on the sound parameters, which also move the on-screen knobs;
- **CC 117, 118, 119**: commands used by the `dgsynth_receiver.html` page (network info, programming mode, preset export).

---

## microSD

The microSD card (**FAT32**) is used for:
- MIDI files for the **MIDI PLAYER**;
- exported **WAV** files;
- the **file manager** over WiFi.

The synthesizer works without a microSD too.

---

## Multiple DG-SYNTHs together

Each board has a **Device ID** from 00 to 99 (SETTINGS → DEVICE ID). The number appears:
- in the USB-MIDI name (**DG-SYNTH.07**, for example);
- in the network name (**dgsynth-07**);
- in the title on the screen.

Each board also has a unique USB serial number, so the computer never mixes them up. With different IDs you can connect several DG-SYNTHs to the same computer and play them together like a small rack.

---

## Diagnostics and troubleshooting

### Clean start
Hold down the **main knob** at power-on: the synth starts without restoring the last sound and without WiFi or microSD. **SAFE START** appears on the screen for a few seconds.

### Boot-loop protection
If the board restarts several times because of an error, on the next boot it starts in increasingly reduced modes (**SAFE MODE 1, 2, 3**):
1. without the last sound, WiFi and microSD, and with a dimmer screen;
2. also without preset memory;
3. audio and MIDI only, without the display.

### Diagnostic beeps
After a crash the board reports what happened with beeps. First it plays the **reason**, then, after a pause, the **boot stage** it had reached.

| Beeps (reason) | Meaning |
|---|---|
| 1 | Insufficient power (brownout) |
| 2 | Crash |
| 3 | Interrupt watchdog |
| 4 | Task watchdog |
| 5 | Other watchdog |

| Beeps (stage) | Stage |
|---|---|
| 1 | Startup |
| 2 | DSP engine |
| 3 | Audio |
| 4 | Display |
| 5 | Preset memory |
| 6 | Factory presets |
| 7 | Panel and last sound |
| 8 | Touch and USB |
| 9 | Running |

### SYSTEM screen
**SETTINGS → SYSTEM** shows:
- firmware version;
- Device ID and touch status;
- reason for the last reset;
- encoder status (when you turn an encoder its counter should go up; if it doesn't, check the wiring);
- free memory, audio processor load and late audio blocks;
- data from the last crash, if one was recorded.

### Common problems

| Problem | What to check |
|---|---|
| The screen shows but doesn't respond to touch (**NO TOUCH** message) | Wiring: a shorted encoder or wire can block the touch controller |
| The board restarts when the speaker volume is high | Insufficient power: use a better power supply or lower `PV_SPK_MAX` |
| The board starts in programming mode by itself | An encoder on GPIO 34/35 is resting closed: turn it and restart |
| The computer doesn't see the MIDI device | **USB Mode** must be *USB-OTG (TinyUSB)*; use the high-speed USB-C port |
| MIDI DIN doesn't work | Make sure controller 3 is not enabled (GPIO 52) |
| The board keeps restarting with old data | Change `PV_STORAGE_FORMAT_ID` (see below) |

---

## Advanced firmware options

At the top of `dg_synth.ino`:

| Setting | Function |
|---|---|
| `PV_STORAGE_FORMAT_ID` | If you change it (e.g. from 0 to 1) and reflash, the preset memory is erased and recreated with the 99 factory presets. Saved WiFi settings are kept |
| `PV_CTLn_A` / `PV_CTLn_B` | Pins of controller n (1–4) |
| `PV_CTLn_ON` | `0` disables controller n |
| `PV_CTLn_REV` | `1` reverses the rotation direction of controller n |
| `PV_SCOPE` | `1` shows the oscilloscope, `0` hides it |
| `PV_SCOPE_POST_FX` | `0` oscilloscope on the dry sound, `1` on the sound after effects |
| `PV_WIFI` | `1` WiFi on, `0` off |
| `PV_EXT_I2S` | `1` enables the output on the external DAC |
| `PV_EXT_BEEP` | `1` test "beep" at startup on the external output |
| `PV_EXT_TEST_TONE` | `1` sends a continuous 440 Hz A to the external output, to check for noise |
| `PV_EXT_MCK` | Pin that supplies the clock to the PCM5102A (`-1` = none, SCK to ground) |
| `PV_SPK_MAX` / `PV_EXT_MAX` | Maximum level of the speaker and of the external output |
| `PV_DMA_COUNT` | Audio buffers: fewer buffers = lower latency |
| `PV_DIAG` | `1` shows the diagnostic counters next to the title |

---

## Credits

- **Davide Gatti** — [Survival Hacking](https://www.survivalhacking.it): project, hardware and firmware
- **Marco Prunca**: co-author and design

## License

This project is released under the
**Creative Commons – Attribution – NonCommercial 4.0 International (CC BY-NC 4.0)** license.

You are free to share and adapt it, as long as you **credit the author**
(Davide Gatti / [survivalhacking](https://github.com/survivalhacking)) and **do not use it for commercial purposes**.

🔗 [https://creativecommons.org/licenses/by-nc/4.0/](https://creativecommons.org/licenses/by-nc/4.0/)

<br>

<p align="center">⬆️ <a href="#english">Back to top</a> · 🇮🇹 <a href="#italiano">Versione italiana</a></p>
