# Architettura

## Blocchi del sistema

```mermaid
flowchart LR
    tel["Telefono / PC<br/>(pagina web)"] -- "WiFi AP<br/>192.168.4.1" --> esp
    rtc["RTC DS3231<br/>(batteria tampone)"] -- "I2C<br/>GPIO5 SDA, GPIO6 SCL" --> esp
    esp["ESP32-C3 Supermini<br/>(firmware)"] -- "UART TX<br/>GPIO4, 3.3 V" --> ls
    ls["SN74AHCT125N<br/>level shifter"] -- "5 V" --> dmx
    dmx["Modulo DMX<br/>SN75176A"] -- "XLR-3" --> fx["Fixture DMX<br/>(stroboscopio)"]
```

## Macchina a stati del firmware

Tutta la temporizzazione usa `millis()`, nessun `delay()`: web server e RTC restano sempre reattivi.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> PLAYING_ON: dentro la finestra oraria,<br/>coda Morse costruita
    PLAYING_ON --> PLAYING_GAP: fine impulso
    PLAYING_GAP --> PLAYING_ON: eventi ancora in coda
    PLAYING_GAP --> WAITING: frase completata
    WAITING --> IDLE: attesa casuale terminata
    PLAYING_ON --> IDLE: fuori finestra o nuova configurazione
    PLAYING_GAP --> IDLE: fuori finestra o nuova configurazione
    WAITING --> IDLE: fuori finestra o nuova configurazione
```

## Configurazione dal telefono

```mermaid
sequenceDiagram
    actor U as Utente
    participant W as Pagina web
    participant F as Firmware
    participant N as NVS (memoria)
    U->>W: apre http://192.168.4.1/
    W->>F: GET /api/config
    F-->>W: valori salvati
    U->>W: modifica frase, orari, canali DMX
    W->>F: POST /api/config
    F->>N: salva
    F-->>W: valori confermati
    Note over F: la riproduzione riparte<br/>con la nuova configurazione
```

## Temporizzazione del Morse

Unità di tempo del firmware (ms): punto 200, linea 600, pausa tra simboli 200, tra lettere 600, tra parole 1400.

```mermaid
gantt
    title Lettera "A" (punto, linea) seguita da una pausa tra lettere
    dateFormat x
    axisFormat %L
    section Canale master
    punto (200 ms)         :a1, 0, 200
    pausa simbolo (200)    :milestone, 200, 0
    linea (600 ms)         :a2, 400, 600
    pausa lettera (600)    :done, 1000, 600
```

Elenco delle rotte HTTP: `GET /`, `GET|POST /api/config`, `POST /api/settime`, `GET /api/status`, `POST /api/test`.
