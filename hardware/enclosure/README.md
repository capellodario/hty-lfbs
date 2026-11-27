# Enclosure

Contenitore del dispositivo HTY_LFBS. Progettato in Fusion 360 (file `HTY_LFBS`, componente `enclosure`); contiene la scheda, il modulo DMX e il connettore XLR.

<img src="enclosure.png" alt="Enclosure chiuso" width="560">

Assemblato, con il guscio nascosto per mostrare l'interno: scheda, orologio con batteria CR2032, level shifter, modulo DMX e connettore XLR.

<img src="assemblaggio.png" alt="Assemblaggio: vista interna" width="560">

Vista esplosa: guscio, scheda con componenti e fondo, separati lungo l'asse di montaggio.

<img src="vista-esplosa.png" alt="Vista esplosa" width="640">

## File

| File | Contenuto |
|---|---|
| `HTY_LFBS_enclosure.f3d` | progetto Fusion completo con la cronologia (timeline parametrica, 57 passi). Include la scheda e i componenti elettronici come ingombri |
| `HTY_LFBS_enclosure.step` | solo l'enclosure, in formato neutro per altri programmi |
| `print/enclosure_corpo1_fondo.3mf` | parte bassa, per la stampa |
| `print/enclosure_corpo2_guscio.3mf` | guscio, per la stampa |
| `print/*.stl` | stessi due pezzi in STL: GitHub li mostra come modello 3D da ruotare, basta aprire il file |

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
