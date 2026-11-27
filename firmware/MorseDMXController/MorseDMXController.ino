// =====================================================================================
//  MorseDMXController - ESP32-C3 Supermini
// -------------------------------------------------------------------------------------
//  Fa lampeggiare in codice Morse (via DMX) una frase impostabile da pagina web,
//  entro una finestra oraria Start/Stop configurabile (anche a cavallo di mezzanotte),
//  ripetendola dopo un'attesa casuale (min-max minuti).
//
//  NOVITA' rispetto alla versione precedente:
//   - Il buffer DMX ora e' persistente: oltre al canale "master/dimmer" (che lampeggia
//     in Morse esattamente come prima), puoi configurare da pagina web fino a 4 CANALI
//     EXTRA con un valore fisso ciascuno (es: canale Strobo a 255 = massimo, e canali
//     Rosso/Verde/Blu o un canale White a 255 = luce bianca). Questi canali extra
//     restano settati in modo costante: solo il canale master si accende/spegne
//     seguendo il codice Morse, esattamente come faceva prima.
//   - Il canale master ora resta ESCLUSO dai canali extra: se lo includi per errore
//     tra i canali extra, il valore extra verrebbe sovrascritto dal lampeggio Morse.
//   - I numeri di canale e i valori dei canali extra dipendono dal TUO fixture
//     specifico (guarda il manuale/display della luce): non sono stati indovinati.
//
//  HARDWARE:
//   - ESP32-C3 Supermini
//   - RTC DS3231 su I2C  -> SDA=GPIO5, SCL=GPIO6
//   - Modulo DMX (SN75176A, tipo Whadda WPM432, pin GND/VCC/NC/SIG - DE/RE FISSI a TX)
//       -> segnale SIG alimentato tramite level shifter 3.3V->5V (es. 74AHCT125)
//       -> ESP32 TX = GPIO4  (verso l'ingresso del level shifter)
//   - Un pin di "RTS/direzione" e' comunque richiesto dalla libreria esp_dmx anche se il
//     modulo non lo usa (DE/RE gia' cablati fissi sul modulo): lo assegniamo a GPIO7,
//     libero e non collegato a nulla fisicamente.
//
//  LIBRERIE RICHIESTE (Arduino Library Manager):
//   - RTClib (Adafruit)
//   - esp_dmx (someweisguy)                -> attenzione: API puo' variare tra versioni,
//                                              verifica gli esempi della versione installata
//   - Preferences (incluso nel core ESP32 Arduino)
//   - WebServer (incluso nel core ESP32 Arduino)
//
//  NOTA IMPORTANTE:
//   Il vecchio sketch usava la libreria <DMXSerial.h> (Matthias Hertel), pensata per
//   microcontrollori AVR: NON e' compatibile con ESP32-C3. Qui si usa esp_dmx.
//
//  NOTA SUL CORE ESP32:
//   Con esp_dmx puo' servire il core Arduino-ESP32 in versione 3.0.4 (vedi README).
// =====================================================================================

#include <Wire.h>
#include <RTClib.h>
#include <esp_dmx.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// =====================================================================================
//  DEBUG SERIALE
// -------------------------------------------------------------------------------------
//  Metti DEBUG_SERIAL a 0 per disattivare COMPLETAMENTE il debug: le macro DBG_* si
//  espandono a "niente", quindi il compilatore rimuove fisicamente quel codice (non e'
//  solo silenziato a runtime, non occupa spazio/tempo in flash quando e' a 0).
//  Per ricaricare lo sketch "pulito" senza debug: cambia questo valore a 0 e ricarica.
// =====================================================================================
#define DEBUG_SERIAL 1

#if DEBUG_SERIAL
  #define DBG_BEGIN(baud)   Serial.begin(baud)
  #define DBG_PRINT(...)    Serial.print(__VA_ARGS__)
  #define DBG_PRINTLN(...)  Serial.println(__VA_ARGS__)
  #define DBG_PRINTF(...)   Serial.printf(__VA_ARGS__)
#else
  #define DBG_BEGIN(baud)
  #define DBG_PRINT(...)
  #define DBG_PRINTLN(...)
  #define DBG_PRINTF(...)
#endif

// ---------------------- CONFIGURAZIONE HARDWARE (pin) -------------------------------
#define I2C_SDA_PIN      5
#define I2C_SCL_PIN      6

#define DMX_TX_PIN       4
#define DMX_RX_PIN       3   // non collegato fisicamente, ma richiesto dalla libreria
#define DMX_RTS_PIN      7   // non collegato fisicamente (modulo con DE/RE fissi)

const dmx_port_t DMX_PORT = DMX_NUM_1;

// ---------------------- CANALI EXTRA (statici): quanti gestiamo --------------------
#define NUM_EXTRA_CHANNELS 4

// ---------------------- ACCESS POINT (credenziali fisse) ----------------------------
// NB: cambia password prima di usare il dispositivo in un luogo non privato.
const char* AP_SSID = "MorseController";
const char* AP_PASSWORD = "1KzZudVYzqnGiI";   // minimo 8 caratteri richiesti da WiFi AP

// ---------------------- OGGETTI GLOBALI ----------------------------------------------
RTC_DS3231 rtc;
WebServer server(80);
Preferences prefs;

// ---------------------- STRUTTURA CONFIGURAZIONE (persistita su NVS) ----------------
struct Config {
  uint8_t startH, startM;
  uint8_t stopH, stopM;
  char phrase[101];
  uint16_t waitMinMinutes;
  uint16_t waitMaxMinutes;
  uint16_t dmxAddress;   // 1-512, canale "Dimmer/Master" della luce (lampeggia in Morse)
  // Canali extra statici: restano fissi al valore impostato (es. strobo al massimo,
  // colore bianco). Canale 0 = slot disabilitato (non viene inviato).
  uint16_t extraChannel[NUM_EXTRA_CHANNELS];
  uint8_t  extraValue[NUM_EXTRA_CHANNELS];
} cfg;

