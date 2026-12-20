# Correzioni MIDI, salvataggi e stato web

Base: SurvivalHacking/DGSynth, commit 022f973 del ramo main.

- Il decoder USB inoltra i messaggi system common al parser per cancellare il running status. Il clock MIDI lo conserva.
- Il lettore rispetta le pause finali dei file MIDI formato 0, 1 e 2. PLAY riprende dalla pausa finale e ricomincia solo dopo la fine effettiva del brano.
- La lettura delle intestazioni di traccia evita di formare puntatori oltre la fine dei file troncati.
- La formattazione JSON gestisce i buffer insufficienti e l'espansione dei caratteri da codificare.
- Le scritture fallite dell'ultimo suono, delle impostazioni e della DRUM STATION restano da ritentare nelle condizioni di riposo e silenzio gia' previste.
- Le assegnazioni dei controller restano da salvare dopo un errore, anche riaprendo il menu.
- Rimosso un ramo irraggiungibile nell'elenco WiFi che produceva un warning del compilatore.

Motore DSP, effetti, preset di fabbrica e disposizione del pannello invariati. Nessun cambio all'autenticazione web in questa PR.

## Verifica

Il runner SKETCH/dg_synth/tools/run_checks.ps1 compila ed esegue cinque gruppi di test sul PC: MIDI USB, durata del player, buffer, escape JSON e salvataggi. Il test dei salvataggi controlla anche che i parametri audio restino invariati. I test usano assert: non compilarli con -DNDEBUG.

Il workflow bugfix-checks.yml esegue gli stessi controlli su Ubuntu. Restano da verificare la compilazione completa ESP32-P4 e il funzionamento sulla scheda.
