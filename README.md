# HTY_LFBS — Documentazione Tecnica

## Un'opera di Davide Sgambaro

**“Hey there you, looking for a brighter season”** è un'opera di **Davide Sgambaro**.
Il concetto, l'opera artistica e i diritti sull'installazione appartengono integralmente a lui.

**Questa repo non è l'opera: contiene solo la sua documentazione tecnica.** Descrive l'elettronica e il software del dispositivo che la fa funzionare: un controller DMX che fa lampeggiare una frase in codice Morse su una luce, di notte, a intervalli casuali.

La progettazione e realizzazione **tecnica, elettronica e software** del dispositivo sono state eseguite da **Dario Capello**, che ne detiene la paternità intellettuale limitatamente a tali componenti.

> ⚠️ **Avvertenza**: la luce è stroboscopica e può indurre crisi in persone fotosensibili. In mostra o in performance segnalarlo sempre al pubblico.

<img src="docs/img/pcb-3d-iso.png" alt="Render 3D della scheda" width="640">

---

## Licenze

### Licenza per le componenti tecniche (Hardware)

Tutti i materiali **hardware** inclusi in questa repo — schemi elettronici, PCB, modello 3D, file di produzione e descrizioni funzionali — sono rilasciati da **Dario Capello** sotto licenza
**[CERN Open Hardware Licence Version 2 – Strongly Reciprocal (CERN OHL v2-S)](https://ohwr.org/project/cernohl/wikis/Documents/CERN-OHL-version-2)**.
Testo completo: [LICENSE-HARDWARE.txt](LICENSE-HARDWARE.txt).

**Diritti e doveri principali:**
- Sei libero di **usare, copiare, modificare e distribuire** questo materiale.
- Qualsiasi versione modificata o derivata deve essere **rilasciata con la stessa licenza (OHL v2-S)**.
- Devi **riconoscere l'autore originale** (Dario Capello).
- Non puoi rendere proprietario o chiuso un derivato di questo progetto.

### Licenza per il software / firmware

Il codice sorgente (lo sketch Arduino in `firmware/`) è rilasciato da **Dario Capello** sotto licenza
**[GNU General Public License v3.0 (GPL-3.0)](https://www.gnu.org/licenses/gpl-3.0.html)**.
Testo completo: [LICENSE](LICENSE).

**Diritti e doveri principali:**
- Sei libero di **usare, studiare, modificare e ridistribuire** il codice.
- Ogni versione modificata o derivata deve essere **rilasciata sotto GPL v3 o successiva**.
- È necessario **attribuire la paternità** a Dario Capello come autore originale.
- Il software è fornito **senza alcuna garanzia**.

### Avvertenza sui diritti artistici

La presente licenza si applica **esclusivamente ai componenti tecnici** (hardware e software) del progetto.
L'opera artistica “Hey there you, looking for a brighter season”, il suo concetto e ogni elemento estetico o visivo restano di proprietà esclusiva di **Davide Sgambaro** e/o dei suoi rappresentanti o galleria.
Qualsiasi uso, riproduzione o esposizione dell'opera completa deve essere concordato con l'artista.

---

## Contatti

Per informazioni tecniche, richieste di manutenzione o chiarimenti sul funzionamento delle parti non incluse in questo file, contattare:
**dariocapello97@gmail.com**

---

## Componenti

### 1. ESP32-C3 Supermini (U1)
- **Pin utilizzati:** GPIO4 (TX DMX), GPIO5 (SDA), GPIO6 (SCL), 5V, 3V3, GND
- **Funzione:** microcontrollore principale; genera il segnale DMX, legge l'orologio e serve la pagina web di configurazione (WiFi).
- **Nota:** si alimenta dalla porta USB-C; il suo pin 5V alimenta U2 e il modulo DMX, il suo pin 3V3 alimenta l'orologio.

### 2. SN74AHCT125N (U2)
- **Pin utilizzati:** 1A, 1Y, 1OE̅ (a GND), VCC, GND
- **Funzione:** level shifter 3,3 V → 5 V, porta il segnale dell'ESP32 al livello richiesto dal modulo DMX.
- **Nota:** i canali 2, 3 e 4 non sono usati; i loro ingressi OE̅ sono a +5 V.

### 3. Condensatore ceramico 100 nF (C1)
- **Funzione:** disaccoppiamento dell'alimentazione di U2, tra +5 V e GND.

### 4. Modulo orologio DS3231 (RTC_DS1)
- **Pin utilizzati:** GND, VCC (3,3 V), SDA, SCL
- **Funzione:** tiene l'ora anche senza alimentazione grazie alla batteria tampone (CR2032).

### 5. Modulo DMX con SN75176A (DMX1, es. Whadda WPM432)
- **Pin utilizzati:** GND, VCC (5 V), SIG
- **Funzione:** transceiver RS-485 che porta il segnale DMX al connettore XLR-3 e alla luce.
- **Nota:** il pin CN non è collegato; DE/RE del modulo sono fissi in trasmissione.

### 6. Connettore XLR-3 maschio
- **Funzione:** uscita DMX verso il fixture.
- **Nota:** se il fixture è l'ultimo della catena, terminare la linea con 110 Ω tra i pin dati.

### 7. Fixture DMX (es. Stairville LED Flash LF12)
- **Funzione:** la luce stroboscopica. Il firmware pilota il canale dimmer (acceso/spento in Morse) e fino a 4 canali extra con valore fisso. Mappa canali del LF12 in [firmware/README.md](firmware/README.md#esempio-stairville-led-flash-lf12).

### Scheda (PCB)

Circuito stampato di 25,65 × 132,16 mm, progettato con KiCad 10, che riunisce tutti i componenti. Ordinabile a JLCPCB con il file in [hardware/gerber/](hardware/gerber/).

| <img src="docs/img/pcb-3d-top.png" alt="PCB dall'alto" width="120"> | Render 3D generato dal file KiCad. Dall'alto verso il basso: ESP32-C3, orologio DS3231, level shifter U2 con C1, modulo DMX e connettore XLR. |
|---|---|

Il contenitore, con il progetto Fusion 360 completo, è in [hardware/enclosure/](hardware/enclosure/). I modelli 3D si ruotano direttamente su GitHub: [fondo](hardware/enclosure/print/enclosure_corpo1_fondo.stl) e [guscio](hardware/enclosure/print/enclosure_corpo2_guscio.stl).

<img src="hardware/enclosure/assemblaggio.png" alt="Assemblaggio: vista interna" width="560">

 Altri file: [PDF di assemblaggio](hardware/HTY_LFBS__Assembly.pdf), [BOM interattivo](hardware/bom/ibom.html) (da aprire nel browser), [modello 3D STEP](hardware/HTY_LFBS.step), [note hardware](hardware/README.md).

---

## Schema Elettronico

<img src="docs/img/schema-elettrico.png" alt="Schema elettrico KiCad" width="760">

<img src="docs/img/schema-blocchi.svg" alt="Schema a blocchi" width="900">

## Connessioni Elettriche

- **Alimentazione:**
  - La USB-C dell'ESP32-C3 fornisce 5 V: il suo pin 5V è collegato a VCC di U2, a VCC del modulo DMX e a C1.
  - Il pin 3V3 dell'ESP32-C3 alimenta VCC del DS3231.
  - Tutti i GND sono in comune (ESP32, U2, C1, DS3231, modulo DMX).
- **Comunicazione:**
  - GPIO5 (SDA) e GPIO6 (SCL) dell'ESP32-C3 sono collegati a SDA e SCL del DS3231 (I2C).
- **Segnale DMX:**
  - GPIO4 (TX) → ingresso 1A di U2 → uscita 1Y di U2 → pin SIG del modulo DMX → XLR-3.
  - 1OE̅ di U2 a GND (buffer sempre attivo); 2OE̅, 3OE̅, 4OE̅ a +5 V (non usati).

Schemi completi (macchina a stati, sequenza di configurazione, temporizzazione): [docs/architettura.md](docs/architettura.md).

---

## Funzionamento

1. L'orologio DS3231 tiene l'ora anche senza corrente.
2. Dentro la **finestra oraria** scelta (anche a cavallo della mezzanotte) la frase diventa codice Morse e lampeggia su un canale DMX.
3. Finita la frase, il dispositivo aspetta un **tempo casuale** (minimo–massimo minuti) e ricomincia.
4. Tutto si configura da telefono: il dispositivo crea una rete WiFi propria e serve una pagina di configurazione. Nessun cavo dopo il primo caricamento del firmware.

---

## Uso: configurazione dalla pagina web

<img src="docs/img/pagina-web.png" alt="Pagina di configurazione" width="320">

1. **Collegarsi** alla rete WiFi `MorseController` (password in `AP_PASSWORD`, riga 90 dello sketch; **cambiarla** prima di un uso pubblico).
2. **Aprire** `http://192.168.4.1/` nel browser.
3. **Impostare l'ora** con il pulsante «Imposta l'ora di questo dispositivo» (al primo uso o se la batteria dell'orologio è scarica).

   <img src="docs/img/orario.png" alt="Impostazione dell'orario" width="300">

4. **Scrivere la frase** (solo A–Z, 0–9 e spazio, massimo 100 caratteri).

   <img src="docs/img/Frase.png" alt="Frase Morse" width="300">

5. **Scegliere le attese** tra una ripetizione e l'altra.

   <img src="docs/img/Attesa.png" alt="Attesa tra le ripetizioni" width="300">

6. **Impostare i canali DMX**: il canale master (lampeggia in Morse) deve coincidere con l'indirizzo DMX della luce; fino a 4 canali extra con valore fisso (per esempio la velocità dello strobo interno).

   <img src="docs/img/Configurazione.png" alt="Canali DMX" width="300">

7. **Salvare.** I valori restano in memoria anche dopo uno spegnimento.

   <img src="docs/img/Salvataggio.png" alt="Salvataggio" width="300">

Descrizione completa dei campi e risoluzione dei problemi: [firmware/README.md](firmware/README.md).

---

## Software

Il firmware è uno sketch Arduino unico (`firmware/MorseDMXController/MorseDMXController.ino`) che include anche la pagina web.

### Funzionamento del codice

1. **Testo → Morse**: ogni carattere diventa una sequenza di impulsi con temporizzazione a 5 livelli (punto 200 ms, linea 600 ms, pausa tra simboli 200 ms, tra lettere 600 ms, tra parole 1400 ms).
2. **Finestra oraria**: la frase parte solo dentro l'intervallo scelto, gestendo il passaggio di mezzanotte.
3. **Non bloccante**: nessun `delay()`; tutto si basa su `millis()`, così il web server e l'orologio restano sempre reattivi.
4. **Uscita DMX reale** tramite UART con la libreria `esp_dmx`.
5. **Configurazione persistente** in memoria non volatile (NVS).

### Struttura del progetto

```
hty-lfbs/
├── README.md
├── LICENSE                          # GPL-3.0 (software)
├── LICENSE-HARDWARE.txt             # CERN OHL v2-S (hardware)
├── hardware/                        # KiCad, STEP, assemblaggio, BOM, gerber JLCPCB
│   └── enclosure/                   # contenitore: Fusion 360 (.f3d), STEP, 3MF per la stampa
├── firmware/
│   ├── MorseDMXController/
│   │   └── MorseDMXController.ino   # sketch principale
│   └── README.md                    # guida completa al firmware
└── docs/                            # schemi e immagini
```

### Librerie necessarie

- `RTClib` (Adafruit)
- `esp_dmx` (someweisguy), versione 4.0.0+
- `WiFi`, `WebServer`, `Preferences`, `Wire` (incluse nel core ESP32)
- **Core ESP32 per Arduino versione 3.0.4** (versioni più recenti danno errori di compilazione con `esp_dmx`).

### Caricare il firmware

1. Arduino IDE, scheda «ESP32C3 Dev Module», core 3.0.4.
2. Aprire `MorseDMXController.ino`, cambiare `AP_PASSWORD`, compilare e caricare. Basta **un solo upload**.

---

## Personalizzazione

- Frase, orari, attese e canali DMX: dalla pagina web, senza ricompilare.
- Costanti nel codice: temporizzazione Morse (`DOT`, `DASH`, pause), numero massimo di eventi (`MAX_EVENTS`), pin (`DMX_TX_PIN`), debug seriale (`DEBUG_SERIAL`).

---

© 2026 Dario Capello — Componenti tecniche rilasciate sotto CERN OHL v2-S (hardware) e GNU GPL v3 (software)  
© 2026 Davide Sgambaro — Tutti i diritti riservati sull'opera artistica “Hey there you, looking for a brighter season”
