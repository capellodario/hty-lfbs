# MorseDMXController

Controller DMX-512 basato su ESP32-C3 che traduce una frase testuale in codice Morse e la trasmette come sequenza di lampeggi su un canale DMX, entro una finestra oraria configurabile, ripetendola a intervalli casuali. Configurazione completa via pagina web servita direttamente dal dispositivo (nessun cablaggio dati necessario dopo il flash iniziale).

> Progetto sviluppato in ambito di pratica artistica/scultorea che indaga il rapporto tra dispositivi tecnologici, automazione e temporalità del corpo — il lampeggio Morse notturno come gesto macchinico che eccede la sua funzione comunicativa originaria.

---

## Indice

1. [Panoramica](#panoramica)
2. [Caratteristiche](#caratteristiche)
3. [⚠️ Avvertenze di sicurezza](#️-avvertenze-di-sicurezza)
4. [Hardware](#hardware)
   - [Bill of Materials](#bill-of-materials)
   - [Schema di collegamento](#schema-di-collegamento)
   - [Note sul level shifter](#note-sul-level-shifter)
5. [Software](#software)
   - [Requisiti](#requisiti)
   - [Librerie Arduino](#librerie-arduino)
   - [Flashing](#flashing)
6. [Configurazione via web](#configurazione-via-web)
   - [Primo accesso](#primo-accesso)
   - [Riferimento campi](#riferimento-campi)
   - [Canali DMX extra: come usarli](#canali-dmx-extra-come-usarli)
   - [Esempio: Stairville LED Flash LF12](#esempio-stairville-led-flash-lf12)
7. [Debug via seriale](#debug-via-seriale)
8. [Struttura del progetto](#struttura-del-progetto)
9. [Risoluzione dei problemi](#risoluzione-dei-problemi)
10. [Limiti noti e sviluppi futuri](#limiti-noti-e-sviluppi-futuri)
11. [Licenza](#licenza)

---

## Panoramica

Il dispositivo:

1. tiene l'ora tramite un RTC esterno (DS3231, mantiene l'orario anche senza alimentazione grazie a batteria tampone);
2. quando l'orario corrente rientra in una finestra Start–Stop configurabile (anche a cavallo della mezzanotte), converte una frase testuale in codice Morse internazionale;
3. trasmette la frase pilotando un canale DMX-512 (0 = spento, 255 = acceso) con la temporizzazione standard del Morse (rapporto punto:linea:pausa-simbolo:pausa-lettera:pausa-parola);
4. al termine della frase attende un intervallo casuale (min–max minuti, configurabile) prima di ripeterla;
5. espone un Access Point WiFi con pagina di configurazione responsive, per impostare frase, orari, indirizzo DMX e canali DMX aggiuntivi senza dover ricompilare/riflashare il firmware.

Tutta la logica di temporizzazione è **non bloccante** (basata su `millis()`, nessun `delay()`), per restare reattiva al web server e all'RTC in ogni momento.

## Caratteristiche

- Conversione testo → Morse (A-Z, 0-9, spazio) con temporizzazione a 5 livelli (punto, linea, pausa-simbolo, pausa-lettera, pausa-parola).
- Finestra oraria di attivazione configurabile, con gestione corretta dell'attraversamento della mezzanotte.
- Attesa casuale (min–max minuti) tra una ripetizione e l'altra della frase.
- Uscita DMX-512 reale via UART (libreria `esp_dmx`), non simulata.
- **Canale DMX master**: lampeggia in Morse (0/255).
- **Canali DMX extra** (fino a 4): valori fissi persistenti, utili per impostare parametri del fixture che non devono lampeggiare (es. velocità di uno strobo interno, canali colore).
- Configurazione persistente su memoria non volatile (NVS/Preferences): sopravvive a riavvii e mancanze di corrente.
- Pagina di configurazione web mobile-friendly, incorporata nel firmware (nessun upload separato su LittleFS/SPIFFS).
- Impostazione remota dell'orario RTC con un click (sincronizza con l'orologio del dispositivo che apre la pagina).
- Log diagnostico dettagliato su seriale, disattivabile a tempo di compilazione senza lasciare overhead in flash.

## ⚠️ Avvertenze di sicurezza

- **Epilessia fotosensibile**: le luci stroboscopiche possono indurre crisi in soggetti fotosensibili. Segnalare sempre chiaramente la presenza di effetti stroboscopici in ogni contesto espositivo o performativo in cui il dispositivo viene mostrato al pubblico.
- **Alimentazione**: il modulo DMX e il fixture luminoso lavorano tipicamente a 230V AC lato luce; l'elettronica di controllo (ESP32, RTC, level shifter) lavora invece a 3.3V/5V DC. Non mischiare mai i riferimenti di massa tra i due domini senza un isolamento adeguato (opto-isolatore) se si opera in condizioni non controllate.
- **Password dell'Access Point**: cambiare `AP_PASSWORD` nel codice prima di utilizzare il dispositivo in un luogo non privato o in un'installazione incustodita — chiunque si connetta alla rete WiFi ha accesso completo alla configurazione, senza ulteriore autenticazione applicativa.
- **Fixture non pensati per l'uso continuo**: alcuni stroboscopi a LED sconsigliano il collegamento a dimmer esterni o cicli di accensione/spegnimento troppo ravvicinati nel tempo: verificare sempre il manuale del proprio fixture.
- **Terminazione bus DMX**: se il fixture è l'ultimo (o unico) dispositivo della catena DMX, terminare la linea con un resistore da 110 Ω (¼ W) tra i pin dati, per evitare riflessioni sul segnale.

## Hardware

### Bill of Materials

| Rif. | Componente | Note |
|---|---|---|
| U1 | ESP32-C3 Supermini | Microcontrollore principale, WiFi integrato |
| U2 | SN74AHCT125N | Level shifter 3.3V → 5V, 4 buffer tri-state (ne usiamo 1) |
| RTC_DS1 | DS3231 (modulo con SDA/SCL/VCC/GND/SQW) | Real Time Clock con batteria tampone (es. CR2032) |
| DMX1 | Modulo DMX con SN75176A (es. Whadda WPM432) | Transceiver RS-485, DE/RE cablati fissi in TX |
| C1 | Condensatore ceramico 100 nF | Disaccoppiamento VCC/GND su U2 |
| — | Connettore XLR-3 maschio | Uscita DMX verso il fixture |
| — | Alimentazione 5V (per U2/DMX1) e 3.3V (per U1/RTC_DS1) | Vedi schema per i riferimenti di massa comuni |

### Schema di collegamento

**ESP32-C3 Supermini → RTC DS3231 (I2C)**

| ESP32-C3 | DS3231 |
|---|---|
| GPIO5 | SDA |
| GPIO6 | SCL |
| 3V3 | VCC |
| GND | GND |

**ESP32-C3 Supermini → SN74AHCT125N → Modulo DMX (SN75176A)**

| ESP32-C3 | SN74AHCT125N | Modulo DMX | Note |
|---|---|---|---|
| GPIO4 (TX, 3.3V) | 1A (pin 2) | — | Ingresso dati lato 3.3V |
| — | 1Y (pin 3) | SIG | Uscita dati lato 5V, verso il modulo DMX |
| — | 1OE̅ (pin 1) → GND | — | Buffer sempre abilitato |
| 5V (pin 5V dell'ESP32, da USB-C) | VCC (pin 14) | VCC | Alimentazione 5V del buffer e del modulo DMX |
| GND comune | GND (pin 7) | GND | Massa comune a tutto il sistema |
| GPIO3 | — | — | RX dummy, richiesto dalla libreria `esp_dmx`, non collegato fisicamente |
| GPIO7 | — | — | RTS/direzione dummy, richiesto dalla libreria, non collegato (il modulo ha DE/RE fissi in TX) |

> Il pin **NC** del modulo DMX non va collegato. Il pin **CN** (se presente, tipicamente collegato a DE/RE) è fisso e non richiede pilotaggio da parte del microcontrollore su questo modulo specifico.

Un condensatore C1 da 100 nF tra VCC e GND del buffer U2 è consigliato per stabilizzare l'alimentazione a 5V (disaccoppiamento locale).

### Note sul level shifter

Il canale 1 del SN74AHCT125N (1A→1Y, abilitato da 1OE̅) viene usato per convertire il livello logico 3.3V dell'UART dell'ESP32-C3 al livello 5V richiesto dall'ingresso SIG del modulo DMX basato su SN75176A. I canali 2, 3 e 4 del buffer non sono utilizzati in questo progetto e i relativi 2OE̅/3OE̅/4OE̅ sono normalmente collegati a +5V (disabilitati) per evitare stati flottanti sulle uscite non usate.

## Software

### Requisiti

- Arduino IDE (o Arduino CLI) con supporto schede **ESP32 (Espressif Systems)**.
- **Core ESP32 Arduino versione 3.0.4** — versioni successive del core (basate su ESP-IDF 5.x più recenti) possono causare errori di compilazione con `esp_dmx` sul simbolo interno `uart_periph_signal[...].module` (struct interna del core modificata). Vedi [problema noto](https://github.com/someweisguy/esp_dmx/issues/186).

### Librerie Arduino

Installabili da Library Manager (Arduino IDE → Strumenti → Gestione Librerie):

| Libreria | Autore | Note |
|---|---|---|
| `RTClib` | Adafruit | Driver DS3231 |
| `esp_dmx` | someweisguy | Versione 4.0.0+ raccomandata con core ESP32 3.0.4. L'API è cambiata tra major version: verificare gli esempi della versione installata se si modifica il codice DMX. |
| `Preferences` | incluso nel core ESP32 | Persistenza configurazione su NVS |
| `WebServer` | incluso nel core ESP32 | Server HTTP per la pagina di configurazione |

> **Nota**: la vecchia libreria `<DMXSerial.h>` (Matthias Hertel), pensata per microcontrollori AVR, **non è compatibile** con ESP32-C3. Questo progetto usa esclusivamente `esp_dmx`.

### Flashing

1. Selezionare la scheda corretta (es. "ESP32C3 Dev Module") e la porta seriale in Arduino IDE.
2. Verificare che il core ESP32 installato sia in versione 3.0.4 (Strumenti → Scheda → Gestione schede).
3. Aprire `MorseDMXController/MorseDMXController.ino`, compilare e caricare lo sketch `MorseDMXController.ino` — la pagina web è incorporata nel firmware come stringa PROGMEM: **un solo upload** è sufficiente, non serve alcun upload separato su LittleFS/SPIFFS né la cartella `data/`.

## Configurazione via web

### Primo accesso

1. Alimentare il dispositivo. Al boot viene creato un Access Point WiFi.
2. Connettersi alla rete **`MorseController`** (password definita in `AP_PASSWORD` all'inizio dello sketch, riga 90 — **cambiarla** prima di un uso pubblico: la repo è pubblica, quindi la password di default la conosce chiunque).
3. Aprire un browser all'indirizzo **`http://192.168.4.1/`**.
4. Premere **"Imposta l'ora di questo dispositivo"** per sincronizzare l'orologio del controller con quello del telefono/PC in uso (necessario solo al primo utilizzo o se la batteria tampone dell'RTC si è scaricata).
5. Compilare i campi di configurazione (vedi tabella sotto) e premere **"Salva configurazione"**.

<img src="../docs/img/Configurazione.png" alt="Pagina di configurazione: canali DMX" width="300">

### Riferimento campi

| Sezione | Campo | Descrizione |
|---|---|---|
| Orario | Inizio / Fine (ora, minuti) | Finestra oraria in cui la frase viene riprodotta. Supporta l'attraversamento della mezzanotte (es. 22:00 → 06:00). Se inizio = fine, la finestra è considerata nulla (mai attiva). |
| Frase Morse | Testo | Solo caratteri A-Z, 0-9 e spazio (max 100 caratteri); caratteri non supportati vengono ignorati in silenzio. |
| Attesa tra ripetizioni | Minuti minimi / massimi | Intervallo casuale di attesa dopo il completamento della frase, prima di ripeterla. |
| DMX canale master | Indirizzo canale | Canale DMX (1–512) che lampeggia in Morse (0 = spento, 255 = acceso). Deve coincidere con l'indirizzo DMX impostato fisicamente sul fixture (dip-switch o display). |
| DMX canali extra | Canale 1–4 / Valore 1–4 | Fino a 4 canali DMX aggiuntivi con **valore fisso** (non lampeggiano). Canale = 0 disattiva lo slot. Utili per parametri del fixture che devono restare costanti (es. velocità di uno strobo interno, canali colore). |

Tutti i valori vengono persistiti in NVS e sopravvivono a spegnimenti/riavvii.

> La pagina rileva automaticamente le modifiche non salvate: finché si sta scrivendo in un campo, l'aggiornamento periodico dello stato non sovrascrive i dati inseriti. Il salvataggio riallinea sempre i campi ai valori effettivamente confermati dal firmware (utile se un valore fuori range viene corretto automaticamente).

### Canali DMX extra: come usarli

Il canale master è pensato per l'unico parametro che deve variare nel tempo secondo il codice Morse (tipicamente il dimmer/intensità). I canali extra servono invece per tutti i parametri che il fixture richiede impostati in modo **statico** per ottenere l'effetto desiderato (es. modalità colore, velocità di uno strobo interno, selezione di una modalità operativa) e che altrimenti resterebbero al valore di default (spesso 0 = spento/non definito) se non esplicitamente pilotati via DMX.

Procedura generale:

1. Consultare il manuale (o il display) del proprio fixture per ottenere la mappa canali nella modalità DMX scelta.
2. Impostare sul fixture l'indirizzo DMX base (dip-switch o menu a display).
3. Inserire lo stesso indirizzo base nel campo "DMX canale master" della pagina di configurazione.
4. Per ogni funzione aggiuntiva che deve restare fissa, calcolare il canale assoluto (indirizzo base + offset indicato nel manuale) e inserirlo in uno slot "Canale extra" con il valore desiderato.

### Esempio: Stairville LED Flash LF12

Fixture di riferimento usato in questo progetto: stroboscopio a LED bianchi fissi (12 × 5W COB, nessun canale colore RGB). Mappa canali DMX (a partire dall'indirizzo base impostato sul display del fixture):

| Canale (offset) | Funzione | Range |
|---|---|---|
| Base + 0 | Dimmer / Brightness | 1–255 |
| Base + 1 | Frequenza flash (velocità strobo) | 1–255 |
| Base + 2 | Sensibilità microfono integrato (solo modalità Sound) | 1–255 |

Configurazione di default impostata nel firmware (indirizzo base = 1):

| Campo | Valore |
|---|---|
| DMX canale master | `1` |
| Canale extra 1 | `2` |
| Valore extra 1 | `255` (strobo interno a velocità massima) |
| Canali extra 2–4 | `0` (disattivati — non servono, il fixture non ha canali colore) |

Se l'indirizzo base impostato sul fixture è diverso da 1, aggiornare di conseguenza sia "DMX canale master" sia "Canale extra 1" (deve sempre essere indirizzo base + 1).

## Debug via seriale

Con `#define DEBUG_SERIAL 1` in cima allo sketch e monitor seriale a **115200 baud**, il firmware stampa:

- un heartbeat ogni 2 secondi con ora RTC, stato della finestra oraria (attiva/fuori) e stato della macchina a stati (idle / riproduzione / attesa);
- al momento della costruzione della coda Morse, il numero totale di eventi generati per la frase corrente;
- per ogni simbolo trasmesso: lettera, tipo di simbolo (punto/linea), durata dell'impulso, **e il tipo/durata esatta della pausa che segue** (simbolo / lettera / parola) — utile per verificare che la temporizzazione della frase sia quella attesa;
- quando la frase termina, per quanti secondi il dispositivo attenderà prima di ripeterla.

Per disattivare completamente il debug (nessun messaggio, codice escluso dalla compilazione): impostare `#define DEBUG_SERIAL 0` e ricaricare lo sketch.

## Struttura del progetto

```
firmware/
├── MorseDMXController/
│   └── MorseDMXController.ino   # Sketch unico: firmware + pagina web incorporata (PROGMEM)
└── README.md                    # Questo file
```

Non sono richiesti file aggiuntivi (nessuna cartella `data/`, nessun upload LittleFS/SPIFFS): l'intera pagina di configurazione è incorporata nel firmware come stringa `INDEX_HTML`.

## Risoluzione dei problemi

| Sintomo | Possibile causa / soluzione |
|---|---|
| Errore di compilazione su `uart_periph_signal[...].module` | Core ESP32 troppo recente per la versione di `esp_dmx` installata: riportare il core alla versione 3.0.4. |
| Nessuna reazione della luce, ma la pagina web funziona | Verificare che l'indirizzo DMX impostato sulla pagina corrisponda a quello configurato fisicamente sul fixture; controllare il cablaggio SIG/level shifter/alimentazione 5V del modulo DMX. |
| RTC non trovato al boot (messaggio di errore su seriale) | Controllare cablaggio SDA/SCL/VCC/GND; verificare che la libreria `RTClib` sia installata; controllare la batteria tampone del modulo RTC. |
| Le modifiche in pagina "scompaiono" da sole | Comportamento risolto nella versione corrente: la pagina non sovrascrive più i campi mentre si stanno modificando (vedi rilevamento automatico delle modifiche non salvate). |
| Access Point non visibile | Verificare l'alimentazione dell'ESP32-C3; controllare eventuali interferenze WiFi nella banda 2.4 GHz. |
| Frasi molto lunghe non vengono riprodotte per intero | Il buffer eventi (`MAX_EVENTS`, default 600) potrebbe essere insufficiente: ogni carattere Morse genera in media 3–5 eventi. Aumentare la costante se necessario. |

## Limiti noti e sviluppi futuri

- Nessuna autenticazione applicativa sulla pagina web: la sicurezza è demandata interamente alla password dell'Access Point.
- La sintassi esatta di `dmx_driver_install` / `dmx_set_pin` può variare tra le versioni di `esp_dmx`: verificare gli esempi della versione effettivamente installata in caso di aggiornamento della libreria.
- I canali extra sono statici per design (non lampeggiano): un'estensione naturale sarebbe permettere anche a questi di seguire pattern temporali indipendenti dal Morse, se un progetto futuro lo richiedesse.

## Licenza

Il firmware è rilasciato con licenza GPL-3.0 (vedi `LICENSE` nella radice della repo).
