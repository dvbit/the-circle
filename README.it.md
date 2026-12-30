# The Circle – Componente ESPHome per Anelli LED Componibili

[English](README.md) · [Specifica (in inglese)](docs/SPEC.md) · [Card Lovelace](https://github.com/dvbit/the-circle-card)

<p align="center"><img src="images/the-circle.svg" width="260" alt="Due anelli LED con un arcobaleno, una cometa e una lancetta"></p>

## Panoramica

The Circle è un componente esterno ESPHome che trasforma 3 strip LED circolari concentriche in un sistema componibile di notifiche e orologio. Gli effetti visivi sono costruiti da 13 **primitive** riusabili, composte in **profili** con fino a 10 layer per strip, e collegabili dinamicamente a entità Home Assistant a runtime — senza ricompilare.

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
| <img src="images/ha_presence_gate.svg" width="120" alt="Regola presenza"><br>**Regola presenza**<br>Mostra il profilo solo se un'entità di Home Assistant segnala una presenza. |  |  |  |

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

## Salvataggio dei profili (v3.0)

`save_profiles` scrive i profili in flash in sottofondo, un layer per fotogramma, quindi gli anelli continuano a muoversi.

- Vengono scritti solo i layer cambiati.
- I profili salvati con la 2.x si caricano identici.
- Il log dice quanti blocchi sono stati scritti. Se uno non si salva, un errore indica profilo, strip e layer.
- Un riavvio normale o un aggiornamento attende la fine del salvataggio. Se manca la corrente a metà, i layer non ancora scritti restano alla versione precedente.

Per tenere d'occhio la scheda, `the-circle.yaml` aggiunge due sensori con il [componente debug](https://esphome.io/components/debug/): memoria libera (`Free Memory`) e durata del ciclo (`Loop Time`).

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
