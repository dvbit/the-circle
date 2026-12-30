/**
 * @file storage.h
 * @brief Flash persistence for The Circle profiles.
 *
 * ESPHome's preference system (NVS on ESP32) stores fixed-size POD structs.
 * Strings (entity_id) are stored as fixed-length char arrays.
 *
 * Storage layout:
 *   - 1 preference for global state (current_profile, version)
 *   - 1 preference per profile name
 *   - 1 preference per profile/strip/layer = 10×3×10 = 300 slots
 *   - 1 preference per profile/control slot = 10×5 = 50 slots (4 since v2.2, 5 since v3.3)
 *
 * Each layer is serialized into a LayerData POD struct (~140 bytes), used for
 * both visual and control layers: about 30 KB for 10 profiles.
 *
 * STORAGE_VERSION stays 1: control slots use new keys, so data saved by older
 * firmware still loads and its control slots are simply empty.
 *
 * Ref: ESPHome preferences API
 *   https://esphome.io/api/core_2preferences_8h_source.html
 *   global_preferences->make_preference<T>(hash)
 */

#pragma once

#include "esphome/core/preferences.h"
#include "primitive.h"
#include "profile.h"

#include <cstring>

namespace esphome {
namespace the_circle {

// ── Storage version for migration support ────────────────────────────────
static const uint8_t STORAGE_VERSION = 1;

// ── Max entity_id length stored in flash ─────────────────────────────────
// Most HA entity_ids are under 64 chars (e.g. "sensor.forno_program_progress")
static const int ENTITY_ID_MAX_LEN = 64;

// ── Unique hash base for NVS key generation ──────────────────────────────
// Must be unique across all ESPHome components on this device.
// Using FNV-1a of "the_circle" = 0x7C9E3A1D
static const uint32_t STORAGE_HASH_BASE = 0x7C9E3A1D;

/**
 * Global state stored in flash.
 * Single preference slot.
 */
struct GlobalData {
  uint8_t version{STORAGE_VERSION};
  uint8_t current_profile{0};
  uint8_t num_profiles{10};
  uint8_t reserved[5]{0};  // padding for future use
} __attribute__((packed));

/**
 * Per-layer serializable data.
 * Fixed-size POD struct suitable for ESPHome preferences.
 *
 * Contains all primitive configuration needed to reconstruct
 * the layer after reboot.
 */
struct LayerData {
  // ── Primitive type ─────────────────────────────────────────────────
  uint8_t type{0};          // PrimitiveType enum value
  uint8_t enabled{0};       // 0 = disabled, 1 = enabled
  uint8_t intensity{255};

  // ── Colors (4 slots × RGBW) ────────────────────────────────────────
  uint8_t colors[MAX_COLORS][4]{
      {255, 255, 255, 0},
      {0, 0, 0, 0},
      {0, 0, 0, 0},
      {0, 0, 0, 0}
  };

  // ── Params (8 floats) ──────────────────────────────────────────────
  float params[8]{0};

  // ── HA binding ─────────────────────────────────────────────────────
  char entity_id[ENTITY_ID_MAX_LEN]{0};
  float value_map_min{0.0f};
  float value_map_max{100.0f};
  uint8_t ha_bound{0};

  // ── Threshold modifier ─────────────────────────────────────────────
  uint8_t threshold_enabled{0};
  float threshold1{33.0f};
  float threshold2{66.0f};
  uint8_t threshold_colors[3][3]{
      {0, 255, 0},     // green
      {255, 255, 0},   // yellow
      {255, 0, 0}      // red
  };