void loadConfig() {
  prefs.begin("cfg", true);
  cfg.startH  = prefs.getUChar("startH", 21);
  cfg.startM  = prefs.getUChar("startM", 0);
  cfg.stopH   = prefs.getUChar("stopH", 6);
  cfg.stopM   = prefs.getUChar("stopM", 0);
  String p    = prefs.getString("phrase", "NIGHTTIME");
  strncpy(cfg.phrase, p.c_str(), sizeof(cfg.phrase) - 1);
  cfg.phrase[sizeof(cfg.phrase) - 1] = '\0';
  cfg.waitMinMinutes = prefs.getUShort("waitMin", 5);
  cfg.waitMaxMinutes = prefs.getUShort("waitMax", 15);
  cfg.dmxAddress = prefs.getUShort("dmxAddr", 1);

  // Default canali extra pensati per la Stairville LED Flash LF12 (fixture bianco
  // fisso, non RGB): CH1=indirizzo base=Dimmer/Master (lampeggia in Morse, invariato),
  // CH2=base+1=frequenza flash/strobo (qui di default al MASSIMO, 255). Il colore non
  // va configurato: la LF12 ha solo LED bianchi, non ha canali RGB.
  // Questi default valgono solo alla primissima accensione/flash (prima di un salvataggio
  // da web): dopo il primo "Salva configurazione" i valori scelti dall'utente in pagina
  // vengono persistiti in NVS e prevalgono su questi default.
  const uint16_t DEFAULT_EXTRA_CHANNEL[NUM_EXTRA_CHANNELS] = { 2, 0, 0, 0 };
  const uint8_t  DEFAULT_EXTRA_VALUE[NUM_EXTRA_CHANNELS]   = { 255, 0, 0, 0 };

  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    char keyCh[8], keyVal[8];
    snprintf(keyCh, sizeof(keyCh), "exCh%d", i);
    snprintf(keyVal, sizeof(keyVal), "exVal%d", i);
    cfg.extraChannel[i] = prefs.getUShort(keyCh, DEFAULT_EXTRA_CHANNEL[i]);
    cfg.extraValue[i]   = prefs.getUChar(keyVal, DEFAULT_EXTRA_VALUE[i]);
  }

  prefs.end();
}

void saveConfig() {
  prefs.begin("cfg", false);
  prefs.putUChar("startH", cfg.startH);
  prefs.putUChar("startM", cfg.startM);
  prefs.putUChar("stopH", cfg.stopH);
  prefs.putUChar("stopM", cfg.stopM);
  prefs.putString("phrase", cfg.phrase);
  prefs.putUShort("waitMin", cfg.waitMinMinutes);
  prefs.putUShort("waitMax", cfg.waitMaxMinutes);
  prefs.putUShort("dmxAddr", cfg.dmxAddress);

  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    char keyCh[8], keyVal[8];
    snprintf(keyCh, sizeof(keyCh), "exCh%d", i);
    snprintf(keyVal, sizeof(keyVal), "exVal%d", i);
    prefs.putUShort(keyCh, cfg.extraChannel[i]);
    prefs.putUChar(keyVal, cfg.extraValue[i]);
  }

  prefs.end();
}

// ---------------------- TIMING MORSE (ms) --------------------------------------------
const uint16_t DOT = 200;
const uint16_t DASH = 600;
const uint16_t PAUSE_SYMBOL = 200;
const uint16_t PAUSE_LETTER = 600;
const uint16_t PAUSE_WORD = 1400;

// ---------------------- TABELLA MORSE (A-Z, 0-9) -------------------------------------
struct MorseEntry { char c; const char* code; };
const MorseEntry MORSE_TABLE[] = {
  {'A',".-"},   {'B',"-..."}, {'C',"-.-."}, {'D',"-.."},  {'E',"."},
  {'F',"..-."}, {'G',"--."},  {'H',"...."}, {'I',".."},   {'J',".---"},
  {'K',"-.-"},  {'L',".-.."}, {'M',"--"},   {'N',"-."},   {'O',"---"},
  {'P',".--."}, {'Q',"--.-"}, {'R',".-."},  {'S',"..."},  {'T',"-"},
  {'U',"..-"},  {'V',"...-"}, {'W',".--"},  {'X',"-..-"}, {'Y',"-.--"},
  {'Z',"--.."},
  {'0',"-----"},{'1',".----"},{'2',"..---"},{'3',"...--"},{'4',"....-"},
  {'5',"....."},{'6',"-...."},{'7',"--..."},{'8',"---.."},{'9',"----."}
};
const int MORSE_TABLE_LEN = sizeof(MORSE_TABLE) / sizeof(MORSE_TABLE[0]);

const char* morseFor(char c) {
  for (int i = 0; i < MORSE_TABLE_LEN; i++) {
    if (MORSE_TABLE[i].c == c) return MORSE_TABLE[i].code;
  }
  return nullptr; // carattere non supportato -> ignorato
}

// ---------------------- CODA EVENTI NON-BLOCCANTE PER LA RIPRODUZIONE ----------------
// Ogni evento: DMX a 255 (luce ON) per "on_ms", poi automaticamente OFF per "gap_ms".
// letter/symbol servono solo per il debug (mostrare cosa si sta trasmettendo).
struct MorseEvent { uint16_t on_ms; uint16_t gap_ms; char letter; char symbol; };

#define MAX_EVENTS 600
MorseEvent eventQueue[MAX_EVENTS];
int eventCount = 0;
int eventIndex = 0;

