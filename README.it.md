# The Circle – Componente ESPHome per anelli LED componibili

[English](README.md) · [Specifica (in inglese)](docs/SPEC.md) · [Card Lovelace](https://github.com/dvbit/the-circle-card)

<p align="center"><img src="images/the-circle.svg" width="260" alt="Due anelli LED con un arcobaleno, una cometa e una lancetta"></p>

The Circle è un componente ESPHome che trasforma anelli LED concentrici in un orologio e in un display per la casa. Componi ciò che mostrano con **primitive** semplici, come punti, barre, tacche e conti alla rovescia, sovrapposte in livelli e collegate alle entità di Home Assistant. Puoi cambiare tutto mentre la scheda è in funzione, senza ricompilare.

[L'oggetto](#loggetto) · [Come funziona](#come-funziona) · [Creare un profilo](#creare-un-profilo) · [Primitive](#primitive) · [Profili combinati](#profili-combinati) · [Hardware](#hardware) · [Installazione](#installazione) · [Azioni](#azioni) · [Risoluzione problemi](#risoluzione-problemi)

## L'oggetto

The Circle è una cornice rotonda in legno scuro, appesa al muro come un orologio senza quadrante. La percorrono due strisce LED:

- **Inner Aura** segue il bordo interno e illumina il disco bianco dentro la cornice;
- **Outer Aura** sta dietro la cornice e crea un alone sul muro tutto intorno.

Dell'alone non si vedono i LED, solo la luce. La scheda, i sensori e l'alimentatore stanno nella cornice, da cui esce un solo cavo di rete.

<table>
<tr>
<td align="center" width="33%"><img src="images/photos/wall.jpg" width="240" alt="Una cometa di colori all'interno, un arco rosso sul muro"><br>Una cometa di colori all'interno, un arco rosso sul muro</td>
<td align="center" width="33%"><img src="images/photos/aura.jpg" width="240" alt="Due anelli, due colori"><br>Due anelli, due colori</td>
<td align="center" width="33%"><img src="images/photos/segments.jpg" width="240" alt="Segmenti, un colore ciascuno"><br>Segmenti, un colore ciascuno</td>
</tr>
<tr>
<td align="center" width="33%"><img src="images/photos/arc.jpg" width="240" alt="Un arco"><br>Un arco</td>
<td align="center" width="33%"><img src="images/photos/white.jpg" width="240" alt="Un anello intero, al buio"><br>Un anello intero, al buio</td>
<td align="center" width="33%"><img src="images/photos/shadow.jpg" width="240" alt="Orologio a ombre: un dito al centro proietta le due lancette"><br>Orologio a ombre: un dito al centro proietta le due lancette</td>
</tr>
</table>

### Che cosa fa

- **Orologio**: lancette come punti, barre o colori, oppure come ombre, con l'ora di Home Assistant.
- **Display per la casa**: avanzamento di forno e lavastoviglie, energia, meteo, prezzi dell'elettricità, timer: qualsiasi entità di Home Assistant.
- **Avvisi**: il campanello, un allarme o un timer finito richiamano il loro profilo e fanno suonare il cicalino; poi torna il profilo precedente.
- **Luce d'atmosfera**: arcobaleni, onde, scintille e tinte unite.
- **Si accorge di ciò che ha intorno**: può accendersi solo se c'è qualcuno vicino, o solo se la stanza è buia.
- **Comandi touch**: quattro tasti sull'oggetto cambiano profilo, con un breve bip. Due tasti insieme spengono tutto e lo tengono spento, qualunque cosa facciano le automazioni.
- **Dieci profili** restano sulla scheda, che li conserva anche senza corrente. Si modificano da Home Assistant con la [card](https://github.com/dvbit/the-circle-card), mentre è in funzione.

## Hardware

Questo è l'hardware dell'oggetto nelle foto, e `the-circle.yaml` è scritto per questo. Con altri componenti, cambia lì i pin e il numero di LED.

### Componenti

| Componente | Modello | A che cosa serve |
|---|---|---|
| Scheda | [ESP32 WLED controller, 8 canali](https://www.tindie.com/products/giovannicas/esp32-wled-controller-8chan) di GiovanniCas | Esegue ESPHome, comanda e alimenta le strisce |
| Anello interno | Striscia SK9822, 263 LED | Inner Aura, indice 0 |
| Anello esterno | Striscia APA102, 133 LED | Outer Aura, indice 1 |
| Alimentatore | Mean Well LPS-50-5, 5 V 10 A | Alimenta tutto |
| Radar | HLK-LD2410C | Presenza e distanza |
| Sensore di luce | BH1750, indirizzo 0x23 | Luminosità della stanza |
| Cicalino | Piezo passivo, tipo KY-006 | Suoni e bip dei tasti |
| Tasti touch | 4 piazzole, lette direttamente dall'ESP32 | Left, Right, OK, Esc |
| Ponte 5 V | Fusibile da 1 A e interruttore | Alimenta l'ESP32 e il radar, vedi [Alimentazione](#alimentazione) |

I due anelli partono da **ore 12 (0°)** e proseguono in **senso orario**. Il componente può disegnare anche un terzo anello, Inner Glow (indice 2). Qui non è montato: OUTPUT 4 + e IO25 restano liberi per lui.

### La scheda

- Modulo **ESP32-WROOM-32D**, con una porta micro-USB per la prima installazione e per il recupero.
- **8 uscite dati**, da LED1 a LED8 = IO18, IO19, IO17, IO16, IO26, IO25, IO33, IO32. Dei chip 74ACT125 le portano da 3,3 V ai 5 V delle strisce. Una striscia con dati e clock ne usa due.
- **4 uscite di alimentazione** per le strisce, da OUTPUT 1 a 4, ciascuna con il suo fusibile a lama, da F2 a F5.
- **Pin liberi** su due file: IO35, IO34, IO27, IO14, IO12 e IO15, IO2, IO23, IO22, IO21. Li usano i sensori, il cicalino e i tasti touch.
- Connettore **EXT-RELAY** (segnale, GND, 5V) e connettore **ESP32 UART** (3V3, TX, RX, IO0, GND): qui servono solo ad alimentare i sensori.

### Collegamenti

| Componente | Suo pin | Va a, sulla scheda |
|---|---|---|
| **Inner Aura** | Dati | IO16 |
| | Clock | IO17 |
| | 5 V e GND, inizio della striscia | OUTPUT 1 + e − (fusibile F2, 5 A) |
| | 5 V e GND, fine della striscia | OUTPUT 2 + e − (fusibile F3, 7,5 A) |
| **Outer Aura** | Dati | IO19 |
| | Clock | IO18 |
| | 5 V e GND, i due capi insieme | OUTPUT 3 + e − (fusibile F4, 5 A) |
| **Radar LD2410C** | TX | IO35 |
| | RX | IO14 |
| | VCC | EXT-RELAY 5V |
| | GND | EXT-RELAY GND |
| **Sensore di luce BH1750** | SDA | IO22 |
| | SCL | IO21 |
| | VCC | ESP32 UART 3V3, mai 5 V |
| | GND | ESP32 UART GND |
| | ADDR | Non collegato |
| **Cicalino** | Segnale (S) | IO23 |
| | GND (−) | OUTPUT 4 − |
| **Tasti touch** | Left | IO27 |
| | Right | IO15 |
| | OK | IO2 |
| | Esc | IO12 |
| **Riservati a Inner Glow** | Dati e 5 V | IO25 e OUTPUT 4 + (fusibile F5 non montato) |

- Ogni Aura ha il suo bus SPI. Su un bus in comune, una striscia mostrerebbe anche i colori dell'altra.
- IO12 è anche il pin di segnale di EXT-RELAY: lascia libero quel pin del connettore.

### Alimentazione

| Da | A |
|---|---|
| Alimentatore, uscita 5 V (2 fili) | POSITIVE IN (tutti e due i morsetti) |
| Alimentatore, uscita 0 V (2 fili) | NEGATIVE IN (tutti e due i morsetti) |
| POSITIVE IN | fusibile 1 A → interruttore → EXT-RELAY 5V |

L'ultima riga è il **ponte 5 V**. La scheda accetta anche 12 V, e il suo regolatore abbassa la tensione per l'ESP32. Partendo da 5 V ne resta troppo poca: sui pin 5V e 3V3 si misuravano 3,9 V e 2,7 V. Con il ponte sono 4,95 V e 3,3 V, con i due anelli in bianco pieno.

- **Il ponte vale solo con un alimentatore da 5 V.** Con 12 V distruggerebbe l'ESP32 e il radar.
- **Non collegare mai la porta USB con il ponte chiuso.** Per usare la USB, spegni l'alimentatore e apri l'interruttore del ponte.
- `the-circle.yaml` limita la corrente delle strisce a 4,5 A e 2 A (`power_estimation`) e la potenza del Wi-Fi a 10 dB, che evita un riavvio dopo un aggiornamento.
- Stacca la spina prima di lavorare dentro la cornice.

## Installazione

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/dvbit/the-circle
    components: [the_circle]
```

Parti da `the-circle.yaml`, che ha la configurazione completa: anelli, sensori, tasti touch e azioni. La parte del componente è:

```yaml
the_circle:
  id: circle
  strips:
    - light_id: i_a        # Strip 0: Inner Aura
    - light_id: o_a        # Strip 1: Outer Aura
    - light_id: i_g        # Strip 2: Inner Glow (facoltativo)
  num_profiles: 10
  layers_per_strip: 10                # da 1 a 10
  # Sensori locali per le regole
  lux_sensor_id: illuminance          # id del sensore BH1750
  presence_distance_id: detection_distance  # id del sensore LD2410
  buzzer_id: buzzer_output            # id dell'uscita LEDC
```

## Come funziona

### Profili, anelli e livelli

Un **profilo** è un'immagine completa per tutti gli anelli. Sono 10 e se ne vede uno alla volta. Ogni profilo ha:

- per ogni **anello** (Inner Aura, Outer Aura e il facoltativo Inner Glow), fino a 10 **livelli**;
- fino a cinque **regole**, che valgono per tutto il profilo: un suono, tre condizioni per mostrarlo e un sensore che lo richiama.

Un livello contiene una **primitiva**: un disegno semplice, come un punto o una barra, oppure una modifica ad altri livelli, come una rotazione. Ha i suoi parametri, colori e luminosità, e può seguire un'entità di Home Assistant.

```
Profilo "Orologio"
├── Inner Aura
│   ├── livello 1   Tacche   il quadrante
│   ├── livello 2   Punto    ore,    legato all'angolo delle ore
│   └── livello 3   Punto    minuti, legato all'angolo dei minuti
├── Outer Aura
│   └── livello 1   Scia     avanzamento del forno, legato a un sensore
└── Regole          solo sotto i 200 lux
```

### L'ordine di disegno

Ogni anello viene ridisegnato molte volte al secondo. Parte spento, poi i suoi livelli vengono disegnati uno dopo l'altro, dal primo all'ultimo. **Ogni livello copre quello che c'è già.** I colori non si mescolano: dove due livelli accendono lo stesso LED, vince l'ultimo. I LED che un livello non tocca restano come sotto.

| ![1. Tinta unita](images/step-build-1.svg) | ![+ 2. Tacche](images/step-build-2.svg) | ![+ 3. Punto, ore](images/step-build-3.svg) | ![+ 4. Punto, minuti](images/step-build-4.svg) |
|:-:|:-:|:-:|:-:|
| 1. Tinta unita | + 2. Tacche | + 3. Punto, ore | + 4. Punto, minuti |

Metti quindi prima gli sfondi e per ultimo ciò che conta di più. Con il livello Tinta unita alla fine, coprirebbe tutto l'orologio:

| ![Tacche, Punto, Punto, Tinta unita](images/step-build-5.svg) |
|:-:|
| Tacche, Punto, Punto, Tinta unita |

### Primitive che agiscono su altri livelli

Cinque primitive non disegnano nulla da sole:

- **Maschera**, **Ruota**, **Ripeti** e **Onda** modificano tutto ciò che sta **sotto** di loro sullo stesso anello, com'è in quel momento. Quello che viene dopo resta com'è.
- **Quando** decide se disegnare i livelli **successivi**.

La posizione di questi livelli cambia quindi il risultato:

| ![Arcobaleno, Tacche](images/step-order-1.svg) | ![Arcobaleno, Maschera, Tacche: le tacche restano tutte](images/step-order-2.svg) | ![Arcobaleno, Tacche, Maschera: nasconde anche le tacche](images/step-order-3.svg) |
|:-:|:-:|:-:|
| Arcobaleno, Tacche | Arcobaleno, **Maschera**, Tacche: le tacche restano tutte | Arcobaleno, Tacche, **Maschera**: nasconde anche le tacche |

Un anello non agisce mai su un altro. Per mostrare qualcosa per un po' sopra un orologio, metti Quando e i suoi livelli dopo l'orologio.

### Angoli ed entità

Gli angoli partono da ore 12 in senso orario: 90° è ore 3, 180° è ore 6.

Se colleghi un livello a un'entità, il suo valore diventa un angolo. Scegli tu un **intervallo**: il primo valore è 0° e il secondo 360°. Con l'intervallo da 0 a 6000, una potenza di 1500 W riempie un quarto dell'anello. I valori fuori intervallo si fermano agli estremi.

| Primitiva | Cosa imposta l'entità |
|---|---|
| Punto | la posizione |
| Arco, Scia, Sfumatura | la lunghezza, dall'angolo iniziale |
| Maschera | la lunghezza dell'arco |
| Ruota | una rotazione in più, da 0° a 360° |
| Onda, modo 2 | la luminosità |
| Soglie | il colore, e la posizione o la lunghezza |
| Segmenti | il primo valore, così com'è |
| Quando, Conto alla rovescia, Serie | vedi le loro sezioni: non usano l'intervallo |
| Tinta unita, Respiro, Rotazione, Lampeggio, Scintille, Cometa | solo il colore, con il colore in base al valore |

Gli stati a parole valgono come numeri: `on`, `home`, `open`, `locked`, `heat` e `armed_away` sono 1; `opening`, `closing` e `armed_home` sono 0,5; `triggered` e `cool` sono 2; `auto` è 3; ogni altra parola è 0. Se l'entità non è disponibile, i primi 13 tipi usano l'inizio dell'intervallo, quelli successivi non disegnano o non fanno nulla.

**La prima volta che usi un'entità, ricarica una volta l'integrazione ESPHome del dispositivo** (Impostazioni, Dispositivi e servizi, ESPHome): Home Assistant invia le entità nuove alla scheda solo quando si collega.

### Colore in base al valore

Un livello collegato a un'entità può prendere il colore dal valore. Due limiti creano tre zone: sotto il primo, tra i due, e dal secondo in su. Usano il valore reale, non l'angolo. Per esempio i limiti 2000 e 4500 rendono una barra di potenza verde fino a 2000 W, gialla fino a 4500 W e rossa oltre.

Sostituisce il primo colore del livello e funziona con Punto, Arco, Scia, Tinta unita, Sfumatura, Segmenti, Respiro, Rotazione, Lampeggio, Scintille, Cometa e Conto alla rovescia. Soglie e Serie lo usano sempre.

### Regole

Le regole appartengono al profilo, non a un anello. Quelle di luce, radar e presenza devono essere tutte vere, altrimenti tutti gli anelli restano spenti. La regola del cicalino suona soltanto, e solo per il profilo mostrato.

La regola di attivazione è diversa: vale per tutti i profili, anche per quelli non in mostra. Quando il suo sensore la attiva, il suo profilo prende il posto di quello sugli anelli, e poi glielo restituisce.

## Creare un profilo

### Con la card

La [card Lovelace](https://github.com/dvbit/the-circle-card) modifica ogni livello con l'anteprima dal vivo, senza YAML. Il suo README ha questi stessi esempi come passi per la card.

### Da Home Assistant

`ha_package_the_circle.yaml` contiene uno script che carica un profilo intero da una descrizione breve. Copia il file in `config/packages/` ([come funzionano i package](https://www.home-assistant.io/docs/configuration/packages/)), controlla la configurazione e riavvia. Se la tua scheda non si chiama `the_circle`, sostituisci `esphome.the_circle_` nel file.

Poi eseguilo da un'automazione, da uno script, o da **Strumenti, Azioni** in modalità YAML (Strumenti per sviluppatori prima della 2026.8):

```yaml
action: script.the_circle_load_profile
data:
  profile: 0                # da 0 a 9; il suo contenuto viene sostituito
  name: Clock
  inner:                    # livelli dell'Inner Aura, dal primo all'ultimo
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  outer:                    # lo stesso per l'Outer Aura
    - {type: trail, params: [0, 0, 0], color: [0, 128, 255], entity: sensor.dishwasher_progress, range: [0, 100]}
  rules:
    max_lux: 200
  save: true                # lo conserva dopo un riavvio
```

| Chiave di un livello | Significato | Se manca |
|---|---|---|
| `type` | La primitiva | obbligatoria |
| `params` | I suoi parametri, nell'ordine delle tabelle qui sotto | 0 |
| `color` | `[rosso, verde, blu]`, 0–255 | bianco |
| `colors` | Un elenco di massimo quattro colori, al posto di `color` | |
| `entity` | L'entità che lo guida | nessuna |
| `range` | Valori dell'entità per 0° e 360° | `[0, 100]` |
| `limits` | I due limiti del [colore in base al valore](#colore-in-base-al-valore) | spento |
| `limit_colors` | Colore basso, medio e alto | verde, giallo, rosso |
| `brightness` | 0–255 | 255 |

| Chiave del profilo | Significato | Se manca |
|---|---|---|
| `profile` | 0–9 | obbligatoria |
| `name` | Massimo 15 caratteri | invariato |
| `inner`, `outer` | Livelli di ogni anello, al massimo 10 | l'anello viene svuotato |
| `glow` | Livelli dell'Inner Glow, se presente | invariato |
| `rules` | `buzzer`, `max_lux`, `max_distance`, `presence`, `activate` | tolte |
| `show` | Lo rende il profilo attivo | `true` |
| `save` | Scrive tutti i profili in flash | `false` |

Se una primitiva non esiste o un anello ha più di 10 livelli, lo script non cambia nulla e scrive un errore nel log.

### Con le azioni della scheda

Lo script chiama le azioni della scheda, che puoi usare anche per cambiare un solo livello. `strip` è 0 per l'Inner Aura, 1 per l'Outer Aura e 2 per l'Inner Glow. `layer` va da 0 a 9, quindi il livello 1 della card è `layer: 0`. `configure_layer` richiede tutti i campi:

```yaml
# Scia: il primo livello dell'Outer Aura
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 1
    layer: 0
    type: 3
    color_r: 0
    color_g: 255
    color_b: 0
    param0: 0
    param1: 0
    param2: 0
    param3: 0
    entity_id: sensor.house_power
    value_min: 0
    value_max: 6000
    intensity: 255
# Colore in base al valore
- action: esphome.the_circle_set_threshold
  data:
    profile: 0
    strip: 1
    layer: 0
    enabled: 1
    threshold1: 2000
    threshold2: 4500
    r0: 0
    g0: 255
    b0: 0
    r1: 255
    g1: 255
    b1: 0
    r2: 255
    g2: 0
    b2: 0
```

`configure_layer` crea il livello da zero: chiama `set_layer_color` e `set_threshold` dopo.

## Primitive

Le primitive per i livelli sono 21, più 5 regole. Clicca un nome per le impostazioni e gli esempi.

**Forme**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Punto](images/dot.svg)<br>**[Punto](#punto)** | ![Arco](images/arc.svg)<br>**[Arco](#arco)** | ![Scia](images/trail.svg)<br>**[Scia](#scia)** | ![Tinta unita](images/solid.svg)<br>**[Tinta unita](#tinta-unita)** |
| ![Sfumatura](images/gradient.svg)<br>**[Sfumatura](#sfumatura)** | ![Segmenti](images/segment.svg)<br>**[Segmenti](#segmenti)** | ![Tacche](images/ticks.svg)<br>**[Tacche](#tacche)** |  |

**Movimento**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Respiro](images/pulse.svg)<br>**[Respiro](#respiro)** | ![Rotazione](images/spin.svg)<br>**[Rotazione](#rotazione)** | ![Arcobaleno](images/rainbow.svg)<br>**[Arcobaleno](#arcobaleno)** | ![Lampeggio](images/strobe.svg)<br>**[Lampeggio](#lampeggio)** |
| ![Scintille](images/sparkle.svg)<br>**[Scintille](#scintille)** | ![Cometa](images/comet.svg)<br>**[Cometa](#cometa)** |  |  |

**Dati e tempo**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Soglie](images/threshold.svg)<br>**[Soglie](#soglie)** | ![Conto alla rovescia](images/countdown.svg)<br>**[Conto alla rovescia](#conto-alla-rovescia)** | ![Serie](images/series.svg)<br>**[Serie](#serie)** |  |

**Modificare altri livelli**

| | | | |
|:-:|:-:|:-:|:-:|
| ![Quando](images/when.svg)<br>**[Quando](#quando)** | ![Maschera](images/mask.svg)<br>**[Maschera](#maschera)** | ![Ruota](images/rotate.svg)<br>**[Ruota](#ruota)** | ![Ripeti](images/repeat.svg)<br>**[Ripeti](#ripeti)** |
| ![Onda](images/wave.svg)<br>**[Onda](#onda)** |  |  |  |

Gli esempi mostrano la parte da mettere in [`script.the_circle_load_profile`](#da-home-assistant). Usano l'Inner Aura (`inner`), ma vanno bene su qualsiasi anello. I valori che mancano in fondo a `params` sono 0. Sostituisci le entità con le tue.

### Forme

#### Punto

`dot` · tipo 1

Un punto a un angolo, fisso o dato da un'entità. Serve per lancette e indicatori.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Angolo | Posizione. Non usato con un'entità | 0–360 |
| `param1` | Ampiezza | LED in più per lato | 0 = 1 LED |

Esempio: **Lancetta delle ore**

![Lancetta delle ore](images/example-dot-1.svg)

```yaml
inner:
  - {type: dot, params: [0, 3], color: [255, 0, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
```

Esempio: **Direzione del sole, con il nord a ore 12**

![Direzione del sole, con il nord a ore 12](images/example-dot-2.svg)

```yaml
inner:
  - {type: dot, params: [0, 5], color: [255, 200, 0], entity: sensor.sun_solar_azimuth, range: [0, 360]}
```

Questo sensore dell'integrazione Sole all'inizio è disattivato: abilitalo nelle impostazioni della sua entità.

#### Arco

`arc` · tipo 2

Una parte accesa dell'anello tra due angoli. Può passare da ore 12. Al valore minimo resta acceso un LED.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Inizio | Angolo iniziale | 0–360 |
| `param1` | Fine | Angolo finale. Con un'entità: inizio + valore | 0–360 |

Esempio: **Orario di lavoro sul quadrante, dalle 9 alle 17**

![Orario di lavoro sul quadrante, dalle 9 alle 17](images/example-arc-1.svg)

```yaml
inner:
  - {type: arc, params: [270, 150], color: [0, 60, 120]}
```

Esempio: **Batteria del telefono, da ore 6**

![Batteria del telefono, da ore 6](images/example-arc-2.svg)

```yaml
inner:
  - {type: arc, params: [180, 0], color: [0, 200, 255], entity: sensor.phone_battery_level, range: [0, 100]}
```

#### Scia

`trail` · tipo 3

Una barra di avanzamento, in tinta unita o sfumata. Al valore minimo è spenta.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Inizio | Angolo iniziale | 0–360 |
| `param1` | Fine | Angolo finale. Con un'entità: inizio + valore | 0–360 |
| `param2` | Riempimento | 0 un colore, 1 sfumata dal primo al secondo colore | 0–1 |

Esempio: **Avanzamento della lavastoviglie**

![Avanzamento della lavastoviglie](images/example-trail-1.svg)

```yaml
inner:
  - {type: trail, params: [0, 0, 0], color: [0, 128, 255], entity: sensor.dishwasher_progress, range: [0, 100]}
```

Esempio: **Avanzamento del forno, sfumato dal verde al rosso**

![Avanzamento del forno, sfumato dal verde al rosso](images/example-trail-2.svg)

```yaml
inner:
  - {type: trail, params: [0, 0, 1], colors: [[0, 255, 0], [255, 0, 0]], entity: sensor.oven_progress, range: [0, 100]}
```

#### Tinta unita

`solid` · tipo 4

Tutto l'anello di un colore. Usala come sfondo, oppure collegala a un'entità e fai seguire al colore il valore.

Esempio: **Luce notturna tenue**

![Luce notturna tenue](images/example-solid-1.svg)

```yaml
inner:
  - {type: solid, color: [255, 140, 40], brightness: 60}
```

Esempio: **Porta d'ingresso: rossa se aperta, verde se chiusa a chiave**

![Porta d'ingresso: rossa se aperta, verde se chiusa a chiave](images/example-solid-2.svg)

```yaml
inner:
  - {type: solid, color: [255, 255, 255], entity: lock.front_door, range: [0, 1], limits: [0.5, 2], limit_colors: [[255, 0, 0], [0, 255, 0], [0, 255, 0]]}
```

#### Sfumatura

`gradient` · tipo 5

Una sfumatura dal primo al secondo colore lungo un arco.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Inizio | Angolo iniziale | 0–360 |
| `param1` | Fine | Angolo finale. Con un'entità: inizio + valore | 0–360 |

Esempio: **Tramonto sulla metà alta**

![Tramonto sulla metà alta](images/example-gradient-1.svg)

```yaml
inner:
  - {type: gradient, params: [270, 90], colors: [[255, 60, 0], [120, 0, 160]]}
```

Esempio: **Livello della cisterna, dal blu al bianco**

![Livello della cisterna, dal blu al bianco](images/example-gradient-2.svg)

```yaml
inner:
  - {type: gradient, params: [0, 0], colors: [[0, 40, 255], [200, 230, 255]], entity: sensor.water_tank_level, range: [0, 100]}
```

#### Segmenti

`segment` · tipo 6

Fino a quattro parti, ognuna in proporzione al suo valore e con il suo colore.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Valore 1 | Grandezza della parte 1. Non usato con un'entità | ≥ 0 |
| `param1` | Valore 2 | Grandezza della parte 2 | ≥ 0 |
| `param2` | Valore 3 | Grandezza della parte 3 | ≥ 0 |
| `param3` | Valore 4 | Grandezza della parte 4 | ≥ 0 |

Un'entità può dare solo il primo valore: gli altri tre sono fissi.

Esempio: **Come si divide una giornata: sonno, lavoro, casa, tempo libero**

![Come si divide una giornata: sonno, lavoro, casa, tempo libero](images/example-segment-1.svg)

```yaml
inner:
  - {type: segment, params: [8, 8, 3, 5], colors: [[60, 60, 200], [255, 120, 0], [0, 180, 120], [255, 220, 0]]}
```

#### Tacche

`ticks` · tipo 21

Tacche a distanza uguale, da ore 12.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Tacche | Quante | 1–60 |
| `param1` | Grande ogni | Una tacca grande ogni tante, 0 = nessuna | 0–60 |
| `param2` | Dimensione normale | LED in più per lato | 0–10 |
| `param3` | Dimensione grande | LED in più per lato | 0–10 |

Il primo colore è delle tacche normali, il secondo di quelle grandi. Se il secondo è nero, usano entrambe il primo.

Esempio: **Quadrante con i quarti gialli**

![Quadrante con i quarti gialli](images/example-ticks-1.svg)

```yaml
inner:
  - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [255, 200, 0]]}
```

Esempio: **Una tacca al minuto, grande ogni cinque**

![Una tacca al minuto, grande ogni cinque](images/example-ticks-2.svg)

```yaml
inner:
  - {type: ticks, params: [60, 5, 0, 1], colors: [[30, 30, 45], [150, 150, 190]]}
```

### Movimento

#### Respiro

`pulse` · tipo 7

Tutto l'anello si accende e si spegne piano.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Velocità | Cicli al minuto | > 0 |
| `param1` | Minimo | Luminosità minima | 0–1 |
| `param2` | Massimo | Luminosità massima | 0–1 |

Esempio: **Respiro bianco lento**

![Respiro bianco lento](images/example-pulse-1.svg)

```yaml
inner:
  - {type: pulse, params: [10, 0.05, 1], color: [255, 255, 255], brightness: 180}
```

Esempio: **Respiro nel colore del livello di CO₂**

![Respiro nel colore del livello di CO₂](images/example-pulse-2.svg)

```yaml
inner:
  - {type: pulse, params: [20, 0.2, 1], color: [255, 255, 255], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200]}
```

#### Rotazione

`spin` · tipo 8

Un punto che gira di continuo.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Ampiezza | LED in più per lato | ≥ 0 |
| `param1` | Velocità | Giri al minuto | > 0 |
| `param2` | Verso | 0 orario, 1 antiorario | 0–1 |

Esempio: **Segno di attesa**

![Segno di attesa](images/example-spin-1.svg)

```yaml
inner:
  - {type: spin, params: [2, 20, 0], color: [255, 170, 0]}
```

Esempio: **Un giro al minuto**

![Un giro al minuto](images/example-spin-2.svg)

```yaml
inner:
  - {type: spin, params: [0, 1, 0], color: [0, 90, 255]}
```

Impiega un minuto, ma non indica i secondi reali.

#### Arcobaleno

`rainbow` · tipo 9

Tutti i colori sull'anello, in rotazione.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Velocità | Giri al minuto | > 0 |

Esempio: **Arcobaleno lento e tenue**

![Arcobaleno lento e tenue](images/example-rainbow-1.svg)

```yaml
inner:
  - {type: rainbow, params: [3], brightness: 80}
```

#### Lampeggio

`strobe` · tipo 10

Tutto l'anello lampeggia. Quando è spento si vedono i livelli sotto.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Frequenza | Lampeggi al secondo | > 0 |
| `param1` | Tempo acceso | Quota di tempo in cui è acceso | 0–1 |

I lampeggi veloci possono provocare crisi in chi soffre di epilessia fotosensibile: resta sotto i 3 al secondo dove può vederli qualcun altro.

Esempio: **Avviso**

![Avviso](images/example-strobe-1.svg)

```yaml
inner:
  - {type: strobe, params: [2, 0.5], color: [255, 0, 0]}
```

Esempio: **Faro: un lampo breve ogni due secondi**

![Faro: un lampo breve ogni due secondi](images/example-strobe-2.svg)

```yaml
inner:
  - {type: strobe, params: [0.5, 0.1], color: [255, 255, 255]}
```

#### Scintille

`sparkle` · tipo 11

LED casuali che si accendono e si spengono.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Densità | Quota di LED accesi | 0–1 |
| `param1` | Velocità | Cambi al secondo | > 0 |

Esempio: **Luccichio caldo**

![Luccichio caldo](images/example-sparkle-1.svg)

```yaml
inner:
  - {type: sparkle, params: [0.05, 5], color: [255, 190, 90]}
```

Esempio: **Neve**

![Neve](images/example-sparkle-2.svg)

```yaml
inner:
  - {type: sparkle, params: [0.15, 2], color: [190, 220, 255], brightness: 150}
```

#### Cometa

`comet` · tipo 12

Un punto che gira con una coda che sfuma.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Velocità | Giri al minuto | > 0 |
| `param1` | Coda | Lunghezza in LED | ≥ 1 |
| `param2` | Verso | 0 orario, 1 antiorario | 0–1 |

Esempio: **Lavoro in corso**

![Lavoro in corso](images/example-comet-1.svg)

```yaml
inner:
  - {type: comet, params: [10, 40, 0], color: [0, 255, 200]}
```

Esempio: **Antioraria, coda corta**

![Antioraria, coda corta](images/example-comet-2.svg)

```yaml
inner:
  - {type: comet, params: [20, 15, 1], color: [180, 60, 255]}
```

### Dati e tempo

#### Soglie

`threshold` · tipo 13

Il colore dipende dal valore di un'entità: basso, medio o alto. Limiti e colori sono quelli del [colore in base al valore](#colore-in-base-al-valore), qui sempre attivo.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Mostra come | 0 tutto l'anello, 1 barra, 2 punto | 0–2 |
| `param1` | Ampiezza | LED in più per lato | ≥ 0 |

L'entità è obbligatoria. Per una barra è meglio Scia con il colore in base al valore: al massimo dell'intervallo la barra di Soglie mostra un solo LED.

Esempio: **Qualità dell'aria a colpo d'occhio**

![Qualità dell'aria a colpo d'occhio](images/example-threshold-1.svg)

```yaml
inner:
  - {type: threshold, params: [0], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200], brightness: 150}
```

Esempio: **Umidità come indicatore colorato**

![Umidità come indicatore colorato](images/example-threshold-2.svg)

```yaml
inner:
  - {type: threshold, params: [2, 4], entity: sensor.living_room_humidity, range: [0, 100], limits: [40, 60], limit_colors: [[255, 120, 0], [0, 255, 0], [0, 90, 255]]}
```

#### Conto alla rovescia

`countdown` · tipo 24

Un anello che si svuota in un tempo dato. Lo misura la scheda.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Secondi | Durata | 1–86400 |
| `param1` | Inizio | Angolo iniziale | 0–360 |
| `param2` | Verso | Il buio cresce in senso 0 orario, 1 antiorario | 0–1 |

L'entità è obbligatoria: quando si accende avvia il conto, quando si spegne lo annulla. Con un timer di Home Assistant lo stato `active` vale acceso, ma la durata resta quella indicata qui.

Continua se cambia il profilo o se l'entità diventa non disponibile. Un riavvio della scheda lo annulla. Con i limiti il colore segue la percentuale rimasta.

Esempio: **Tè, 4 minuti**

![Tè, 4 minuti](images/example-countdown-1.svg)

```yaml
inner:
  - {type: countdown, params: [240, 0, 0], color: [0, 200, 120], entity: input_boolean.tea_timer}
```

Esempio: **Timer del bucato che diventa giallo, poi rosso**

![Timer del bucato che diventa giallo, poi rosso](images/example-countdown-2.svg)

```yaml
inner:
  - {type: countdown, params: [3600, 0, 0], color: [0, 255, 0], entity: timer.laundry, limits: [10, 30], limit_colors: [[255, 0, 0], [255, 255, 0], [0, 255, 0]]}
```

#### Serie

`series` · tipo 25

Settori uguali, colorati da un elenco di numeri in un'entità, come `0.12,0.15,0.31`.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Settori | 0 = quanti i valori | 0, 2–48 |
| `param1` | Inizio | Angolo iniziale | 0–360 |

L'entità è obbligatoria. Limiti e colori sono quelli del [colore in base al valore](#colore-in-base-al-valore), qui sempre attivo.

Home Assistant limita uno stato a 255 caratteri: con 24 prezzi usa al massimo 3 decimali. Un valore mancante o illeggibile lascia il settore come disegnato sotto.

Esempio: **Prezzi dell'energia della giornata, ora per ora**

![Prezzi dell'energia della giornata, ora per ora](images/example-series-1.svg)

```yaml
inner:
  - {type: series, params: [24, 0], entity: sensor.energy_prices_today, limits: [0.15, 0.25]}
```

Esempio: **Pioggia nella prossima ora, ogni 5 minuti**

![Pioggia nella prossima ora, ogni 5 minuti](images/example-series-2.svg)

```yaml
inner:
  - {type: series, params: [12, 0], entity: sensor.rain_next_hour, limits: [0.1, 2], limit_colors: [[20, 20, 40], [0, 120, 255], [160, 0, 255]]}
```

### Modificare altri livelli

#### Quando

`when` · tipo 18

Mostra i livelli successivi solo finché una condizione è vera, o per un certo tempo da quando lo diventa.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Livelli | Quanti dei livelli successivi controlla, contando i vuoti | 1–9 |
| `param1` | Condizione | 0 acceso, 1 spento, 2 sopra, 3 sotto, 4 ogni cambiamento | 0–4 |
| `param2` | Limite | Per sopra e sotto | qualsiasi |
| `param3` | Secondi | 0 = finché la condizione è vera | 0–86400 |

L'entità è obbligatoria. "Ogni cambiamento" serve per i campanelli e le altre entità evento; dura 10 secondi se non indichi un tempo.

Con un tempo impostato i livelli restano per tutta la durata, e un nuovo evento la fa ripartire. Il primo valore dopo un riavvio non la avvia mai.

Esempio: **Lampeggia per 10 secondi quando suonano**

![Lampeggia per 10 secondi quando suonano](images/example-when-1.svg)

```yaml
inner:
  # Ogni cambiamento, 10 secondi, 1 livello
  - {type: when, params: [1, 4, 0, 10], entity: event.doorbell}
  # Ciò che mostra
  - {type: strobe, params: [2, 0.5], color: [255, 0, 0]}
```

Esempio: **Anello rosso finché il freezer è sopra i -15 °C**

![Anello rosso finché il freezer è sopra i -15 °C](images/example-when-2.svg)

```yaml
inner:
  - {type: when, params: [1, 2, -15, 0], entity: sensor.freezer_temperature}
  - {type: pulse, params: [30, 0.2, 1], color: [255, 0, 0]}
```

#### Maschera

`mask` · tipo 19

Tiene un arco di ciò che sta sotto e spegne il resto, o il contrario.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Inizio | Angolo iniziale | 0–360 |
| `param1` | Fine | Angolo finale. Non usato con un'entità: il valore dà la lunghezza | 0–360 |
| `param2` | Modo | 0 tiene l'arco, 1 lo spegne | 0–1 |

Esempio: **Barra di avanzamento arcobaleno**

![Barra di avanzamento arcobaleno](images/example-mask-1.svg)

```yaml
inner:
  - {type: rainbow, params: [5]}
  - {type: mask, params: [0, 360, 0], entity: sensor.oven_progress, range: [0, 100]}
```

Esempio: **Escludi la parte bassa dell'anello**

![Escludi la parte bassa dell'anello](images/example-mask-2.svg)

```yaml
inner:
  - {type: solid, color: [0, 120, 255]}
  - {type: mask, params: [150, 210, 1]}
```

#### Ruota

`rotate` · tipo 20

Ruota tutto ciò che sta sotto: di un angolo fisso, di continuo, o secondo il valore di un'entità.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Angolo | Rotazione fissa | -360–360 |
| `param1` | Velocità | Giri al minuto, negativo è antiorario | -60–60 |

Con un'entità il valore aggiunge da 0° (al minimo) a 360° (al massimo).

Esempio: **Orologio a ombra**

![Orologio a ombra](images/example-rotate-1.svg)

```yaml
inner:
  - {type: dot, params: [0, 5], color: [255, 255, 255], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
  - {type: dot, params: [0, 3], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  - {type: rotate, params: [180, 0]}
```

La luce sta dalla parte opposta dell'ora: un dito al centro proietta l'ombra sull'ora giusta.

Esempio: **Sfumatura in movimento**

![Sfumatura in movimento](images/example-rotate-2.svg)

```yaml
inner:
  - {type: gradient, params: [0, 300], colors: [[0, 20, 60], [0, 200, 255]]}
  - {type: rotate, params: [0, 10]}
```

#### Ripeti

`repeat` · tipo 22

Ripete ciò che sta sotto lungo l'anello.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Copie | Quante in tutto | 2–12 |
| `param1` | Modo | 0 tutto il disegno, ruotato; 1 il primo spicchio; 2 il primo spicchio, uno sì e uno no a specchio | 0–2 |

Gli spicchi partono da ore 12. Nel modo 0, dove le copie si incontrano, vince l'originale.

Esempio: **Tre comete che si inseguono**

![Tre comete che si inseguono](images/example-repeat-1.svg)

```yaml
inner:
  - {type: comet, params: [10, 40, 0], color: [0, 255, 200]}
  - {type: repeat, params: [3, 0]}
```

Esempio: **Volume che cresce sui due lati, dall'alto in basso**

![Volume che cresce sui due lati, dall'alto in basso](images/example-repeat-2.svg)

```yaml
inner:
  # 0–100 % riempie metà anello
  - {type: trail, params: [0, 0, 0], color: [180, 60, 255], entity: sensor.living_room_volume, range: [0, 200]}
  - {type: repeat, params: [2, 2]}
```

#### Onda

`wave` · tipo 23

Cambia la luminosità di tutto ciò che sta sotto.

| Parametro | Nome | Significato | Valori |
|:-:|---|---|---|
| `param0` | Modo | 0 respira, 1 lampeggia, 2 segue l'entità | 0–2 |
| `param1` | Velocità | Cicli al minuto, per i modi 0 e 1 | 1–300 |
| `param2` | Minimo | Luminosità minima | 0–1 |
| `param3` | Massimo | Luminosità massima | 0–1 |

Il modo 2 richiede un'entità. Finché non è disponibile, la luminosità resta al minimo.

Esempio: **Una sfumatura che respira**

![Una sfumatura che respira](images/example-wave-1.svg)

```yaml
inner:
  - {type: gradient, params: [0, 360], colors: [[255, 60, 0], [120, 0, 255]]}
  - {type: wave, params: [0, 20, 0.2, 1]}
```

Esempio: **Più tenue in una stanza buia**

![Più tenue in una stanza buia](images/example-wave-2.svg)

```yaml
inner:
  - {type: ticks, params: [12, 3, 0, 1], color: [255, 255, 255]}
  - {type: wave, params: [2, 30, 0.1, 1], entity: sensor.living_room_illuminance, range: [0, 200]}
```

### Regole di un profilo

#### Cicalino

![Cicalino](images/buzzer.svg)

`buzzer` · tipo 14, slot 0

Suona quando un'entità si accende, mentre il suo profilo è attivo.

Suono: 0 `notify`, 1 `alert`, 2 `alarm`, 3 `chime`, 4 `success`, 5 `error`. I suoni differono per il ritmo, non per la nota.

Esempio: **Suono quando il forno ha finito**

```yaml
rules:
  buzzer: {sound: chime, entity: binary_sensor.oven_finished}
```

#### Regola luce

![Regola luce](images/lux_gate.svg)

`lux_gate` · tipo 15, slot 1

Mostra il profilo solo se la stanza è abbastanza buia, secondo il sensore di luce della scheda.

Limite in lux.

Esempio: **Solo sotto i 300 lux**

```yaml
rules:
  max_lux: 300
```

#### Regola radar

![Regola radar](images/mmwave_gate.svg)

`mmwave_gate` · tipo 16, slot 2

Mostra il profilo solo se il radar della scheda vede qualcuno vicino.

Distanza in cm.

Esempio: **Solo con qualcuno entro 2 metri**

```yaml
rules:
  max_distance: 200
```

#### Regola presenza

![Regola presenza](images/ha_presence_gate.svg)

`ha_presence_gate` · tipo 17, slot 3

Mostra il profilo solo finché un'entità di Home Assistant è accesa o in casa.

Nessun parametro: solo l'entità.

Esempio: **Solo se il soggiorno è occupato**

```yaml
rules:
  presence: binary_sensor.living_room_occupancy
```

#### Attiva profilo

![Attiva profilo](images/activate_profile.svg)

`activate_profile` · tipo 26, slot 4

Mostra il suo profilo quando un'entità si accende, si spegne o cambia, qualunque sia il profilo in mostra in quel momento. L'entità può essere un sensore binario, un interruttore, una luce o un aiutante: basta che abbia gli stati acceso e spento.

Avvio (`when` nello script): 0 `turns_on`, si accende; 1 `turns_off`, si spegne; 2 `changes`, cambia. Secondi: poi torna il profilo precedente; 0 = il profilo resta; -1 (`until_back: true` nello script) = il profilo precedente torna quando l'entità cambia di nuovo.

- Se il sensore fa ripartire la regola prima della fine, il tempo riparte da capo.
- Se sono in corso due regole, si vede l'ultima partita. Quando finisce torna l'altra, se è ancora in corso.
- Se scegli tu un profilo, o lo fa un'automazione, quello resta e le regole in corso si annullano. Ripartono la prossima volta che il loro sensore le attiva.
- Lo stato che il sensore ha già quando la scheda si riavvia, o quando crei la regola, non la fa partire. Un sensore non disponibile non cambia nulla.
- La prima volta che usi un sensore, ricarica una volta l'integrazione ESPHome del dispositivo: fino ad allora la scheda non lo riceve e la regola non parte.
- Le altre regole del profilo valgono ancora: se quella della luce non è soddisfatta, gli anelli restano spenti.
- Se salvi i profili mentre una regola è in corso, dopo un riavvio torna il profilo precedente.

La regola richiede il firmware 3.3 e la card 2.3. Per farla partire quando il sensore si spegne o cambia servono il firmware 3.4 e la card 2.4; le regole già create partono ancora quando si accende.

Esempio: **Mostra il profilo per 30 secondi quando suonano**

```yaml
rules:
  activate: {entity: binary_sensor.doorbell_ringing, seconds: 30}
```

Esempio: **Mostra il profilo finché la TV è accesa**

```yaml
rules:
  activate: {entity: binary_sensor.tv_on, until_back: true}
```

Esempio: **La sera passa a questo profilo e restaci**

```yaml
rules:
  activate: {entity: binary_sensor.evening, seconds: 0}
```

Esempio: **Su un profilo vuoto: anelli spenti finché la lampada è spenta**

```yaml
rules:
  activate: {entity: switch.lamp, when: turns_off, until_back: true}
```

Esempio: **Mostra il profilo per 10 secondi ogni volta che la porta si apre o si chiude**

```yaml
rules:
  activate: {entity: binary_sensor.front_door, when: changes, seconds: 10}
```

## Profili combinati

Profili completi, fatti con più primitive. Ognuno è pronto da eseguire come azione di Home Assistant. `profile` è la posizione da usare, da 0 a 9: **il suo contenuto viene sostituito**. Aggiungi `save: true` per conservare il profilo dopo un riavvio della scheda. Nelle immagini il cerchio esterno è l'Inner Aura, e il tempo scorre più veloce del reale.

| | | |
|:-:|:-:|:-:|
| [Orologio della sera](#orologio-della-sera) | [Energia adesso](#energia-adesso) | [Prezzi dell'energia](#prezzi-dellenergia) |
| [Timer pomodoro](#timer-pomodoro) | [Chi è in casa](#chi-è-in-casa) | [Timer della pasta](#timer-della-pasta) |
| [Vento](#vento) | [Temperatura in casa e fuori](#temperatura-in-casa-e-fuori) | [Allarme intrusione delle telecamere](#allarme-intrusione-delle-telecamere) |
| [Qualità dell'aria](#qualità-dellaria) | [Forno e lavatrice](#forno-e-lavatrice) | [Campanello](#campanello) |

### Orologio della sera

![Orologio della sera](images/profile-clock.svg)

Un orologio che si accende solo al buio e se c'è qualcuno vicino.

```yaml
action: script.the_circle_load_profile
data:
  profile: 0
  name: Clock
  inner:
    # Quadrante
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    # Ore
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    # Minuti
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
  rules:
    max_lux: 200
    max_distance: 300
```

Le lancette vengono dopo il quadrante, quindi ne coprono le tacche. I due sensori degli angoli sono in `ha_package_the_circle.yaml`.

### Energia adesso

![Energia adesso](images/profile-energy.svg)

La potenza usata dalla casa su un anello e quella solare sull'altro, entrambe da 0 a 6 kW. Le scintille dicono che stai immettendo in rete.

```yaml
action: script.the_circle_load_profile
data:
  profile: 1
  name: Energy
  inner:
    # Casa, W
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.house_power, range: [0, 6000], limits: [2000, 4500]}
    # Una tacca per ogni kW
    - {type: ticks, params: [6, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Solare, W
    - {type: trail, params: [0, 0, 0], color: [255, 150, 0], entity: sensor.solar_power, range: [0, 6000]}
    # Immissione sopra 100 W
    - {type: when, params: [1, 2, 100, 0], entity: sensor.grid_export_power}
    - {type: sparkle, params: [0.12, 6], color: [0, 255, 80]}
    - {type: ticks, params: [6, 0, 0, 0], color: [255, 255, 255], brightness: 120}
```

Se la barra arancione è più lunga dell'altra, il sole copre la casa.

### Prezzi dell'energia

![Prezzi dell'energia](images/profile-prices.svg)

I 24 prezzi della giornata a settori, con un indicatore sull'ora attuale. L'altro anello ha il colore del prezzo attuale.

```yaml
action: script.the_circle_load_profile
data:
  profile: 2
  name: Prices
  inner:
    # Prezzo di ogni ora
    - {type: series, params: [24, 0], entity: sensor.energy_prices_today, limits: [0.15, 0.25], brightness: 150}
    # Bordo nero, per far risaltare l'indicatore
    - {type: dot, params: [0, 4], color: [0, 0, 0], entity: sensor.hour_of_day, range: [0, 24]}
    # Ora attuale
    - {type: dot, params: [0, 2], color: [255, 255, 255], entity: sensor.hour_of_day, range: [0, 24]}
  outer:
    # Prezzo attuale
    - {type: threshold, params: [0], entity: sensor.energy_price_now, range: [0, 0.5], limits: [0.15, 0.25], brightness: 120}
```

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
template:
  - sensor:
      # Un elenco come 0.121,0.115,... : metti la tua entità e il tuo attributo
      - name: Energy prices today
        state: >
          {{ state_attr('sensor.my_prices', 'prices') | map('round', 3) | join(',') }}
        availability: >
          {{ state_attr('sensor.my_prices', 'prices') is not none }}
      - name: Hour of day
        state: "{{ now().hour + now().minute / 60 }}"
```

</details>

### Timer pomodoro

![Timer pomodoro](images/profile-pomodoro.svg)

25 minuti di lavoro in rosso, poi 5 di pausa in verde. L'altro anello conta i turni finiti, fino a quattro.

```yaml
action: script.the_circle_load_profile
data:
  profile: 3
  name: Pomodoro
  inner:
    # Lavoro, 25 minuti
    - {type: countdown, params: [1500, 0, 0], color: [255, 30, 0], entity: input_boolean.pomodoro_focus}
    # Pausa, 5 minuti
    - {type: countdown, params: [300, 0, 0], color: [0, 220, 80], entity: input_boolean.pomodoro_break}
    # Cinque parti uguali: 5 minuti di lavoro o 1 di pausa
    - {type: ticks, params: [5, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Quattro tacche larghe
    - {type: ticks, params: [4, 0, 10, 0], color: [255, 120, 0]}
    # Al centro di ogni quarto
    - {type: rotate, params: [45, 0]}
    # Mostra solo i turni finiti
    - {type: mask, params: [0, 360, 0], entity: counter.pomodoro, range: [0, 4]}
  rules:
    buzzer: {sound: chime, entity: input_boolean.pomodoro_break}
```

Per partire accendi `input_boolean.pomodoro_focus`. Le automazioni passano dal lavoro alla pausa e viceversa, e si fermano dopo quattro turni.

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
input_boolean:
  pomodoro_focus:
    name: Pomodoro focus
  pomodoro_break:
    name: Pomodoro break

counter:
  pomodoro:
    name: Pomodoro rounds
    minimum: 0
    maximum: 4

automation:
  - alias: Pomodoro - from work to break
    id: pomodoro_focus_over
    triggers:
      - trigger: state
        entity_id: input_boolean.pomodoro_focus
        to: "on"
        for:
          minutes: 25
    actions:
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pomodoro_focus
      - action: counter.increment
        target:
          entity_id: counter.pomodoro
      - action: input_boolean.turn_on
        target:
          entity_id: input_boolean.pomodoro_break
  - alias: Pomodoro - from break to work
    id: pomodoro_break_over
    triggers:
      - trigger: state
        entity_id: input_boolean.pomodoro_break
        to: "on"
        for:
          minutes: 5
    actions:
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pomodoro_break
      - if:
          - condition: numeric_state
            entity_id: counter.pomodoro
            below: 4
        then:
          - action: input_boolean.turn_on
            target:
              entity_id: input_boolean.pomodoro_focus
        else:
          - action: counter.reset
            target:
              entity_id: counter.pomodoro
```

</details>

### Chi è in casa

![Chi è in casa](images/profile-presence.svg)

Ogni persona ha un quarto dell'anello, colorato quando è in casa e grigio quando è fuori. L'altro anello respira finché c'è qualcuno in soggiorno.

```yaml
action: script.the_circle_load_profile
data:
  profile: 4
  name: At home
  inner:
    # Un quarto grigio…
    - {type: arc, params: [5, 85], color: [35, 35, 45]}
    # …ripetuto quattro volte
    - {type: repeat, params: [4, 1]}
    # Anna è in casa
    - {type: when, params: [1, 0, 0, 0], entity: person.anna}
    - {type: arc, params: [5, 85], color: [255, 120, 0]}
    # Ben è in casa
    - {type: when, params: [1, 0, 0, 0], entity: person.ben}
    - {type: arc, params: [95, 175], color: [0, 120, 255]}
    # Carla è in casa
    - {type: when, params: [1, 0, 0, 0], entity: person.carla}
    - {type: arc, params: [185, 265], color: [255, 0, 120]}
    # Dan è in casa
    - {type: when, params: [1, 0, 0, 0], entity: person.dan}
    - {type: arc, params: [275, 355], color: [0, 220, 90]}
  outer:
    # Soggiorno occupato
    - {type: when, params: [1, 0, 0, 0], entity: binary_sensor.living_room_occupancy}
    - {type: pulse, params: [10, 0.15, 0.7], color: [90, 120, 255]}
```

Usa tutti i 10 livelli dell'anello. Per tre persone usa i terzi: archi di 110° e Ripeti con 3 copie.

### Timer della pasta

![Timer della pasta](images/profile-pasta.svg)

Nove minuti, una tacca ciascuno. L'anello è verde, poi giallo, e rosso nell'ultimo minuto. Quando la pasta è pronta l'altro anello lampeggia e il cicalino suona.

```yaml
action: script.the_circle_load_profile
data:
  profile: 5
  name: Pasta
  inner:
    # 9 minuti, colore in base alla percentuale rimasta
    - {type: countdown, params: [540, 0, 0], color: [0, 255, 0], entity: input_boolean.pasta_timer, limits: [11.2, 34], limit_colors: [[255, 0, 0], [255, 255, 0], [0, 255, 0]]}
    # Una tacca al minuto
    - {type: ticks, params: [9, 0, 1, 0], color: [255, 255, 255], brightness: 120}
  outer:
    # Pronta: mostra 2 livelli
    - {type: when, params: [2, 0, 0, 0], entity: input_boolean.pasta_ready}
    - {type: solid, color: [255, 80, 0]}
    # Lampeggia
    - {type: wave, params: [1, 60, 0.1, 1]}
  rules:
    buzzer: {sound: alarm, entity: input_boolean.pasta_ready}
    activate: {entity: binary_sensor.pasta_in_progress, until_back: true}
```

Accendi `input_boolean.pasta_timer`: il profilo compare da solo, e quello precedente torna dopo il segnale. Per un altro formato cambia i secondi, il numero di tacche e i minuti dell'automazione. Per avere l'ultimo minuto in rosso, metti il primo limite appena sopra 100 diviso i minuti.

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
input_boolean:
  pasta_timer:
    name: Pasta timer
  pasta_ready:
    name: Pasta ready

template:
  - binary_sensor:
      # Acceso dall'avvio del timer alla fine del segnale
      - name: Pasta in progress
        state: >
          {{ is_state('input_boolean.pasta_timer', 'on')
             or is_state('input_boolean.pasta_ready', 'on') }}

automation:
  - alias: Pasta - ready
    id: pasta_ready
    triggers:
      - trigger: state
        entity_id: input_boolean.pasta_timer
        to: "on"
        for:
          minutes: 9
    actions:
      # Prima il segnale, poi il timer: il profilo non deve sparire nel mezzo
      - action: input_boolean.turn_on
        target:
          entity_id: input_boolean.pasta_ready
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pasta_timer
      - delay:
          minutes: 1
      - action: input_boolean.turn_off
        target:
          entity_id: input_boolean.pasta_ready
```

</details>

### Vento

![Vento](images/profile-wind.svg)

Una bussola con un indicatore sulla provenienza del vento. L'altro anello mostra la velocità da 0 a 100 km/h, un punto bianco per le raffiche, e lampeggia quando superano 60.

```yaml
action: script.the_circle_load_profile
data:
  profile: 6
  name: Wind
  inner:
    # Punti cardinali
    - {type: ticks, params: [8, 2, 0, 2], colors: [[60, 60, 80], [150, 150, 190]]}
    # Nord
    - {type: dot, params: [0, 2], color: [255, 0, 0]}
    # Da dove viene
    - {type: dot, params: [0, 9], color: [0, 220, 255], entity: sensor.wind_bearing, range: [0, 360]}
  outer:
    # Velocità, km/h
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.wind_speed, range: [0, 100], limits: [30, 60]}
    # Raffiche
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.wind_gust_speed, range: [0, 100]}
    # Raffiche sopra 60 km/h
    - {type: when, params: [1, 2, 60, 0], entity: sensor.wind_gust_speed}
    # Lampeggia
    - {type: wave, params: [1, 60, 0.3, 1]}
```

Per mostrare invece dove va il vento, aggiungi Ruota di 180° dopo l'indicatore e disegna tacche e nord dopo di esso.

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
template:
  - sensor:
      # Metti la tua entità meteo al posto di weather.home
      - name: Wind bearing
        unit_of_measurement: "°"
        state: "{{ state_attr('weather.home', 'wind_bearing') }}"
        availability: "{{ state_attr('weather.home', 'wind_bearing') is number }}"
      - name: Wind speed
        unit_of_measurement: km/h
        state: "{{ state_attr('weather.home', 'wind_speed') }}"
        availability: "{{ state_attr('weather.home', 'wind_speed') is number }}"
      - name: Wind gust speed
        unit_of_measurement: km/h
        state: "{{ state_attr('weather.home', 'wind_gust_speed') }}"
        availability: "{{ state_attr('weather.home', 'wind_gust_speed') is number }}"
```

</details>

### Temperatura in casa e fuori

![Temperatura in casa e fuori](images/profile-temperature.svg)

Due termometri con la stessa scala, da -10 a 40 °C, per confrontarli a colpo d'occhio. Un punto verde segna l'obiettivo del termostato, e l'anello esterno scintilla sotto zero.

```yaml
action: script.the_circle_load_profile
data:
  profile: 7
  name: Temperatures
  inner:
    # Tutta la scala
    - {type: gradient, params: [0, 360], colors: [[0, 60, 255], [255, 30, 0]]}
    # Fino alla temperatura in casa
    - {type: mask, params: [0, 360, 0], entity: sensor.living_room_temperature, range: [-10, 40]}
    # Ogni 10 °C
    - {type: ticks, params: [5, 0, 0, 0], color: [255, 255, 255]}
    # Obiettivo
    - {type: dot, params: [0, 2], color: [0, 255, 0], entity: sensor.thermostat_target, range: [-10, 40]}
  outer:
    - {type: gradient, params: [0, 360], colors: [[0, 60, 255], [255, 30, 0]]}
    # Fino alla temperatura esterna
    - {type: mask, params: [0, 360, 0], entity: sensor.outside_temperature, range: [-10, 40]}
    - {type: ticks, params: [5, 0, 0, 0], color: [255, 255, 255]}
    # Sotto 0 °C
    - {type: when, params: [1, 3, 0, 0], entity: sensor.outside_temperature}
    - {type: sparkle, params: [0.12, 4], color: [190, 220, 255]}
```

Maschera agisce solo sui livelli sotto, quindi le tacche e il punto, disegnati dopo, sono sempre completi.

### Allarme intrusione delle telecamere

![Allarme intrusione delle telecamere](images/profile-camera.svg)

Di solito è un orologio tenue. Se una telecamera vede una persona con l'allarme inserito, due metà rossa e blu girano per 30 secondi e il cicalino suona. L'altro anello dice da che lato della casa.

```yaml
action: script.the_circle_load_profile
data:
  profile: 8
  name: Cameras
  inner:
    # Quadrante
    - {type: ticks, params: [12, 3, 0, 1], colors: [[60, 60, 80], [150, 150, 190]]}
    # Ore
    - {type: dot, params: [0, 3], color: [255, 80, 0], entity: sensor.the_circle_clock_hour_angle, range: [0, 360]}
    # Minuti
    - {type: dot, params: [0, 1], color: [255, 255, 255], entity: sensor.the_circle_clock_min_angle, range: [0, 360]}
    # Allarme: mostra 3 livelli per 30 secondi
    - {type: when, params: [3, 0, 0, 30], entity: binary_sensor.intrusion}
    - {type: arc, params: [0, 180], color: [255, 0, 0]}
    - {type: arc, params: [180, 360], color: [0, 40, 255]}
    # Fa girare le due metà
    - {type: rotate, params: [0, 30]}
  outer:
    # Telecamera dell'ingresso, 30 secondi
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.front_door_person}
    - {type: arc, params: [315, 45], color: [255, 0, 0]}
    # Telecamera del vialetto, 30 secondi
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.driveway_person}
    - {type: arc, params: [45, 135], color: [255, 0, 0]}
    # Telecamera del giardino, 30 secondi
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.garden_person}
    - {type: arc, params: [135, 225], color: [255, 0, 0]}
    # Telecamera del garage, 30 secondi
    - {type: when, params: [1, 0, 0, 30], entity: binary_sensor.garage_person}
    - {type: arc, params: [225, 315], color: [255, 0, 0]}
    # Lampeggia
    - {type: wave, params: [1, 60, 0.2, 1]}
  rules:
    buzzer: {sound: alarm, entity: binary_sensor.intrusion}
    activate: {entity: binary_sensor.intrusion, seconds: 30}
```

Se è in mostra un altro profilo, questo prende il suo posto per i 30 secondi. Disponi i quattro archi come le telecamere intorno alla casa. Segnalano una persona anche ad allarme spento. Gli anelli sono un segnale visivo, non un impianto di sicurezza.

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
template:
  - binary_sensor:
      - name: Intrusion
        device_class: safety
        state: >
          {{ states('alarm_control_panel.home') in ['armed_away', 'armed_night', 'triggered']
             and (is_state('binary_sensor.front_door_person', 'on')
                  or is_state('binary_sensor.driveway_person', 'on')
                  or is_state('binary_sensor.garden_person', 'on')
                  or is_state('binary_sensor.garage_person', 'on')) }}
```

</details>

### Qualità dell'aria

![Qualità dell'aria](images/profile-air.svg)

La CO₂ da 400 a 2000 ppm su un anello, che respira quando è ora di aprire la finestra. L'umidità come indicatore sull'altro, sopra una zona verde di comfort dal 40 al 60 %.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Air
  inner:
    # CO₂, ppm
    - {type: trail, params: [0, 0, 0], color: [0, 255, 0], entity: sensor.living_room_co2, range: [400, 2000], limits: [800, 1200]}
    # Sopra 1200 ppm
    - {type: when, params: [1, 2, 1200, 0], entity: sensor.living_room_co2}
    # Respira
    - {type: wave, params: [0, 20, 0.25, 1]}
  outer:
    # Zona di comfort, 40–60 %
    - {type: arc, params: [144, 216], color: [0, 70, 25]}
    # Umidità
    - {type: dot, params: [0, 3], color: [0, 150, 255], entity: sensor.living_room_humidity, range: [0, 100]}
```

### Forno e lavatrice

![Forno e lavatrice](images/profile-appliances.svg)

Un anello per ogni elettrodomestico. Quando uno finisce, il suo anello respira in verde per un minuto; il forno suona anche.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Appliances
  inner:
    # Forno
    - {type: trail, params: [0, 0, 1], colors: [[255, 200, 0], [255, 30, 0]], entity: sensor.oven_progress, range: [0, 100]}
    # Finito, 60 secondi
    - {type: when, params: [1, 0, 0, 60], entity: binary_sensor.oven_finished}
    - {type: pulse, params: [20, 0.2, 1], color: [0, 255, 0]}
  outer:
    # Lavatrice
    - {type: trail, params: [0, 0, 0], color: [0, 110, 255], entity: sensor.washing_machine_progress, range: [0, 100]}
    # Finita, 60 secondi
    - {type: when, params: [1, 0, 0, 60], entity: binary_sensor.washing_machine_finished}
    - {type: pulse, params: [20, 0.2, 1], color: [0, 255, 0]}
  rules:
    buzzer: {sound: success, entity: binary_sensor.oven_finished}
```

### Campanello

![Campanello](images/profile-doorbell.svg)

Quando suonano, due archi blu girano e il cicalino suona. Dopo 30 secondi torna il profilo precedente.

```yaml
action: script.the_circle_load_profile
data:
  profile: 9
  name: Doorbell
  inner:
    # Un arco…
    - {type: arc, params: [0, 60], color: [0, 120, 255]}
    # …e la sua copia di fronte
    - {type: repeat, params: [2, 0]}
    # Li fa girare
    - {type: rotate, params: [0, 20]}
  outer:
    - {type: pulse, params: [60, 0.1, 1], color: [255, 255, 255]}
  rules:
    buzzer: {sound: chime, entity: binary_sensor.doorbell_ringing}
    activate: {entity: binary_sensor.doorbell_ringing, seconds: 30}
```

La regola richiede un sensore binario. Se il tuo campanello è un'entità evento, questo si accende per cinque secondi a ogni suonata. Gli anelli mostrano comunque il profilo per 30 secondi.

<details>
<summary>Aiutanti, sensori e automazioni per Home Assistant</summary>

```yaml
template:
  - triggers:
      - trigger: state
        entity_id: event.doorbell
        not_from:
          - unavailable
          - unknown
        not_to:
          - unavailable
          - unknown
    binary_sensor:
      - name: Doorbell ringing
        state: "{{ true }}"
        auto_off:
          seconds: 5
```

</details>

### Mostrare un profilo solo quando serve

La regola [Attiva profilo](#attiva-profilo) lo fa senza automazioni, come nel timer della pasta, nelle telecamere e nel campanello. Carica questi profili con `show: false` per lasciare sugli anelli quello attuale.

Per una condizione che non è un sensore binario, crea un [sensore binario template](https://www.home-assistant.io/integrations/template/). Questo è acceso la sera:

```yaml
template:
  - binary_sensor:
      - name: Evening
        state: "{{ now().hour >= 20 }}"
```

## Azioni

Iniziano tutte con `esphome.<dispositivo>_`, come `esphome.the_circle_set_profile`.

| Azione | Cosa fa | Campi |
|---|---|---|
| `configure_layer` | Crea un livello | `profile, strip, layer, type, color_r/g/b, param0-3, entity_id, value_min, value_max, intensity` |
| `set_layer_color` | Imposta un colore, 0–3 | `profile, strip, layer, color_index, r, g, b` |
| `set_threshold` | Imposta il colore in base al valore | `profile, strip, layer, enabled, threshold1, threshold2, r0-2, g0-2, b0-2` |
| `bind_entity` | Collega un livello a un'altra entità | `profile, strip, layer, entity_id, value_min, value_max` |
| `clear_layer` | Toglie un livello | `profile, strip, layer` |
| `configure_control_layer` | Crea una regola | `profile, slot, type, param0, entity_id` |
| `configure_activate_rule` | Crea una regola di attivazione | `profile, trigger, seconds, entity_id` |
| `clear_control_layer` | Toglie una regola | `profile, slot` |
| `set_profile` | Mostra un profilo | `profile_index` |
| `next_profile` | Profilo successivo, poi di nuovo dal primo | — |
| `prev_profile` | Profilo precedente | — |
| `rename_profile` | Rinomina, massimo 15 caratteri | `profile, name` |
| `save_profiles` | Salva tutti i profili in flash, regole comprese | — |
| `get_profiles` | Restituisce l'elenco dei profili (azione YAML) | — |
| `get_profile` | Restituisce un profilo completo (azione YAML) | `profile` |
| `get_profile_config` | Pubblica un profilo sul sensore testuale | `profile` |
| `refresh_profiles_list` | Pubblica una nuova revisione sul sensore testuale | — |

## Tasti touch e pagina web

Right e OK mostrano il profilo successivo, Left ed Esc il precedente, dal primo all'ultimo e poi da capo.

Anche la pagina web della scheda può modificare i livelli: scegli profilo, strip e livello, poi la primitiva, i parametri, il colore e l'entità. Non mostra i valori già salvati, quindi la card è più comoda.

### Due tasti insieme

Premendo due tasti qualsiasi entro un quarto di secondo gli anelli si spengono e si **bloccano**, con una scala discendente. Premendo di nuovo due tasti torna l'ultimo profilo scelto, con una scala ascendente. Se gli anelli erano soltanto spenti, due tasti li accendono.

Mentre The Circle è bloccata:

- Gli anelli restano spenti. Se un'automazione o una persona li accende da Home Assistant, si rispengono subito. Le automazioni basate su presenza o radar non vanno modificate.
- Le regole Attiva profilo non fanno nulla, e ciò che si sono perse non viene recuperato dopo. Le regole del cicalino e i suoni di rete tacciono.
- Un tasto da solo non fa nulla.
- Il blocco resta dopo un riavvio e dopo un'interruzione di corrente.

L'interruttore `Block` mette e toglie il blocco da Home Assistant, senza suoni. Toglierlo da lì non accende gli anelli. Per evitare che un'automazione ci provi, usa l'interruttore come condizione:

```yaml
conditions:
  - condition: state
    entity_id: switch.the_circle_block
    state: "off"
```

### Suoni della scheda

| Suono | Quando |
| --- | --- |
| Bip | Un tasto premuto, un quarto di secondo dopo |
| Scala discendente, scala ascendente | Due tasti: anelli spenti, anelli accesi |
| Melodia di avvio | Arriva la corrente; non dopo un aggiornamento o un riavvio automatico |
| Rete connessa | Il WiFi si collega dopo un avvio, o torna dopo una perdita segnalata |
| Rete persa | Il WiFi manca da 10 secondi, una volta sola |

L'interruttore `System Sounds` silenzia gli ultimi tre. Le melodie sono in `the-circle.yaml` in formato RTTTL e si possono cambiare lì. In una configurazione tua, chiama `pad_pressed` da ogni tasto e assegna i suoni al componente:

```yaml
the_circle:
  # ...le opzioni mostrate in Installazione
  on_pad:        # un tasto da solo
    - script.execute: touch_beep
  on_pads_off:   # due tasti, anelli spenti
    - rtttl.play: "off:d=16,o=5,b=240:c6,b,a,g,f,e,d,c"
  on_pads_on:    # due tasti, anelli accesi
    - rtttl.play: "on:d=16,o=5,b=240:c,d,e,f,g,a,b,c6"

binary_sensor:
  - platform: esp32_touch
    name: "Touch Right"
    pin: GPIO15
    threshold: 330
    on_press:
      # Un numero diverso per ogni tasto, poi +1 (successivo) o -1 (profilo precedente)
      - lambda: id(circle).pad_pressed(2, 1);
```

## Package di Home Assistant

`ha_package_the_circle.yaml` contiene:

- i sensori template per gli angoli dell'orologio: `sensor.the_circle_clock_hour_angle`, `sensor.the_circle_clock_min_angle` e `sensor.the_circle_clock_sec_angle`. Home Assistant li aggiorna una volta al minuto;
- lo script `the_circle_load_profile` descritto [sopra](#da-home-assistant);
- sei script più vecchi con profili pronti, e `the_circle_setup_all_presets`, che li esegue tutti e salva. Le loro entità sono esempi da sostituire.

## Esportazione JSON

Home Assistant rifiuta gli stati oltre 255 caratteri, quindi il JSON arriva come **risposta di un'azione** ([`api.respond`](https://esphome.io/components/api/)). Aggiungi le due azioni al tuo YAML (vedi `the-circle.yaml`):

```yaml
api:
  custom_services: true
  homeassistant_states: true
  actions:
    - action: get_profiles
      supports_response: only
      then:
        - api.respond:
            data: !lambda |-
              root["data"] = id(circle).export_profiles_list();
    - action: get_profile
      supports_response: only
      variables:
        profile: int
      then:
        - api.respond:
            data: !lambda |-
              root["data"] = id(circle).export_profile(profile);
```

- `esphome.the_circle_get_profiles` → `{"active":0,"count":10,"layers":10,"types":26,"leds":[263,133,0],"profiles":[{"i":0,"n":"Clock"},...]}`
- `esphome.the_circle_get_profile` → `{"p":0,"n":"Clock","s":[{"i":0,"l":[{"i":0,"t":1,...}]}],"cl":[...]}` (`cl` = regole)

Una strip non montata indica 0 LED. `types` è il tipo di primitiva più alto di questo firmware (dalla v3.1).

Dalla v3.1 un profilo omette ciò che ha il valore predefinito, quindi il testo è circa il 40% più corto: strip senza livelli, colori neri dopo il primo, `int` 255, `vn` 0, `vx` 100, `hv` 0, soglie spente (`th`) e parametri 4–7 a zero. Lo leggono le card dalla 2.0 in poi. I dati salvati in flash non cambiano.

Il sensore testuale `profiles_list` contiene solo `{"active":1,"rev":12}`: cambia a ogni modifica o cambio di profilo, così una card sa quando rileggere. `profile_config` contiene il profilo intero se ci sta, altrimenti `{"p":1,"rev":12}`.

## Salvataggio dei profili

Le modifiche si perdono a un riavvio finché non le salvi, con la card, con `save: true` o con l'azione `save_profiles`.

`save_profiles` scrive i profili in flash in sottofondo, un livello per fotogramma, quindi gli anelli continuano a muoversi.

- Vengono scritti solo i livelli cambiati.
- I profili salvati con la 2.x si caricano identici.
- Il log dice quanti blocchi sono stati scritti. Se uno non si salva, un errore indica profilo, strip e livello.
- Un riavvio normale o un aggiornamento attende la fine del salvataggio. Se manca la corrente a metà, i livelli non ancora scritti restano alla versione precedente.

Per tenere d'occhio la scheda, `the-circle.yaml` aggiunge due sensori con il [componente debug](https://esphome.io/components/debug/): memoria libera (`Free Memory`) e durata del ciclo (`Loop Time`).

### Aggiornare da una 3.x precedente

Ricompila con la 3.4; i profili non cambiano. Per i tipi 18–21 serve la card 2.1, per i tipi 22–25 la card 2.2, per la regola di attivazione (26) la card 2.3, e la 2.4 per scegliere che cosa la fa partire. Se torni a una versione precedente, i livelli con tipi che non conosce non vengono caricati.

### Aggiornare dalla 2.x

Imposta `layers_per_strip: 10` e ricompila. Per mostrare i nuovi livelli serve la card 2.0.

## File

| Percorso | Contenuto |
|---|---|
| `the-circle.yaml` | Configurazione ESPHome completa |
| `the-circle-minimal-test.yaml` | Prova dei soli LED, senza il componente |
| `ha_package_the_circle.yaml` | Sensori dell'orologio e script per Home Assistant |
| `components/the_circle/` | Il componente |
| `docs/SPEC.md` | Specifica (in inglese) |
| `images/` | Immagini, create dal repository della card |
| `tests/` | Prove che girano su PC |
| `translations/` | Nomi delle entità in cinque lingue |

## Risoluzione problemi

| Cosa vedi | Cosa fare |
|---|---|
| Un livello resta all'inizio del suo intervallo | Ricarica l'integrazione ESPHome del dispositivo, se l'entità è nuova. Poi controlla il `range` |
| Gli anelli restano spenti | Una regola può nascondere il profilo. Controlla anche che le luci degli anelli siano accese: dopo un riavvio sono spente |
| Un livello non si vede | Può coprirlo un livello successivo dello stesso anello |
| Quando controlla i livelli sbagliati | Conta anche le posizioni vuote |
| Il profilo è sparito dopo un riavvio | Non era stato salvato |
| Il profilo cambia da solo | È partita la regola di attivazione di un altro profilo. Il log dice quale |

### Tasti touch che scattano da soli

Su ESP32 classico un tasto risulta *toccato* quando il valore grezzo scende **sotto** la soglia. Se il valore a riposo è vicino alla soglia, il rumore lo fa scattare da solo o lo tiene acceso. Imposta `esp32_touch: setup_mode: true`, reinstalla e leggi nel log VERBOSE i valori a riposo e al tocco. Scegli una soglia tra i due, poi torna a `setup_mode: false`. Per i tasti meno sensibili aggiungi il filtro `delayed_on_off`:

```yaml
  - platform: esp32_touch
    name: "Touch Right"
    pin: GPIO2
    threshold: 235          # un tocco vero scende molto più in basso
    filters:
      - delayed_on_off: 20ms # un solo filtro, non delayed_on più delayed_off
```

Se il tasto scatta ancora dopo la calibrazione, la differenza tra riposo e tocco è troppo piccola: è un problema dell'hardware (dimensione del tasto, lunghezza della pista, massa), che nessuna soglia risolve.

### Errore di link: `undefined reference to get_execute_arg_value<int>`

Risolto dalla v1.4. Se scrivi i tuoi handler `register_service()`, usa `int32_t`, mai `int`, per i numeri interi: ESPHome definisce questa funzione solo per `int32_t`, `float` e `std::string` ([issue #14470](https://github.com/esphome/esphome/issues/14470)).

## Licenza

MIT