  // ── Padding to round size ──────────────────────────────────────────
  uint8_t reserved[3]{0};
} __attribute__((packed));

/**
 * Profile name stored in flash.
 */
struct ProfileNameData {
  char name[PROFILE_NAME_LEN]{0};
} __attribute__((packed));

// ═══════════════════════════════════════════════════════════════════════════
// Serialization helpers: Primitive ↔ LayerData
// ═══════════════════════════════════════════════════════════════════════════

/**
 * Serialize a Primitive into a LayerData POD struct.
 * @param prim   Source primitive (may be nullptr → disabled layer)
 * @param data   Destination POD struct
 */
inline void primitive_to_layer_data(const Primitive *prim, LayerData &data) {
  // Clear the padding too: the checksum that skips unchanged slots reads every byte
  memset(static_cast<void *>(&data), 0, sizeof(LayerData));

  if (!prim) {
    data.type = PRIM_NONE;
    data.enabled = 0;
    return;
  }

  data.type = prim->type;
  data.enabled = 1;
  data.intensity = prim->intensity;

  // Colors
  for (int c = 0; c < MAX_COLORS; c++) {
    data.colors[c][0] = prim->colors[c].r;
    data.colors[c][1] = prim->colors[c].g;
    data.colors[c][2] = prim->colors[c].b;
    data.colors[c][3] = prim->colors[c].w;
  }

  // Params
  for (int p = 0; p < 8; p++) {
    data.params[p] = prim->params[p];
  }

  // HA binding
  if (prim->ha_bound && !prim->ha_entity_id.empty()) {
    strncpy(data.entity_id, prim->ha_entity_id.c_str(), ENTITY_ID_MAX_LEN - 1);
    data.entity_id[ENTITY_ID_MAX_LEN - 1] = '\0';
    data.value_map_min = prim->value_map_min;
    data.value_map_max = prim->value_map_max;
    data.ha_bound = 1;
  }

  // Threshold
  data.threshold_enabled = prim->threshold.enabled ? 1 : 0;
  data.threshold1 = prim->threshold.threshold1;
  data.threshold2 = prim->threshold.threshold2;
  for (int t = 0; t < 3; t++) {
    data.threshold_colors[t][0] = prim->threshold.colors[t].r;
    data.threshold_colors[t][1] = prim->threshold.colors[t].g;
    data.threshold_colors[t][2] = prim->threshold.colors[t].b;
  }
}

/**
 * Deserialize a LayerData POD struct into a new Primitive.
 * @param data   Source POD struct
 * @return       Heap-allocated Primitive, or nullptr if type is NONE/disabled
 *
 * Caller owns the returned pointer.
 */
inline Primitive *layer_data_to_primitive(const LayerData &data) {
  if (data.type == PRIM_NONE || !data.enabled) return nullptr;

  auto prim_type = static_cast<PrimitiveType>(data.type);
  Primitive *prim = create_primitive(prim_type);
  if (!prim) return nullptr;

  prim->intensity = data.intensity;

  // Colors
  for (int c = 0; c < MAX_COLORS; c++) {
    prim->colors[c] = Color(
        data.colors[c][0],
        data.colors[c][1],
        data.colors[c][2],
        data.colors[c][3]);
  }

  // Params
  for (int p = 0; p < 8; p++) {
    prim->params[p] = data.params[p];
  }

  // HA binding
  if (data.ha_bound && data.entity_id[0] != '\0') {
    prim->ha_entity_id = std::string(data.entity_id);
    prim->value_map_min = data.value_map_min;
    prim->value_map_max = data.value_map_max;
    prim->ha_bound = true;
  }

  // Threshold
  prim->threshold.enabled = (data.threshold_enabled != 0);
  prim->threshold.threshold1 = data.threshold1;
  prim->threshold.threshold2 = data.threshold2;
  for (int t = 0; t < 3; t++) {
    prim->threshold.colors[t] = Color(
        data.threshold_colors[t][0],
        data.threshold_colors[t][1],
        data.threshold_colors[t][2]);
  }

  return prim;
}

// ═══════════════════════════════════════════════════════════════════════════
// Storage slots
// ═══════════════════════════════════════════════════════════════════════════

/**
 * Compute a unique NVS key for a specific slot, as an offset from
 * STORAGE_HASH_BASE.
 *
 * Layout:
 *   +0                   = GlobalData
 *   +1..10               = ProfileNameData[0..9]
 *   +100+p*18+s*6+l      = LayerData, layers 1-6    (100..279, same as v2.x)
 *   +400+p*4+c           = LayerData, control slots 0-3 (400..439, same as v2.2)
 *   +440+p               = LayerData, control slot 4    (440..449, since v3.3)
 *   +500+p*12+s*4+(l-6)  = LayerData, layers 7-10   (500..619, since v3.0)
 *
 * The ranges of the previous versions must never move: they hold the profiles
 * already saved. New layers get new keys instead.
 */
inline uint32_t storage_hash(int offset) {
  return STORAGE_HASH_BASE + (uint32_t)offset;
}

// Layers stored in the original key range
static const int LEGACY_LAYERS = 6;
// Room for layers in the second range; 6 + 4 = 10
static const int EXTRA_LAYERS = 4;
static_assert(MAX_LAYERS_DEFAULT <= LEGACY_LAYERS + EXTRA_LAYERS,
              "More layers need a new key range in layer_hash()");

inline uint32_t layer_hash(int profile, int strip, int layer) {
  if (layer < LEGACY_LAYERS)
    return storage_hash(100 + profile * 18 + strip * LEGACY_LAYERS + layer);
  return storage_hash(500 + profile * MAX_STRIPS * EXTRA_LAYERS + strip * EXTRA_LAYERS +
                      (layer - LEGACY_LAYERS));
}

// Control slots stored in the original key range
static const int LEGACY_CONTROL_LAYERS = 4;
static_assert(MAX_CONTROL_LAYERS <= LEGACY_CONTROL_LAYERS + 1,
              "More control slots need a new key range in control_layer_hash()");

// Control layers of a profile: buzzer, lux, mmWave, HA presence; then activate
inline uint32_t control_layer_hash(int profile, int slot) {
  if (slot < LEGACY_CONTROL_LAYERS)
    return storage_hash(400 + profile * LEGACY_CONTROL_LAYERS + slot);
  return storage_hash(440 + profile);
}

/**
 * Read one slot, without leaving anything allocated.
 * make_preference() allocates an object that is never freed, so it is only the
 * fallback for platforms without the lookup by key.
 * Ref: esphome/core/preference_backend.h (PreferencesKeyLookupContract)
 */
template<typename T> inline bool load_slot(uint32_t key, T &data) {
#ifdef USE_PREFERENCE_KEY_LOOKUP
  return global_preferences->load_from_key(key, reinterpret_cast<uint8_t *>(&data), sizeof(T));
#else
  return global_preferences->make_preference<T>(key).load(&data);
#endif
}

// ═══════════════════════════════════════════════════════════════════════════
// Storage manager
// ═══════════════════════════════════════════════════════════════════════════

/**
 * Loads the profiles at start-up and saves them in small steps.
 *
 * Until v2.2 a save queued every slot in RAM (about 36 KB) and wrote them all
 * in one go, which stopped the rings for about half a second; each save also
 * allocated objects that were never freed. Now:
 *   - start_save() only requests a save;
 *   - step(), called once per frame, writes at most one slot to flash;
 *   - a slot whose content has not changed since the last load or save is
 *     skipped, using a 32-bit checksum per slot;
 *   - the preference object of a slot is created once and reused.
 */
class ProfileStorage {
 public:
  /**
   * Load all profiles from flash.
   * @return true if valid data was found; otherwise the profiles are untouched
   */
  bool load(Profile *profiles, int num_profiles, int &current_profile) {
    ESP_LOGI("the_circle", "Loading profiles from flash...");
    this->reset_checksums_();

    GlobalData gd;
    if (!load_slot(storage_hash(0), gd)) {
      ESP_LOGW("the_circle", "No saved data found in flash");
      return false;
    }
    if (gd.version != STORAGE_VERSION) {
      ESP_LOGW("the_circle", "Flash data version mismatch: got %d, expected %d",
               gd.version, STORAGE_VERSION);
      return false;
    }
    this->checksums_[0] = checksum_(&gd, sizeof(gd));
    // A profile that no longer exists must not become the active one
    current_profile = gd.current_profile < num_profiles ? gd.current_profile : 0;

    for (int p = 0; p < num_profiles; p++) {
      ProfileNameData pnd;
      if (!load_slot(storage_hash(1 + p), pnd)) continue;
      profiles[p].set_name(pnd.name);
      this->checksums_[FIRST_NAME + p] = checksum_(&pnd, sizeof(pnd));
    }

    int loaded = 0;
    int loaded_control = 0;
    for (int slot = FIRST_LAYER; slot < NUM_SLOTS; slot++) {
      const SlotRef ref = locate_(slot);
      if (ref.profile >= num_profiles) continue;

      LayerData ld;
      if (!load_slot(ref.key, ld)) continue;  // never saved: the slot stays empty
      this->checksums_[slot] = checksum_(&ld, sizeof(ld));

      Primitive *prim = layer_data_to_primitive(ld);
      if (!prim) continue;
      // Never run a visual primitive as a rule, or a rule as a visual layer
      if (prim->is_control() != (ref.strip < 0)) {
        ESP_LOGW("the_circle", "Ignored type %d saved in P%d S%d L%d",
                 (int) ld.type, ref.profile, ref.strip, ref.layer);
        delete prim;
        continue;
      }
      if (ref.strip < 0) {
        profiles[ref.profile].set_control_layer(ref.layer, prim);
        loaded_control++;
      } else {
        profiles[ref.profile].set_layer(ref.strip, ref.layer, prim);
        loaded++;
      }
    }

    ESP_LOGI("the_circle", "Loaded %d active layers and %d control layers from flash",
             loaded, loaded_control);
    return true;
  }