// Costruisce la coda di eventi a partire dalla frase configurata
void buildEventQueue(const char* phrase) {
  eventCount = 0;
  int len = strlen(phrase);
  for (int i = 0; i < len && eventCount < MAX_EVENTS - 1; i++) {
    char c = toupper(phrase[i]);
    if (c == ' ') {
      // pausa tra parole: nessun impulso, solo gap lungo
      eventQueue[eventCount++] = { 0, PAUSE_WORD, ' ', ' ' };
      continue;
    }
    const char* code = morseFor(c);
    if (code == nullptr) continue; // carattere non supportato, salta

    int codeLen = strlen(code);
    for (int j = 0; j < codeLen && eventCount < MAX_EVENTS - 1; j++) {
      uint16_t on = (code[j] == '.') ? DOT : DASH;
      eventQueue[eventCount++] = { on, PAUSE_SYMBOL, c, code[j] };
    }
    // sostituisce l'ultimo gap tra simboli con la pausa tra lettere
    if (eventCount > 0) eventQueue[eventCount - 1].gap_ms = PAUSE_LETTER;
  }
  DBG_PRINTF("[MORSE] Coda costruita per la frase \"%s\": %d eventi\n", phrase, eventCount);
}

// ---------------------- DMX: buffer persistente + scrittura canale -------------------
// A differenza della versione precedente, questo buffer NON viene azzerato ad ogni
// scrittura: cosi' possiamo tenere fissi i canali extra (strobo, colore) mentre solo
// il canale master lampeggia seguendo il codice Morse.
uint8_t dmxData[DMX_PACKET_SIZE];

// Invia il buffer DMX cosi' com'e' (usata sia dal master sia dai canali extra)
void dmxSend() {
  dmx_write(DMX_PORT, dmxData, DMX_PACKET_SIZE);
  dmx_send(DMX_PORT);
}

// Imposta un singolo canale nel buffer persistente e invia il frame DMX
void dmxSetChannel(uint16_t address, uint8_t value) {
  if (address >= 1 && address < DMX_PACKET_SIZE) {
    dmxData[address] = value;
  }
  dmxSend();
}

// Applica al buffer i canali extra configurati (strobo/colore) SENZA toccare il
// canale master: va richiamata dopo il boot e dopo ogni salvataggio configurazione.
// Il canale master viene esplicitamente escluso per evitare che un canale extra
// configurato per errore sullo stesso numero del master ne blocchi il lampeggio.
void applyStaticDmxChannels() {
  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    uint16_t ch = cfg.extraChannel[i];
    if (ch == 0 || ch >= DMX_PACKET_SIZE) continue;      // slot disabilitato o fuori range
    if (ch == cfg.dmxAddress) continue;                   // non sovrascrivere il master
    dmxData[ch] = cfg.extraValue[i];
  }
  dmxSend();
  DBG_PRINTLN("[DMX] Canali extra (statici) applicati al buffer");
}

// Il blackout spegne SOLO il canale master (dimmer=0): i canali extra (es. strobo,
// colore) restano come configurati, cosi' la luce si riaccende gia' pronta (bianca,
// in modalita' strobo) alla ripetizione successiva.
void dmxBlackout() {
  dmxSetChannel(cfg.dmxAddress, 0);
}

// ---------------------- MACCHINA A STATI (non bloccante) -----------------------------
enum SysState { ST_IDLE, ST_PLAYING_ON, ST_PLAYING_GAP, ST_WAITING };
SysState state = ST_IDLE;
unsigned long stateTimestamp = 0;
unsigned long waitTargetMillis = 0;

// ---------------------- MODALITA' TEST MANUALE (pulsante press-and-hold) -------------
// Indipendente dalla finestra oraria e dalla macchina a stati del Morse: serve per
// verificare rapidamente, da pagina web, che il canale master e i canali extra (DMX)
// producano l'effetto atteso sul fixture, senza dover aspettare la finestra oraria.
//
// Il browser, finche' il pulsante resta premuto, invia una richiesta "on=1" ogni 300ms
// circa (vedi pagina web). Se per TEST_WATCHDOG_MS non arriva nessuna richiesta (pagina
// chiusa, WiFi caduto, browser in crash, ecc.) il firmware spegne da solo il test: non
// puo' restare acceso "per sempre" in modo incontrollato.
bool testActive = false;
unsigned long lastTestPingMs = 0;
const unsigned long TEST_WATCHDOG_MS = 800; // margine ampio rispetto al ping ogni 300ms

// Spegne automaticamente il test se il browser smette di inviare il "tengo premuto"
void checkTestWatchdog() {
  if (testActive && (millis() - lastTestPingMs > TEST_WATCHDOG_MS)) {
    DBG_PRINTLN("[TEST] Nessun segnale dalla pagina entro il timeout: spengo il test automaticamente (watchdog)");
    dmxBlackout();
    testActive = false;
    state = ST_IDLE; // la riproduzione Morse normale ripartira' pulita al prossimo ciclo utile
  }
}

// Verifica se l'orario corrente rientra nella finestra Start-Stop (gestisce mezzanotte)
bool isWithinWindow(const DateTime& now) {
  int nowMinutes = now.hour() * 60 + now.minute();
  int startMinutes = cfg.startH * 60 + cfg.startM;
  int stopMinutes = cfg.stopH * 60 + cfg.stopM;

  if (startMinutes == stopMinutes) return false; // finestra nulla
  if (startMinutes < stopMinutes) {
    return nowMinutes >= startMinutes && nowMinutes < stopMinutes;
  } else {
    // finestra a cavallo della mezzanotte
    return nowMinutes >= startMinutes || nowMinutes < stopMinutes;
  }
}

