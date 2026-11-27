# Enclosure

Contenitore del dispositivo HTY_LFBS. Progettato in Fusion 360 (file `HTY_LFBS`, componente `enclosure`); contiene la scheda, il modulo DMX e il connettore XLR.

![Enclosure](enclosure.png)

## File

| File | Contenuto |
|---|---|
| `HTY_LFBS_enclosure.f3d` | progetto Fusion completo con la cronologia (timeline parametrica, 57 passi). Include la scheda e i componenti elettronici come ingombri |
| `HTY_LFBS_enclosure.step` | solo l'enclosure, in formato neutro per altri programmi |
| `print/enclosure_corpo1_fondo.3mf` | parte bassa, per la stampa |
| `print/enclosure_corpo2_guscio.3mf` | guscio, per la stampa |

## Pezzi

| Pezzo | Dimensioni (mm) | Volume |
|---|---|---|
| Corpo 1, fondo | 30,1 × 136,6 × 10,0 | 13,1 cm³ |
| Corpo 2, guscio | 30,1 × 136,6 × 36,6 | 31,7 cm³ |

- Unità del progetto: millimetri.
- Materiale assegnato nel modello: Plastica ABS.
- Le misure sono lette dal modello; i nomi «fondo» e «guscio» descrivono le proporzioni dei due pezzi.

## Da sapere

- Per modificare il progetto apri il `.f3d` in Fusion 360.
- Spessori di parete, viti, inserti e tolleranze non sono indicati qui: si leggono nel modello (quote negli schizzi).
- Il modello contiene anche altri corpi nascosti a volume zero, esclusi dall'esportazione per la stampa.
- Licenza: CERN OHL v2-S, come l'hardware della repo.
