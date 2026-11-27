# Hardware

Scheda `HTY_LFBS`: 25,65 × 132,16 mm, progettata con KiCad 10.

| File | Cosa contiene |
|---|---|
| `HTY_LFBS.kicad_sch`, `.kicad_pcb`, `.kicad_pro` | progetto KiCad (schema e circuito stampato) |
| `HTY_LFBS.step` | modello 3D della scheda |
| `HTY_LFBS__Assembly.pdf` | guida di assemblaggio |
| `bom/ibom.html` | BOM interattivo: aprilo nel browser per vedere dove va ogni componente |
| `gerber/` | file pronti per l'ordine a JLCPCB |

## Componenti

| Rif. | Componente | Funzione |
|---|---|---|
| U1 | ESP32-C3 Supermini | microcontrollore con WiFi |
| U2 | SN74AHCT125N | level shifter 3,3 V → 5 V |
| RTC_DS1 | modulo DS3231 | orologio con batteria tampone |
| DMX1 | modulo DMX con SN75176A (es. Whadda WPM432) | uscita DMX |
| C1 | 100 nF ceramico | disaccoppiamento di U2 |

Collegamenti e note sul cablaggio: [firmware/README.md](../firmware/README.md#hardware).

## Note
- Il footprint `SN74AHCT125N` è incluso nel file `.kicad_pcb`; se KiCad lo chiede, usa la libreria del componente.
- Alimentazione: la scheda si alimenta dalla USB-C dell'ESP32 (5 V); i 5 V alimentano U2 e il modulo DMX, i 3,3 V generati dall'ESP32 alimentano l'orologio. La massa è comune.
- Licenza: CERN OHL v2-S.