// Stampa a debug il simbolo/lettera che sta per essere trasmesso (chiamata solo se DEBUG_SERIAL=1)
#if DEBUG_SERIAL
// Classifica il gap dell'evento (in base al valore) per stamparne il tipo a debug.
// Non e' un valore ridondante: e' proprio il gap_ms che la macchina a stati userà
// per aspettare prima dell'evento successivo, quindi qui vedi esattamente cosa
// succedera' davvero, utile per controllare che non ci siano errori nella coda.
const char* gapTypeLabel(uint16_t gap_ms) {
  if (gap_ms == PAUSE_WORD)   return "PAROLA";
  if (gap_ms == PAUSE_LETTER) return "LETTERA";
  if (gap_ms == PAUSE_SYMBOL) return "simbolo";
  return "?"; // non dovrebbe succedere: valore di gap non riconosciuto
}

void debugPrintSymbol(int idx) {
  MorseEvent &ev = eventQueue[idx];
  if (ev.symbol == ' ') {
    DBG_PRINTF("  [MORSE] spazio -> pausa tra PAROLE di %dms\n", ev.gap_ms);
  } else {
    DBG_PRINTF("  [MORSE] lettera '%c' -> simbolo '%c' (%s) ON=%dms | dopo: pausa %s di %dms\n",
                ev.letter, ev.symbol, (ev.symbol == '.') ? "punto" : "linea", ev.on_ms,
                gapTypeLabel(ev.gap_ms), ev.gap_ms);
  }
}
#endif

// ---------------------- LOGICA PRINCIPALE (chiamata da loop) ------------------------
void updateStateMachine() {
  // Il test manuale ha sempre la precedenza: finche' e' attivo, la riproduzione Morse
  // automatica resta semplicemente congelata (nessun avanzamento di stato, nessuna
  // scrittura DMX da questa funzione) per non contendersi il canale master col test.
  if (testActive) return;

  DateTime now = rtc.now();
  bool inWindow = isWithinWindow(now);
  unsigned long ms = millis();

  if (!inWindow) {
    if (state != ST_IDLE) {
      dmxBlackout();
      DBG_PRINTLN("[STATO] Uscito dalla finestra oraria attiva -> pausa (blackout DMX)");
      state = ST_IDLE;
    }
    return;
  }

  switch (state) {
    case ST_IDLE:
      // Siamo appena entrati nella finestra attiva: inizia subito la riproduzione
      DBG_PRINTF("[STATO] Dentro la finestra oraria, avvio riproduzione frase \"%s\"\n", cfg.phrase);
      buildEventQueue(cfg.phrase);
      eventIndex = 0;
      if (eventCount == 0) {
        DBG_PRINTLN("[STATO] Frase vuota o senza caratteri validi, nulla da riprodurre");
        return; // frase vuota o senza caratteri validi
      }
      #if DEBUG_SERIAL
      debugPrintSymbol(eventIndex);
      #endif
      dmxSetChannel(cfg.dmxAddress, 255);
      stateTimestamp = ms;
      state = ST_PLAYING_ON;
      break;

    case ST_PLAYING_ON:
      if (ms - stateTimestamp >= eventQueue[eventIndex].on_ms) {
        dmxBlackout();
        stateTimestamp = ms;
        state = ST_PLAYING_GAP;
      }
      break;

    case ST_PLAYING_GAP:
      if (ms - stateTimestamp >= eventQueue[eventIndex].gap_ms) {
        eventIndex++;
        if (eventIndex >= eventCount) {
          // Frase completata: calcola attesa casuale e passa in stato WAITING
          uint16_t minM = cfg.waitMinMinutes;
          uint16_t maxM = cfg.waitMaxMinutes;
          if (maxM < minM) maxM = minM;
          long waitMs = (long)random((long)minM * 60000L, (long)maxM * 60000L + 1L);
          waitTargetMillis = ms + waitMs;
          DBG_PRINTF("[STATO] Frase completata. Attesa di %lds prima della prossima ripetizione\n", waitMs / 1000);
          state = ST_WAITING;
        } else {
          #if DEBUG_SERIAL
          debugPrintSymbol(eventIndex);
          #endif
          dmxSetChannel(cfg.dmxAddress, 255);
          stateTimestamp = ms;
          state = ST_PLAYING_ON;
        }
      }
      break;

    case ST_WAITING:
      if ((long)(ms - waitTargetMillis) >= 0) {
        DBG_PRINTLN("[STATO] Attesa terminata, riparto con la riproduzione");
        state = ST_IDLE; // fara' ripartire la riproduzione al prossimo ciclo
      }
      break;
  }
}