  /// Request a save. A request made during a save starts it again from the first slot.
  void start_save() {
    ESP_LOGI("the_circle", "Saving profiles to flash...");
    this->cursor_ = 0;
    this->written_ = 0;
    this->failed_ = 0;
  }

  bool is_saving() const { return this->cursor_ < NUM_SLOTS; }

  /**
   * Continue a requested save: look at a few slots and write at most one.
   * Call it once per frame.
   */
  void step(const Profile *profiles, int num_profiles, int current_profile) {
    if (!this->is_saving()) return;
    for (int i = 0; i < CHECKS_PER_STEP && this->is_saving(); i++) {
      if (this->save_slot_(this->cursor_++, profiles, num_profiles, current_profile)) break;
    }
    if (this->is_saving()) return;

    if (this->failed_ > 0) {
      ESP_LOGE("the_circle", "Save finished with errors: %d written, %d failed",
               this->written_, this->failed_);
    } else {
      ESP_LOGI("the_circle", "Save finished: %d written, the others had not changed",
               this->written_);
    }
  }

  /// Finish a pending save now, before a restart.
  void finish(const Profile *profiles, int num_profiles, int current_profile) {
    while (this->is_saving()) this->step(profiles, num_profiles, current_profile);
  }

 private:
  // Slot order: global state, names, visual layers, control layers
  static const int FIRST_NAME = 1;
  static const int FIRST_LAYER = FIRST_NAME + MAX_PROFILES_DEFAULT;
  static const int FIRST_CONTROL =
      FIRST_LAYER + MAX_PROFILES_DEFAULT * MAX_STRIPS * MAX_LAYERS_DEFAULT;
  static const int NUM_SLOTS = FIRST_CONTROL + MAX_PROFILES_DEFAULT * MAX_CONTROL_LAYERS;
  static const int CHECKS_PER_STEP = 16;

