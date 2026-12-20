// wifi_config.h - Impostazioni del WiFi. Il firmware e' generico: il nome e la password della rete NON servono qui, si impostano dal display
// (si tocca il testo di rete accanto al titolo) o dalla pagina dgsynth_receiver.html (via USB-MIDI), e restano nella memoria della scheda.
// Questo file contiene solo valori predefiniti facoltativi e la configurazione dell'hardware.
#pragma once
#if __has_include("wifi_config.local.h")
#include "wifi_config.local.h"       // chiave privata locale: esclusa da Git
#endif

// Valori predefiniti (facoltativi): se la scheda non ha ancora una rete salvata prova questa. Lasciali vuoti per un firmware generico.
#define PV_WIFI_SSID      ""
#define PV_WIFI_PASSWORD  ""
#define PV_WIFI_HOSTNAME  "dgsynth"       // (non piu' usato dopo l'avvio) il nome della scheda sulla rete e' dgsynth-XX con XX = ID 00-99 (menu SETTINGS -> DEVICE ID): http://dgsynth-07.local

// Chiave di accesso OBBLIGATORIA per API e file. Vuota = accesso disabilitato.
// Impostarla preferibilmente in wifi_config.local.h (escluso da Git), con una chiave unica per dispositivo.
// Il browser la chiede e la conserva solo per la sessione della scheda del browser. Vedi SECURITY.md.
#ifndef PV_WEB_TOKEN
#define PV_WEB_TOKEN      ""        // vuota = API e file disabilitati (non accesso libero)
#endif

// La rete WiFi si configura dal display: si tocca il testo di rete accanto al titolo DG-SYNTH (elenco delle reti, tastiera a schermo).
// Non esiste nessun punto di accesso ne' portale.

// IP fisso (facoltativo). Di solito non serve: il router assegna un indirizzo e il nome .local lo ritrova. Per averlo sempre uguale e' meglio
// "prenotare" l'indirizzo nel router; in alternativa si tolgono i commenti qui sotto e si adattano i numeri alla propria rete.
// #define PV_WIFI_STATIC_IP  192,168,1,50
// #define PV_WIFI_GATEWAY    192,168,1,1
// #define PV_WIFI_SUBNET     255,255,255,0
// #define PV_WIFI_DNS        192,168,1,1

// Collegamento verso il modulo ESP32-C6 (ESP-Hosted su SDIO). Sono i pin della ESP32-P4 Function EV Board, su cui e' basata questa scheda
// (14-19 e 54 risultano occupati dal C6 in pv_board.h): con questi valori la scheda si e' collegata alla rete.
#define PV_WIFI_SET_PINS  1               // 1 = imposta i pin con WiFi.setPins(); 0 = usa quelli predefiniti del core (se la tua scheda li ha gia')
#define PV_WIFI_PIN_CLK   18
#define PV_WIFI_PIN_CMD   19
#define PV_WIFI_PIN_D0    14
#define PV_WIFI_PIN_D1    15
#define PV_WIFI_PIN_D2    16
#define PV_WIFI_PIN_D3    17
#define PV_WIFI_PIN_RST   54              // reset del C6

#define PV_WIFI_START_DELAY_MS 6000       // il WiFi parte 6 s dopo l'accensione: il sintetizzatore e' gia' in funzione (e il comando MIDI di programmazione raggiungibile)