// ---------------------- PAGINA WEB (incorporata nel firmware, niente LittleFS) -------
// Tenuta come stringa PROGMEM per non occupare RAM inutilmente.
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Morse DMX</title>
<style>
  :root { --bg:#141414; --raise:#1c1c1c; --field:#232323; --line:rgba(255,255,255,.09); --t1:#ececec; --t2:#a6a6a6; --t3:#767676; --acc:#e6a23c; --r:12px; }
  * { box-sizing:border-box; }
  body { margin:0; background:var(--bg); color:var(--t1); font:400 15px/1.5 -apple-system,system-ui,"Segoe UI",sans-serif; -webkit-text-size-adjust:100%; }
  main { max-width:480px; margin:0 auto; padding:24px 16px 48px; }
  header { margin-bottom:24px; }
  h1 { margin:0; font-size:20px; font-weight:500; line-height:28px; }
  h2 { margin:0 0 16px; font-size:13px; font-weight:500; color:var(--t2); }
  .mono, input, #clock { font-family:ui-monospace,"SF Mono",Menlo,Consolas,monospace; font-variant-numeric:tabular-nums; }
  #status { display:flex; align-items:center; gap:8px; margin-top:8px; color:var(--t2); font-size:14px; }
  .dot { flex:none; width:8px; height:8px; border-radius:50%; background:var(--t3); transition:background-color .2s; }
  .dot.on { background:var(--acc); }
  #clock { margin-top:4px; color:var(--t3); font-size:13px; }
  section { background:var(--raise); border:1px solid var(--line); border-radius:16px; padding:20px; margin-bottom:16px; }
  label, .lbl { display:block; font-size:13px; color:var(--t2); }
  .field { margin-top:16px; }
  .field:first-of-type { margin-top:0; }
  input { width:100%; height:40px; padding:0 12px; border:1px solid var(--line); border-radius:8px; background:var(--field); color:var(--t1); font-size:15px; outline:none; transition:border-color .15s; }
  input[type=text] { margin-top:8px; }
  input:focus-visible, button:focus-visible { outline:2px solid var(--acc); outline-offset:2px; }
  .line { display:grid; grid-template-columns:72px 1fr 8px 1fr; align-items:center; gap:8px; margin-top:12px; }
  .line:first-of-type { margin-top:0; }
  .line .sep { text-align:center; color:var(--t3); }
  .pair { display:grid; grid-template-columns:24px 1fr 1fr; align-items:center; gap:8px; margin-top:8px; }
  .pair.head { margin:0 0 4px; font-size:13px; color:var(--t2); }
  .pair .n { color:var(--t3); font-size:13px; }
  .cols { display:grid; grid-template-columns:1fr 1fr; gap:8px; }
  .hint { margin:12px 0 0; font-size:13px; color:var(--t3); }
  #morse { display:flex; flex-wrap:wrap; gap:4px 12px; min-height:20px; margin-top:16px; padding-top:16px; border-top:1px solid var(--line); }
  #morse span { display:flex; align-items:center; gap:3px; height:8px; }
  #morse i { display:block; height:6px; width:6px; border-radius:3px; background:var(--acc); }
  #morse i.b { width:18px; }
  #morse b { width:12px; }
  button { width:100%; height:44px; border:1px solid var(--line); border-radius:10px; background:var(--field); color:var(--t1); font-family:inherit; font-size:15px; font-weight:500; cursor:pointer; transition:background-color .15s,border-color .15s,transform .1s; }
  button:active { transform:scale(.98); }
  button.primary { background:var(--acc); border-color:var(--acc); color:#1a1205; }
  #testBtn { user-select:none; -webkit-user-select:none; touch-action:none; }
  #testBtn.active { background:var(--acc); border-color:var(--acc); color:#1a1205; }
  section button { margin-top:16px; }
  #toast { position:fixed; left:50%; bottom:24px; transform:translate(-50%,8px); padding:8px 16px; border-radius:10px; background:#2a2a2a; border:1px solid var(--line); color:var(--t1); font-size:14px; opacity:0; pointer-events:none; transition:opacity .2s,transform .2s; }
  #toast.show { opacity:1; transform:translate(-50%,0); }
  @media (prefers-reduced-motion:reduce) { * { transition:none !important; } }
</style>
</head>
<body>
<main>
<header>
  <h1>Morse DMX</h1>
  <div id="status"><span class="dot" id="statusDot"></span><span id="statusText">Caricamento</span></div>
  <div id="clock"></div>
</header>

<form id="cfgForm">
  <section>
    <h2>Frase</h2>
    <label for="phrase">Testo, solo A-Z, 0-9 e spazio</label>
    <input type="text" id="phrase" maxlength="100" autocapitalize="characters" autocomplete="off" spellcheck="false">
    <div id="morse" aria-label="Anteprima in codice Morse"></div>
  </section>

  <section>
    <h2>Finestra oraria</h2>
    <div class="line"><span class="lbl">Inizio</span>
      <input type="number" id="startH" min="0" max="23" inputmode="numeric" aria-label="Ora di inizio"><span class="sep">:</span>
      <input type="number" id="startM" min="0" max="59" inputmode="numeric" aria-label="Minuti di inizio"></div>
    <div class="line"><span class="lbl">Fine</span>
      <input type="number" id="stopH" min="0" max="23" inputmode="numeric" aria-label="Ora di fine"><span class="sep">:</span>
      <input type="number" id="stopM" min="0" max="59" inputmode="numeric" aria-label="Minuti di fine"></div>
    <p class="hint">Può attraversare la mezzanotte, per esempio 22:00 → 06:00</p>
  </section>

  <section>
    <h2>Attesa tra le ripetizioni</h2>
    <div class="cols">
      <div><label for="waitMin">Minimo, minuti</label><input type="number" id="waitMin" min="0" inputmode="numeric"></div>
      <div><label for="waitMax">Massimo, minuti</label><input type="number" id="waitMax" min="0" inputmode="numeric"></div>
    </div>
  </section>

  <section>
    <h2>DMX</h2>
    <label for="dmxAddress">Canale master, dimmer della luce</label>
    <input type="number" id="dmxAddress" min="1" max="512" inputmode="numeric" style="margin-top:8px">
    <div class="lbl" style="margin:20px 0 8px">Canali extra con valore fisso</div>
    <div class="pair head"><span></span><span>Canale</span><span>Valore</span></div>
    <div class="pair"><span class="n">1</span><input type="number" id="exCh0" min="0" max="512" inputmode="numeric" aria-label="Canale 1"><input type="number" id="exVal0" min="0" max="255" inputmode="numeric" aria-label="Valore 1"></div>
    <div class="pair"><span class="n">2</span><input type="number" id="exCh1" min="0" max="512" inputmode="numeric" aria-label="Canale 2"><input type="number" id="exVal1" min="0" max="255" inputmode="numeric" aria-label="Valore 2"></div>
    <div class="pair"><span class="n">3</span><input type="number" id="exCh2" min="0" max="512" inputmode="numeric" aria-label="Canale 3"><input type="number" id="exVal2" min="0" max="255" inputmode="numeric" aria-label="Valore 3"></div>
    <div class="pair"><span class="n">4</span><input type="number" id="exCh3" min="0" max="512" inputmode="numeric" aria-label="Canale 4"><input type="number" id="exVal3" min="0" max="255" inputmode="numeric" aria-label="Valore 4"></div>
    <p class="hint">Canale 0 disattiva la riga</p>
  </section>

  <button type="submit" class="primary">Salva configurazione</button>
</form>

<section style="margin-top:16px">
  <h2>Orologio</h2>
  <button id="setNowBtn" type="button" style="margin-top:0">Imposta l'ora di questo dispositivo</button>
</section>

<section>
  <h2>Prova manuale</h2>
  <p class="hint" style="margin:0">Invia l'impulso sul canale master finché resti premuto, con i canali extra già impostati. Vale anche fuori dalla finestra oraria e sospende la riproduzione automatica.</p>
  <button id="testBtn" type="button">Tieni premuto per l'impulso</button>
</section>
</main>
<div id="toast" role="status"></div>

<script>
// "formDirty" diventa true appena l'utente tocca un campo del form e non e' ancora
// stato salvato: finche' e' true, il refresh automatico periodico NON sovrascrive
// i campi (altrimenti ogni 15s perderesti quello che stai scrivendo). L'orologio RTC
// in alto invece si aggiorna sempre, anche a form "sporco".
let formDirty = false;
const $ = (id) => document.getElementById(id);
$('cfgForm').addEventListener('input', () => { formDirty = true; });

let toastTimer = null;
function toast(msg) {
  const t = $('toast');
  t.textContent = msg;
  t.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove('show'), 2200);
}

// Anteprima della frase in codice Morse (solo grafica, il firmware ha la sua tabella).
const MORSE = {A:'.-',B:'-...',C:'-.-.',D:'-..',E:'.',F:'..-.',G:'--.',H:'....',I:'..',J:'.---',K:'-.-',L:'.-..',M:'--',N:'-.',O:'---',P:'.--.',Q:'--.-',R:'.-.',S:'...',T:'-',U:'..-',V:'...-',W:'.--',X:'-..-',Y:'-.--',Z:'--..',
  0:'-----',1:'.----',2:'..---',3:'...--',4:'....-',5:'.....',6:'-....',7:'--...',8:'---..',9:'----.'};
function drawMorse() {
  let h = '';
  for (const ch of $('phrase').value.toUpperCase()) {
    if (ch === ' ') { h += '<b></b>'; continue; }
    if (!MORSE[ch]) continue;
    h += '<span>' + [...MORSE[ch]].map(s => s === '.' ? '<i></i>' : '<i class="b"></i>').join('') + '</span>';
  }
  $('morse').innerHTML = h;
}
$('phrase').addEventListener('input', drawMorse);

async function loadConfig() {
  const r = await fetch('/api/config');
  const c = await r.json();

  if (!formDirty) {
    $('startH').value = c.startH;
    $('startM').value = c.startM;
    $('stopH').value = c.stopH;
    $('stopM').value = c.stopM;
    $('phrase').value = c.phrase;
    $('waitMin').value = c.waitMin;
    $('waitMax').value = c.waitMax;
    $('dmxAddress').value = c.dmxAddress;
    for (let i = 0; i < 4; i++) {
      $('exCh' + i).value = c.extraChannel[i];
      $('exVal' + i).value = c.extraValue[i];
    }
    drawMorse();
  }

  // Il clock si aggiorna sempre, indipendentemente da formDirty: non fa parte dei
  // campi modificabili quindi non c'e' rischio di perdere modifiche non salvate.
  const p = (n) => String(n).padStart(2, '0');
  $('clock').textContent =
    `${c.rtcYear}-${p(c.rtcMonth)}-${p(c.rtcDay)} ${p(c.rtcHour)}:${p(c.rtcMinute)}:${p(c.rtcSecond)}`;
}

async function loadStatus() {
  const r = await fetch('/api/status');
  const s = await r.json();
  $('statusText').textContent =
    s.state + (s.secondsToNextRepeat ? `, prossima ripetizione tra ${s.secondsToNextRepeat} s` : '');
  // Durante il test manuale il pallino resta "on" (acceso) indipendentemente dalla
  // finestra oraria, cosi' e' visivamente chiaro che qualcosa sta trasmettendo DMX.
  $('statusDot').className = 'dot' + ((s.inWindow || s.testActive) ? ' on' : '');
}

$('cfgForm').addEventListener('submit', async (e) => {
  e.preventDefault();
  const params = {
    startH: $('startH').value,
    startM: $('startM').value,
    stopH: $('stopH').value,
    stopM: $('stopM').value,
    phrase: $('phrase').value.toUpperCase(),
    waitMin: $('waitMin').value,
    waitMax: $('waitMax').value,
    dmxAddress: $('dmxAddress').value
  };
  for (let i = 0; i < 4; i++) {
    params['exCh' + i] = $('exCh' + i).value;
    params['exVal' + i] = $('exVal' + i).value;
  }
  const body = new URLSearchParams(params);
  await fetch('/api/config', { method: 'POST', body });
  formDirty = false;   // salvato: da ora il refresh automatico puo' risincronizzare i campi
  toast('Configurazione salvata');
  loadConfig();         // riallinea subito ai valori confermati (es. se il firmware ha corretto un range)
});

$('setNowBtn').addEventListener('click', async () => {
  const d = new Date();
  const body = new URLSearchParams({
    y: d.getFullYear(), mo: d.getMonth() + 1, d: d.getDate(),
    h: d.getHours(), mi: d.getMinutes(), s: d.getSeconds()
  });
  await fetch('/api/settime', { method: 'POST', body });
  toast('Orologio aggiornato');
  loadConfig();
});

// ---- Test manuale (press-and-hold) ----
// Mentre il pulsante resta premuto invia un "on=1" ogni 300ms (il firmware ha un
// watchdog di sicurezza che spegne da solo se questo ping non arriva piu', es. pagina
// chiusa o WiFi caduto). Pointer Events unifica mouse, touch e penna in un solo set
// di eventi, evitando di dover gestire mousedown/touchstart separatamente.
let testInterval = null;

async function sendTest(on) {
  try {
    await fetch('/api/test', { method: 'POST', body: new URLSearchParams({ on: on ? 1 : 0 }) });
  } catch (e) { /* in debug va bene ignorare un fallimento di rete isolato */ }
}

function startTest() {
  if (testInterval) return; // gia' in corso (evita ping doppi se l'evento scatta due volte)
  $('testBtn').classList.add('active');
  sendTest(1);
  testInterval = setInterval(() => sendTest(1), 300);
}

function stopTest() {
  if (testInterval) {
    clearInterval(testInterval);
    testInterval = null;
  }
  $('testBtn').classList.remove('active');
  sendTest(0);
}

const testBtn = $('testBtn');
testBtn.addEventListener('pointerdown', (e) => { e.preventDefault(); startTest(); });
testBtn.addEventListener('pointerup', stopTest);
testBtn.addEventListener('pointerleave', stopTest);
testBtn.addEventListener('pointercancel', stopTest);
testBtn.addEventListener('contextmenu', (e) => e.preventDefault());

loadConfig();
loadStatus();
setInterval(loadStatus, 2000);
setInterval(loadConfig, 15000);
</script>
</body>
</html>
)rawliteral";