  // Position of a layer slot; strip -1 = control layer
  struct SlotRef {
    int profile;
    int strip;
    int layer;
    uint32_t key;
  };

  static SlotRef locate_(int slot) {
    if (slot >= FIRST_CONTROL) {
      const int n = slot - FIRST_CONTROL;
      const int p = n / MAX_CONTROL_LAYERS, c = n % MAX_CONTROL_LAYERS;
      return {p, -1, c, control_layer_hash(p, c)};
    }
    const int n = slot - FIRST_LAYER;
    const int l = n % MAX_LAYERS_DEFAULT;
    const int s = (n / MAX_LAYERS_DEFAULT) % MAX_STRIPS;
    const int p = n / (MAX_LAYERS_DEFAULT * MAX_STRIPS);
    return {p, s, l, layer_hash(p, s, l)};
  }

  // FNV-1a, 32 bit
  static uint32_t checksum_(const void *data, size_t len) {
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < len; i++) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
  }

  // Before loading: names and global state unknown, layers empty. An empty
  // layer that was never saved therefore needs no write.
  void reset_checksums_() {
    LayerData empty;
    primitive_to_layer_data(nullptr, empty);
    const uint32_t empty_layer = checksum_(&empty, sizeof(empty));
    for (int i = 0; i < NUM_SLOTS; i++)
      this->checksums_[i] = i < FIRST_LAYER ? 0 : empty_layer;
  }

