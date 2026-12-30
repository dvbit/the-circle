# The Circle – Componente ESPHome per Anelli LED Componibili

[English](README.md) · [Specifica (in inglese)](docs/SPEC.md) · [Card Lovelace](https://github.com/dvbit/the-circle-card)

<p align="center"><img src="images/the-circle.svg" width="260" alt="Due anelli LED con un arcobaleno, una cometa e una lancetta"></p>

## Panoramica

The Circle è un componente esterno ESPHome che trasforma 3 strip LED circolari concentriche in un sistema componibile di notifiche e orologio. Gli effetti visivi sono costruiti da 17 **primitive** riusabili, composte in **profili** con fino a 10 layer per strip, e collegabili dinamicamente a entità Home Assistant a runtime — senza ricompilare.

## Installazione

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/dvbit/the-circle
    components: [the_circle]
```

## Primitive Disponibili

| # | Tipo | Descrizione | Parametri |
|---|------|-------------|-----------|
| 1 | dot | Punto/cluster ad un angolo | angolo, spread |
| 2 | arc | Arco da inizio a fine | inizio, fine |
| 3 | trail | Barra di progresso 0°→angolo | angolo finale |
| 4 | solid | Strip intera di un colore | — |
| 5 | gradient | Sfumatura tra 2 colori | inizio, fine, 2 colori |
| 6 | segment | 4 segmenti proporzionali | 4 valori, 4 colori |
| 7 | pulse | Effetto respiro | velocità, min/max luminosità |
| 8 | spin | Punto rotante | spread, RPM, direzione |
| 9 | rainbow | Arcobaleno rotante | RPM |
| 10 | strobe | Lampeggio | frequenza, duty cycle |
| 11 | sparkle | LED casuali | densità, velocità |
| 12 | comet | Punto con coda sfumata | RPM, lunghezza coda, direzione |
| 13 | threshold | Colore per soglie di valore | modalità, spread |

### Animazioni

| | | | |
|:-:|:-:|:-:|:-:|
| <img src="images/dot.svg" width="120" alt="Punto"><br>**Punto**<br>Un punto a un angolo, fisso o dato da un'entità. Ideale per le lancette. | <img src="images/arc.svg" width="120" alt="Arco"><br>**Arco**<br>Un arco acceso tra due angoli. Un'entità può dare la lunghezza. | <img src="images/trail.svg" width="120" alt="Scia"><br>**Scia**<br>Una barra di avanzamento sull'anello, in tinta unita o sfumata. | <img src="images/solid.svg" width="120" alt="Tinta unita"><br>**Tinta unita**<br>Tutto l'anello di un colore. Ideale come sfondo. |
| <img src="images/gradient.svg" width="120" alt="Sfumatura"><br>**Sfumatura**<br>Una sfumatura da un colore all'altro lungo un arco. | <img src="images/segment.svg" width="120" alt="Segmenti"><br>**Segmenti**<br>Fino a quattro parti proporzionali ai valori. | <img src="images/pulse.svg" width="120" alt="Respiro"><br>**Respiro**<br>Tutto l'anello si accende e si spegne piano. | <img src="images/spin.svg" width="120" alt="Rotazione"><br>**Rotazione**<br>Un punto che gira di continuo. |
| <img src="images/rainbow.svg" width="120" alt="Arcobaleno"><br>**Arcobaleno**<br>Tutti i colori che girano sull'anello. | <img src="images/strobe.svg" width="120" alt="Lampeggio"><br>**Lampeggio**<br>Tutto l'anello lampeggia. Ideale per gli allarmi. | <img src="images/sparkle.svg" width="120" alt="Scintille"><br>**Scintille**<br>Punti casuali che si accendono e si spengono. | <img src="images/comet.svg" width="120" alt="Cometa"><br>**Cometa**<br>Un punto che gira con una coda che sfuma. |
| <img src="images/threshold.svg" width="120" alt="Soglie"><br>**Soglie**<br>Il colore dipende dal valore di un'entità: basso, medio o alto. | <img src="images/buzzer.svg" width="120" alt="Cicalino"><br>**Cicalino**<br>Suona quando un'entità si accende. | <img src="images/lux_gate.svg" width="120" alt="Regola luce"><br>**Regola luce**<br>Mostra il profilo solo se la stanza è abbastanza buia. | <img src="images/mmwave_gate.svg" width="120" alt="Regola radar"><br>**Regola radar**<br>Mostra il profilo solo se c'è qualcuno vicino. |
| <img src="images/ha_presence_gate.svg" width="120" alt="Regola presenza"><br>**Regola presenza**<br>Mostra il profilo solo se un'entità di Home Assistant segnala una presenza. | <img src="images/when.svg" width="120" alt="Quando"><br>**Quando**<br>Mostra i livelli successivi solo se una condizione è vera, o per alcuni secondi. Ideale per un campanello sopra l'orologio. | <img src="images/mask.svg" width="120" alt="Maschera"><br>**Maschera**<br>Lascia un arco dei livelli sotto e spegne il resto. Un'entità può dare la lunghezza. | <img src="images/rotate.svg" width="120" alt="Ruota"><br>**Ruota**<br>Ruota tutti i livelli sotto, di un angolo fisso o di continuo. |
| <img src="images/ticks.svg" width="120" alt="Tacche"><br>**Tacche**<br>Tacche a distanza uguale, come un quadrante. Se il secondo colore è nero, le tacche grandi usano il primo. | <img src="images/repeat.svg" width="120" alt="Ripeti"><br>**Ripeti**<br>Ripete i livelli sotto lungo l'anello. Una cometa diventa tre. | <img src="images/wave.svg" width="120" alt="Onda"><br>**Onda**<br>Fa respirare o lampeggiare tutti i livelli sotto, o ne lega la luminosità a un'entità. | <img src="images/countdown.svg" width="120" alt="Conto alla rovescia"><br>**Conto alla rovescia**<br>Un anello che si svuota in un tempo dato. L'entità lo avvia quando si accende e lo annulla quando si spegne. |
| <img src="images/series.svg" width="120" alt="Serie"><br>**Serie**<br>Settori colorati da un elenco di numeri in un'entità, come i prezzi dell'energia della giornata. |  |  |  |

## Primitive di composizione (18–25)

I tipi 18–21 dalla v3.1, 22–25 dalla v3.2. Si mettono nei layer visivi. When agisce sui layer successivi della stessa strip; Mask, Rotate, Repeat e Wave su ciò che i layer sotto hanno disegnato, senza cambiare quelli sopra. Ticks, Countdown e Series disegnano qualcosa di proprio.

| # | Tipo | `param0` | `param1` | `param2` | `param3` | Entità |
|---|------|----------|----------|----------|----------|--------|
| 18 | when | layer successivi controllati, 1–9, contando i vuoti | condizione: 0 acceso, 1 spento, 2 sopra, 3 sotto, 4 ogni cambiamento | soglia per sopra e sotto | secondi, 0 = finché è vera | obbligatoria |
| 19 | mask | angolo iniziale 0–360 | angolo finale 0–360 | 0 tiene l'arco, 1 lo spegne | — | facoltativa: lunghezza dell'arco |
| 20 | rotate | angolo fisso da -360 a 360 | giri al minuto da -60 a 60, negativo = antiorario | — | — | facoltativa: aggiunge da 0 a 360° |
| 21 | ticks | tacche 1–60 | una tacca grande ogni 0–60, 0 = nessuna | LED in più per lato, tacche normali 0–10 | LED in più per lato, tacche grandi 0–10 | — |
| 22 | repeat | copie 2–12 | 0 tutto il disegno, 1 primo spicchio, 2 primo spicchio a specchio | — | — | — |
| 23 | wave | 0 respira, 1 lampeggia, 2 segue l'entità | cicli al minuto 1–300 | luminosità minima 0–1 | luminosità massima 0–1 | obbligatoria per il modo 2 |
| 24 | countdown | secondi 1–86400 | angolo iniziale 0–360 | il buio cresce in senso 0 orario, 1 antiorario | — | obbligatoria: acceso avvia, spento annulla |
| 25 | series | settori: 0 = quanti i valori, oppure 2–48 | angolo iniziale 0–360 | — | — | obbligatoria: numeri separati da virgole |

- I parametri fuori dai limiti sono portati al valore valido più vicino, con un avviso nel log.
- Un'entità `unavailable` o `unknown` non fa mai scattare nulla e non disegna nulla.
- When a tempo: i layer restano visibili per tutto il tempo anche se l'entità torna indietro, e un nuovo evento fa ripartire il tempo. "Ogni cambiamento" serve per i campanelli e dura 10 secondi se non indichi un tempo. Il primo valore dopo un riavvio non fa mai partire un avviso a tempo.
- Ticks: il colore 0 è delle tacche normali, il colore 1 di quelle grandi. Se il colore 1 è nero, si usa il colore 0.
- Repeat: nel modo 0, dove le copie si incontrano vince l'originale. Gli spicchi partono da ore 12.
- Countdown: il tempo lo misura la scheda e continua se cambi profilo o se l'entità diventa non disponibile; un riavvio lo annulla. Con `set_threshold` il colore segue la percentuale rimasta. Con un timer di Home Assistant lo stato `active` vale acceso e ogni altro spento, ma la durata resta `param0`.
- Series: limiti e colori si danno con `set_threshold`. Un valore mancante o illeggibile lascia il settore come disegnato sotto. Home Assistant limita uno stato a 255 caratteri: con 24 prezzi usa al massimo 3 decimali.
- Home Assistant invia lo stato di un'entità **mai usata prima** solo alla connessione successiva. Se un layer non reagisce a una nuova entità, ricarica una volta l'integrazione ESPHome del dispositivo.

### Campanello sopra l'orologio

```yaml
# Il layer 4 mostra il layer 5 per 10 secondi a ogni suonata
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 4
    type: 18
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 1          # un layer
    param1: 4          # ogni cambiamento
    param2: 0          # non usato
    param3: 10         # secondi
    entity_id: event.campanello
    value_min: 0
    value_max: 100
    intensity: 255
# Layer 5: lampeggio rosso, sopra l'orologio dei layer 0-3
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 5
    type: 10
    color_r: 255
    color_g: 0
    color_b: 0
    param0: 3          # lampeggi al secondo
    param1: 0.5        # metà acceso
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

### Avanzamento del forno arcobaleno

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 0
    type: 9
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 5          # giri al minuto
    param1: 0
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 1
    type: 19
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 0          # da ore 12
    param1: 360        # non usato con un’entità
    param2: 0          # tiene l’arco
    param3: 0
    entity_id: sensor.forno_program_progress
    value_min: 0
    value_max: 100
    intensity: 255
```

### Orologio a ombre

I punti di ore e minuti sono ruotati di 180°: la luce sta dalla parte opposta della lancetta e un oggetto al centro proietta l'ombra sull'ora giusta.

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 0
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # dall'entità
    param1: 5          # LED per lato
    param2: 0
    param3: 0
    entity_id: sensor.the_circle_clock_hour_angle
    value_min: 0
    value_max: 360
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 1
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # dall'entità
    param1: 3          # LED per lato
    param2: 0
    param3: 0
    entity_id: sensor.the_circle_clock_minute_angle
    value_min: 0
    value_max: 360
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 6
    strip: 0
    layer: 2
    type: 20
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 180        # gradi
    param1: 0          # fermo
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

### Quadrante

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 0
    layer: 0
    type: 21
    color_r: 60
    color_g: 60
    color_b: 80
    param0: 12         # tacche
    param1: 3          # una grande ogni 3
    param2: 0          # dimensione normale
    param3: 1          # dimensione grande
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

### Tre comete che si inseguono

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 8
    strip: 0
    layer: 0
    type: 12
    color_r: 0
    color_g: 255
    color_b: 200
    param0: 10         # giri al minuto
    param1: 20         # coda in LED
    param2: 0          # orario
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 8
    strip: 0
    layer: 1
    type: 22
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 3          # copie
    param1: 0          # tutto il disegno
    param2: 0
    param3: 0
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
```

### Timer da cucina di 10 minuti

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 5
    strip: 0
    layer: 0
    type: 21
    color_r: 60
    color_g: 60
    color_b: 80
    param0: 12         # tacche
    param1: 3          # una grande ogni 3
    param2: 0          # dimensione normale
    param3: 1          # dimensione grande
    entity_id: ""
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_configure_layer
  data:
    profile: 5
    strip: 0
    layer: 1
    type: 24
    color_r: 0
    color_g: 90
    color_b: 255
    param0: 600        # 10 minuti
    param1: 0          # da ore 12
    param2: 0          # orario
    param3: 0
    entity_id: input_boolean.timer_cucina
    value_min: 0
    value_max: 100
    intensity: 255
```

### Prezzi dell'energia della giornata

```yaml
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 1
    layer: 0
    type: 25
    color_r: 0
    color_g: 0
    color_b: 0
    param0: 24         # 24 ore
    param1: 0          # da ore 12
    param2: 0
    param3: 0
    entity_id: sensor.prezzi_energia_oggi
    value_min: 0
    value_max: 100
    intensity: 255
- action: esphome.the_circle_set_threshold
  data:
    profile: 1
    strip: 1
    layer: 0
    enabled: 1
    threshold1: 0.15     # verde sotto
    threshold2: 0.25     # giallo sotto, rosso sopra
    r0: 0
    g0: 255
    b0: 0
    r1: 255
    g1: 255
    b1: 0
    r2: 255
    g2: 0
    b2: 0
- action: esphome.the_circle_configure_layer
  data:
    profile: 1
    strip: 1
    layer: 1
    type: 1
    color_r: 255
    color_g: 255
    color_b: 255
    param0: 0          # dall'entità
    param1: 1          # LED per lato
    param2: 0
    param3: 0
    entity_id: sensor.ora_del_giorno
    value_min: 0
    value_max: 24
    intensity: 255
```

L'elenco può venire da un sensore template. Questo suppone che il tuo sensore dei prezzi abbia i 24 valori in un attributo chiamato `prices`:

```yaml
template:
  - sensor:
      - name: Prezzi energia oggi
        state: >
          {{ state_attr('sensor.miei_prezzi', 'prices') | map('round', 3) | join(',') }}
        availability: >
          {{ state_attr('sensor.miei_prezzi', 'prices') is not none }}
      - name: Ora del giorno
        state: "{{ now().hour + now().minute / 60 }}"
```

## Esempi d'Uso

### Orologio con 3 lancette

```yaml
# Punto ore (rosso, spread=3) su Inner Aura
- action: esphome.the_circle_configure_layer
  data:
    profile: 0
    strip: 0
    layer: 0
    type: 1           # dot
    color_r: 255
    color_g: 0
    color_b: 0
    param1: 3          # spread
    entity_id: "sensor.the_circle_clock_hour_angle"
    value_min: 0
    value_max: 360
    intensity: 255
```

### Progresso Forno con Soglie Colore

```yaml
# Trail con threshold verde→giallo→rosso
- action: esphome.the_circle_configure_layer
  data:
    profile: 4
    strip: 0
    layer: 0
    type: 3            # trail
    color_r: 0
    color_g: 255
    color_b: 0
    entity_id: "sensor.forno_program_progress"
    value_min: 0
    value_max: 100
    intensity: 255

- action: esphome.the_circle_set_threshold
  data:
    profile: 4
    strip: 0
    layer: 0
    enabled: 1
    threshold1: 33
    threshold2: 66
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

### Rinominare un Profilo

```yaml
service: esphome.the_circle_rename_profile
data:
  profile: 0
  name: "Orologio"
```

## Flusso di Editing via Web UI

1. Seleziona **Modifica Profilo** → quale profilo editare
2. Seleziona **Modifica Strip** → Inner Aura / Outer Aura / Inner Glow
3. Seleziona **Modifica Livello** → quale layer (1–10)
4. Seleziona **Tipo Primitiva** → crea la primitiva
5. Imposta **Param 0–3** → angolo, spread, velocità, ecc.
6. Imposta **Colore R/G/B** e **Slot Colore** (0–3)
7. Imposta **Intensità** (0–255)
8. Inserisci **ID Entità** → collega a entità HA
9. Seleziona **Profilo Attivo** → switcha il profilo in rendering
10. Chiama `save_profiles` per persistere su flash

## Servizi HA

| Servizio | Descrizione |
|----------|-------------|
| `set_profile` | Seleziona profilo attivo |
| `configure_layer` | Configura una primitiva |
| `set_layer_color` | Imposta colore slot 0–3 |
| `set_threshold` | Configura modificatore soglia |
| `bind_entity` | Collega entità HA a un layer |
| `clear_layer` | Rimuovi un layer |
| `rename_profile` | Rinomina un profilo |
| `save_profiles` | Salva su flash tutti i profili, control layer compresi (dalla v2.2) |
| `get_profiles` | Restituisce l'elenco dei profili (azione YAML) |
| `get_profile` | Restituisce un profilo completo (azione YAML) |

## Esportazione JSON (v2.1)

Home Assistant rifiuta gli stati oltre 255 caratteri: il JSON arriva quindi come
**risposta di un'azione** ([`api.respond`](https://esphome.io/components/api/)).
Le due azioni `get_profiles` e `get_profile` vanno aggiunte sotto `api: actions:`
come in `the-circle.yaml`. Il sensore testuale `profiles_list` contiene solo
`{"active":1,"rev":12}` e cambia a ogni modifica: la card capisce così quando rileggere.

Dalla v3.1 un profilo omette ciò che ha il valore predefinito, quindi il testo è circa il 40% più corto: strip senza layer, colori neri dopo il primo, `int` 255, `vn` 0, `vx` 100, `hv` 0, soglie spente (`th`) e parametri 4–7 a zero. Lo leggono le card dalla 2.0 in poi. I dati salvati in flash non cambiano. `get_profiles` indica in `types` il tipo di primitiva più alto del firmware.

## Salvataggio dei profili (v3.0)

`save_profiles` scrive i profili in flash in sottofondo, un layer per fotogramma, quindi gli anelli continuano a muoversi.

- Vengono scritti solo i layer cambiati.
- I profili salvati con la 2.x si caricano identici.
- Il log dice quanti blocchi sono stati scritti. Se uno non si salva, un errore indica profilo, strip e layer.
- Un riavvio normale o un aggiornamento attende la fine del salvataggio. Se manca la corrente a metà, i layer non ancora scritti restano alla versione precedente.

Per tenere d'occhio la scheda, `the-circle.yaml` aggiunge due sensori con il [componente debug](https://esphome.io/components/debug/): memoria libera (`Free Memory`) e durata del ciclo (`Loop Time`).

### Aggiornare dalla 3.0 o dalla 3.1

Ricompila con la 3.2; i profili non cambiano. Per i tipi 18–21 serve la card 2.1, per i tipi 22–25 la card 2.2. Se torni a una versione precedente, i layer con tipi che non conosce non vengono caricati.

### Aggiornare dalla 2.x

Imposta `layers_per_strip: 10` e ricompila. Per mostrare i nuovi livelli serve la card 2.0.

## Risoluzione problemi

### Errore di link: `undefined reference to get_execute_arg_value<int>`

Causato dagli handler dei servizi HA che dichiaravano i parametri interi come
`int` C++. Il livello API di ESPHome definisce le specializzazioni
`get_execute_arg_value` / `to_service_arg_type` solo per `int32_t`, `float` e
`std::string`, mai per `int`. Pur avendo la stessa larghezza su ESP32, `int` e
`int32_t` sono argomenti template **distinti**: `register_service()` con
parametri `int` istanziava `UserServiceDynamic<int, …>` senza simboli
corrispondenti (issue [#14470](https://github.com/esphome/esphome/issues/14470)).

**Soluzione (già applicata da v1.4)**: tutti i parametri interi degli handler
dei servizi usano `int32_t`. Nessun workaround YAML necessario. Se scrivi tuoi
handler `register_service()`, usa `int32_t` (e `float` / `std::string`).

## Licenza

MIT