// ---------------------- WEB SERVER: autenticazione ------------------------------------
// Nessuna autenticazione HTTP: l'accesso e' protetto solo dalla password della rete
// WiFi (AP_PASSWORD). Chi si connette all'AP ha accesso diretto alla pagina.
bool checkAuth() {
  return true;
}

// ---------------------- WEB SERVER: API config (GET/POST JSON) -----------------------
String configToJson() {
  DateTime now = rtc.now();
  String j = "{";
  j += "\"startH\":" + String(cfg.startH) + ",";
  j += "\"startM\":" + String(cfg.startM) + ",";
  j += "\"stopH\":" + String(cfg.stopH) + ",";
  j += "\"stopM\":" + String(cfg.stopM) + ",";
  j += "\"phrase\":\"" + String(cfg.phrase) + "\",";
  j += "\"waitMin\":" + String(cfg.waitMinMinutes) + ",";
  j += "\"waitMax\":" + String(cfg.waitMaxMinutes) + ",";
  j += "\"dmxAddress\":" + String(cfg.dmxAddress) + ",";

  j += "\"extraChannel\":[";
  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    j += String(cfg.extraChannel[i]);
    if (i < NUM_EXTRA_CHANNELS - 1) j += ",";
  }
  j += "],";

  j += "\"extraValue\":[";
  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    j += String(cfg.extraValue[i]);
    if (i < NUM_EXTRA_CHANNELS - 1) j += ",";
  }
  j += "],";

  j += "\"rtcYear\":" + String(now.year()) + ",";
  j += "\"rtcMonth\":" + String(now.month()) + ",";
  j += "\"rtcDay\":" + String(now.day()) + ",";
  j += "\"rtcHour\":" + String(now.hour()) + ",";
  j += "\"rtcMinute\":" + String(now.minute()) + ",";
  j += "\"rtcSecond\":" + String(now.second());
  j += "}";
  return j;
}