  /// Write a slot if its content changed. Returns true if the flash was used.
  template<typename T> bool write_(int slot, uint32_t key, const T &data) {
    const uint32_t checksum = checksum_(&data, sizeof(T));
    if (checksum == this->checksums_[slot]) return false;

    if (!this->created_[slot]) {
      this->prefs_[slot] = global_preferences->make_preference<T>(key);
      this->created_[slot] = true;
    }
    // sync() writes this slot only and frees its copy in RAM
    if (this->prefs_[slot].save(&data) && this->prefs_[slot].sync()) {
      this->checksums_[slot] = checksum;
      this->written_++;
    } else {
      this->failed_++;
      if (slot < FIRST_LAYER) {
        ESP_LOGE("the_circle", "Cannot save %s", slot == 0 ? "the active profile" : "a profile name");
      } else {
        const SlotRef ref = locate_(slot);
        ESP_LOGE("the_circle", "Cannot save P%d S%d L%d", ref.profile, ref.strip, ref.layer);
      }
    }
    return true;
  }

  bool save_slot_(int slot, const Profile *profiles, int num_profiles, int current_profile) {
    if (slot == 0) {
      GlobalData gd;
      gd.current_profile = (uint8_t) current_profile;
      gd.num_profiles = (uint8_t) num_profiles;
      return this->write_(slot, storage_hash(0), gd);
    }
    if (slot < FIRST_LAYER) {
      const int p = slot - FIRST_NAME;
      if (p >= num_profiles) return false;
      ProfileNameData pnd;
      strncpy(pnd.name, profiles[p].name, PROFILE_NAME_LEN - 1);
      return this->write_(slot, storage_hash(1 + p), pnd);
    }
    const SlotRef ref = locate_(slot);
    if (ref.profile >= num_profiles) return false;
    const Profile &profile = profiles[ref.profile];
    // Empty slots count too: a cleared layer must not come back after a restart
    LayerData ld;
    primitive_to_layer_data(ref.strip < 0 ? profile.control_layers[ref.layer].primitive
                                          : profile.layers[ref.strip][ref.layer].primitive,
                            ld);
    return this->write_(slot, ref.key, ld);
  }

  int cursor_{NUM_SLOTS};  // next slot to look at; NUM_SLOTS = no save running
  int written_{0};
  int failed_{0};
  uint32_t checksums_[NUM_SLOTS]{};       // content of each slot in flash
  ESPPreferenceObject prefs_[NUM_SLOTS];  // created at the first write of a slot
  bool created_[NUM_SLOTS]{};
};

}  // namespace the_circle
}  // namespace esphome