void handleGetConfig() {
  if (!checkAuth()) return;
  server.send(200, "application/json", configToJson());
}

void handlePostConfig() {
  if (!checkAuth()) return;
  if (server.hasArg("startH")) cfg.startH = server.arg("startH").toInt();
  if (server.hasArg("startM")) cfg.startM = server.arg("startM").toInt();
  if (server.hasArg("stopH")) cfg.stopH = server.arg("stopH").toInt();
  if (server.hasArg("stopM")) cfg.stopM = server.arg("stopM").toInt();
  if (server.hasArg("phrase")) {
    strncpy(cfg.phrase, server.arg("phrase").c_str(), sizeof(cfg.phrase) - 1);
    cfg.phrase[sizeof(cfg.phrase) - 1] = '\0';
  }
  if (server.hasArg("waitMin")) cfg.waitMinMinutes = server.arg("waitMin").toInt();
  if (server.hasArg("waitMax")) cfg.waitMaxMinutes = server.arg("waitMax").toInt();
  if (server.hasArg("dmxAddress")) {
    int a = server.arg("dmxAddress").toInt();
    if (a < 1) a = 1;
    if (a > 512) a = 512;
    cfg.dmxAddress = a;
  }

  for (int i = 0; i < NUM_EXTRA_CHANNELS; i++) {
    char keyCh[8], keyVal[8];
    snprintf(keyCh, sizeof(keyCh), "exCh%d", i);
    snprintf(keyVal, sizeof(keyVal), "exVal%d", i);
    if (server.hasArg(keyCh)) {
      int a = server.arg(keyCh).toInt();
      if (a < 0) a = 0;
      if (a > 512) a = 512;
      cfg.extraChannel[i] = a;
    }
    if (server.hasArg(keyVal)) {
      int v = server.arg(keyVal).toInt();
      if (v < 0) v = 0;
      if (v > 255) v = 255;
      cfg.extraValue[i] = v;
    }
  }

  saveConfig();
  applyStaticDmxChannels();  // riapplica subito i canali extra col nuovo valore
  state = ST_IDLE; // forza ricalcolo/riavvio pulito della sequenza al prossimo ciclo utile
  server.send(200, "application/json", "{\"ok\":true}");
}

// Imposta manualmente l'orario RTC (parametri: y,mo,d,h,mi,s)
void handleSetTime() {
  if (!checkAuth()) return;
  if (!server.hasArg("y") || !server.hasArg("mo") || !server.hasArg("d") ||
      !server.hasArg("h") || !server.hasArg("mi") || !server.hasArg("s")) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"missing params\"}");
    return;
  }
  DateTime dt(server.arg("y").toInt(), server.arg("mo").toInt(), server.arg("d").toInt(),
              server.arg("h").toInt(), server.arg("mi").toInt(), server.arg("s").toInt());
  rtc.adjust(dt);
  server.send(200, "application/json", "{\"ok\":true}");
}

// Stato runtime (per il monitor live nella pagina)
String statusToJson() {
  DateTime now = rtc.now();
  bool inWindow = isWithinWindow(now);
  String st;
  if (testActive) {
    st = "TEST MANUALE in corso";
  } else {
    switch (state) {
      case ST_IDLE:        st = inWindow ? "avvio in corso" : "in pausa (fuori orario)"; break;
      case ST_PLAYING_ON:
      case ST_PLAYING_GAP:  st = "in riproduzione"; break;
      case ST_WAITING:      st = "in attesa tra le ripetizioni"; break;
    }
  }
  String j = "{";
  j += "\"state\":\"" + st + "\",";
  j += "\"inWindow\":" + String(inWindow ? "true" : "false") + ",";
  j += "\"testActive\":" + String(testActive ? "true" : "false") + ",";
  j += "\"secondsToNextRepeat\":" + String((state == ST_WAITING && !testActive) ? max(0L, (long)(waitTargetMillis - millis()) / 1000) : 0);
  j += "}";
  return j;
}

void handleStatus() {
  if (!checkAuth()) return;
  server.send(200, "application/json", statusToJson());
}

// Pulsante di test manuale (press-and-hold): on=1 mentre e' premuto (richiamato in modo
// ripetuto dal browser ogni ~300ms), on=0 (o assenza di ping entro il watchdog) spegne.
// Usa lo stesso canale master e lo stesso buffer DMX persistente (con gli eventuali
// canali extra gia' applicati) usati dalla riproduzione Morse automatica.
void handleTest() {
  if (!checkAuth()) return;
  bool on = server.hasArg("on") && server.arg("on").toInt() == 1;

  if (on) {
    if (!testActive) DBG_PRINTLN("[TEST] Avviato test manuale da pagina web");
    testActive = true;
    lastTestPingMs = millis();
    dmxSetChannel(cfg.dmxAddress, 255);
  } else {
    if (testActive) DBG_PRINTLN("[TEST] Test manuale terminato (rilascio dal browser)");
    testActive = false;
    dmxBlackout();
    state = ST_IDLE; // la riproduzione Morse normale ripartira' pulita al prossimo ciclo utile
  }

  server.send(200, "application/json", "{\"ok\":true}");
}

// ---------------------- WEB SERVER: pagina principale (incorporata nel firmware) -----
void handleRoot() {
  if (!checkAuth()) return;
  server.send_P(200, "text/html", INDEX_HTML);
}

// ---------------------- DEBUG: heartbeat periodico su seriale ------------------------
#if DEBUG_SERIAL
unsigned long lastHeartbeatMs = 0;
const unsigned long HEARTBEAT_INTERVAL_MS = 2000;

void debugHeartbeat() {
  unsigned long ms = millis();
  if (ms - lastHeartbeatMs < HEARTBEAT_INTERVAL_MS) return;
  lastHeartbeatMs = ms;

  DateTime now = rtc.now();
  bool win = isWithinWindow(now);

  // Nome stato calcolato in linea (non in una funzione a parte) per evitare un bug noto
  // di Arduino IDE con i prototipi auto-generati per funzioni che usano tipi enum custom.
  const char* stName;
  switch (state) {
    case ST_IDLE:        stName = "IDLE (in attesa di entrare in finestra/avvio)"; break;
    case ST_PLAYING_ON:  stName = "RIPRODUZIONE (impulso ON)"; break;
    case ST_PLAYING_GAP: stName = "RIPRODUZIONE (pausa tra simboli)"; break;
    case ST_WAITING:     stName = "ATTESA tra ripetizioni"; break;
    default:             stName = "?"; break;
  }

  DBG_PRINTF("[RTC %02d:%02d:%02d] finestra=%s | stato=%s",
             now.hour(), now.minute(), now.second(),
             win ? "ATTIVA" : "fuori",
             stName);

  if (state == ST_WAITING) {
    long remaining = (long)(waitTargetMillis - ms) / 1000;
    DBG_PRINTF(" | prossima ripetizione tra %lds", remaining < 0 ? 0 : remaining);
  }
  DBG_PRINTLN();
}
#endif

// ---------------------- SETUP / LOOP --------------------------------------------------
void setup() {
  DBG_BEGIN(115200);

  // I2C / RTC
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  if (!rtc.begin()) {
    DBG_PRINTLN("Errore: RTC DS3231 non trovato!");
  }

  // Memoria
  loadConfig();

  // DMX
  dmx_config_t dmxConfig = DMX_CONFIG_DEFAULT;
  dmx_personality_t personalities[] = {};
  dmx_driver_install(DMX_PORT, &dmxConfig, personalities, 0);
  dmx_set_pin(DMX_PORT, DMX_TX_PIN, DMX_RX_PIN, DMX_RTS_PIN);
  memset(dmxData, 0, sizeof(dmxData));
  applyStaticDmxChannels();  // imposta subito i canali extra (strobo/colore) configurati

  // WiFi Access Point
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  DBG_PRINT("Access Point avviato, IP: ");
  DBG_PRINTLN(WiFi.softAPIP());

  // Random seed (usiamo un canale ADC flottante come sorgente di rumore)
  randomSeed(analogRead(0) + (unsigned long)rtc.now().unixtime());

  // Routes web server
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  server.on("/api/settime", HTTP_POST, handleSetTime);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/test", HTTP_POST, handleTest);
  server.begin();

  state = ST_IDLE;
}

void loop() {
  server.handleClient();
  checkTestWatchdog();
  updateStateMachine();
  #if DEBUG_SERIAL
  debugHeartbeat();
  #endif
  // Nessun delay(): tutto il timing e' gestito via millis() per restare reattivi
}
