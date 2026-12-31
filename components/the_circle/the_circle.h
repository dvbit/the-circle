/**
 * @file the_circle.h
 * @brief TheCircleComponent – main ESPHome component for The Circle.
 *
 * Responsibilities:
 *   - Holds profiles and manages active profile selection
 *   - Owns AddressableLight references for 3 strips
 *   - Runs the render loop (composites layers → strips)
 *   - Registers HA services for profile/layer configuration
 *   - Subscribes to HA entity states for dynamic binding
 *
 * Ref: ESPHome Component lifecycle
 *   https://developers.esphome.io/architecture/overview/
 * Ref: CustomAPIDevice for HA interaction
 *   https://esphome.io/components/api/ (homeassistant_states, custom_services)
 */

#pragma once

#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/color.h"
#include "esphome/core/preferences.h"
#include "esphome/components/api/custom_api_device.h"
#include "esphome/components/light/addressable_light.h"
#include "esphome/components/output/float_output.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/string_ref.h"

#include "pads.h"
#include "primitive.h"
#include "profile.h"
#include "renderer.h"
#include "storage.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <functional>
#include <vector>

#ifdef USE_ESP32
#include <esp_system.h>
#endif

namespace esphome {
namespace the_circle {

// ── Max LED count across all strips (for work buffer allocation) ─────────
static const int MAX_LEDS = 300;

/// Flash key of the block. The profiles use STORAGE_HASH_BASE and above.
static const uint32_t BLOCK_HASH = STORAGE_HASH_BASE - 1;

/**
 * TheCircleComponent
 * Inherits Component (lifecycle) + CustomAPIDevice (HA services/subscriptions).
 *
 * YAML config wires in the AddressableLight pointers and profile/layer counts
 * via the Python codegen in __init__.py.
 */
class TheCircleComponent : public Component, public api::CustomAPIDevice {
 public:
  // ── Setup methods called from codegen ──────────────────────────────────

  /**
   * Set a strip reference. Called from Python to_code().
   * @param index  0=Inner Aura, 1=Outer Aura, 2=Inner Glow
   * @param light  Pointer to the LightState (we extract AddressableLight from it)
   */
  void set_strip(int index, light::LightState *light) {
    if (index >= 0 && index < MAX_STRIPS) {
      this->light_states_[index] = light;
    }
  }

  // Limited to the room reserved in profile.h, whatever the YAML asks for
  void set_num_profiles(int n) { this->num_profiles_ = clamp(n, 1, MAX_PROFILES_DEFAULT); }
  void set_layers_per_strip(int n) { this->layers_per_strip_ = clamp(n, 1, MAX_LAYERS_DEFAULT); }

  // ── JSON export text sensors (set from codegen) ────────────────────────
  void set_profiles_list_sensor(text_sensor::TextSensor *s) { this->profiles_list_sensor_ = s; }
  void set_profile_config_sensor(text_sensor::TextSensor *s) { this->profile_config_sensor_ = s; }

  // ── Local sensor references (set from codegen) ────────────────────────
  // Ref: Spec – component reads BH1750 and LD2410 directly
  void set_lux_sensor(sensor::Sensor *s) { this->lux_sensor_ = s; }
  void set_presence_distance_sensor(sensor::Sensor *s) { this->presence_distance_sensor_ = s; }
  void set_buzzer_output(output::FloatOutput *o) { this->buzzer_output_ = o; }

  /// Called with the new index each time the active profile changes.
  void set_on_profile_changed(std::function<void(int)> &&callback) {
    this->on_profile_changed_ = std::move(callback);
  }

  // ── Touch pads and block ───────────────────────────────────────────────
  // Ref: docs/SPEC.md – "Release 3.5"

  /**
   * A touch pad was pressed (call it from on_press in the YAML).
   * Alone, it changes profile a quarter of a second later. Together with
   * another pad, it switches the rings off and blocks them, or back on.
   * @param pad   Any number, different for each pad
   * @param step  +1 next profile, -1 previous profile
   */
  void pad_pressed(int pad, int step) {
    if (!this->pads_.press(pad, step, millis())) return;
    if (!this->blocked_ && lights_on_()) {
      ESP_LOGI("the_circle", "Two pads: rings off");
      set_blocked(true);
      this->on_pads_off_.trigger();
      return;
    }
    ESP_LOGI("the_circle", "Two pads: rings on");
    set_blocked(false);
    on_set_profile(this->base_profile_);  // the last one chosen
    for (auto *light : this->light_states_) {
      if (light != nullptr && !light->remote_values.is_on()) light->turn_on().perform();
    }
    this->on_pads_on_.trigger();
  }

  bool is_blocked() const { return this->blocked_; }

  /**
   * While blocked, the rings stay black whoever switches them on, the activate
   * rules do nothing and the buzzer rules are silent. Unblocking does not
   * switch the rings on. Kept in flash, so that it survives a power cut.
   */
  void set_blocked(bool blocked) {
    if (blocked == this->blocked_) return;
    this->blocked_ = blocked;
    ESP_LOGI("the_circle", "Block %s", blocked ? "on" : "off");
    if (!this->block_pref_.save(&this->blocked_) || !this->block_pref_.sync()) {
      ESP_LOGE("the_circle", "Cannot save the block");
    }
    if (!blocked) return;

    if (this->buzzer_playing_) {
      this->buzzer_output_->set_level(0.0f);
      this->buzzer_playing_ = false;
    }
    this->activations_.clear();
    if (this->current_profile_ != this->base_profile_) show_profile_(this->base_profile_);
    for (auto *light : this->light_states_) {
      if (light != nullptr && light->remote_values.is_on()) light->turn_off().perform();
    }
  }

  /// True after power was applied; false after an update or any other restart.
  /// Ref: ESP-IDF, esp_reset_reason()
  static bool powered_on() {
#ifdef USE_ESP32
    return esp_reset_reason() == ESP_RST_POWERON;
#else
    return true;
#endif
  }

  // Automations of the YAML: on_pad, on_pads_off, on_pads_on
  Trigger<> *get_on_pad_trigger() { return &this->on_pad_; }
  Trigger<> *get_on_pads_off_trigger() { return &this->on_pads_off_; }
  Trigger<> *get_on_pads_on_trigger() { return &this->on_pads_on_; }

  // ── JSON export, for the api.respond actions in the YAML ───────────────
  // Home Assistant rejects states over 255 characters, so the JSON travels as
  // an action response instead of a text sensor state.
  // Ref: https://esphome.io/components/api/ (api.respond)

  /// {"active":0,"count":10,"layers":10,"types":26,"triggers":3,"leds":[263,133,0],"profiles":[{"i":0,"n":"Clock"},...]}
  std::string export_profiles_list() { return this->serialize_profiles_list_(); }

  /// Full configuration of one profile; empty string if the index is invalid.
  std::string export_profile(int32_t profile) {
    if (profile < 0 || profile >= this->num_profiles_) return "";
    return this->serialize_profile_(profile);
  }

  // ── Component lifecycle ────────────────────────────────────────────────

  /**
   * Component priority: run after lights are set up.
   * Ref: ESPHome component priorities – AFTER_WIFI = 250
   */
  float get_setup_priority() const override {
    return setup_priority::AFTER_CONNECTION;
  }

  /**
   * setup() – called once after all components are constructed.
   * Registers HA services and initializes profiles.
   */
  void setup() override {
    ESP_LOGI("the_circle", "Setting up The Circle component");

    // Resolve AddressableLight pointers from LightState
    for (int i = 0; i < MAX_STRIPS; i++) {
      if (this->light_states_[i] != nullptr) {
        // Get the output, which should be an AddressableLight
        auto *output = this->light_states_[i]->get_output();
        this->lights_[i] =
            static_cast<light::AddressableLight *>(output);
        if (this->lights_[i]) {
          this->num_leds_[i] = this->lights_[i]->size();
          ESP_LOGI("the_circle", "Strip %d: %d LEDs", i, this->num_leds_[i]);
        }
      }
    }

    // Initialize default profile names
    for (int p = 0; p < this->num_profiles_; p++) {
      char name[PROFILE_NAME_LEN];
      snprintf(name, PROFILE_NAME_LEN, "Profile %d", p + 1);
      this->profiles_[p].set_name(name);
    }

    // ── Register HA services ─────────────────────────────────────────────
    // Ref: CustomAPIDevice::register_service()
    // Requires api: { custom_services: true } in YAML

    // Service: the_circle.set_profile(profile_index)
    register_service(
        &TheCircleComponent::on_set_profile,
        "set_profile",
        {"profile_index"});

    // Service: the_circle.configure_layer(
    //   profile, strip, layer, type,
    //   color_r, color_g, color_b,
    //   param0..param3,
    //   entity_id, value_min, value_max,
    //   intensity, spread)
    register_service(
        &TheCircleComponent::on_configure_layer,
        "configure_layer",
        {"profile", "strip", "layer", "type",
         "color_r", "color_g", "color_b",
         "param0", "param1", "param2", "param3",
         "entity_id",
         "value_min", "value_max",
         "intensity"});

    // Service: the_circle.set_layer_color(profile, strip, layer, color_idx, r, g, b)
    register_service(
        &TheCircleComponent::on_set_layer_color,
        "set_layer_color",
        {"profile", "strip", "layer", "color_index", "r", "g", "b"});

    // Service: the_circle.set_threshold(profile, strip, layer,
    //   enabled, threshold1, threshold2, r0,g0,b0, r1,g1,b1, r2,g2,b2)
    register_service(
        &TheCircleComponent::on_set_threshold,
        "set_threshold",
        {"profile", "strip", "layer",
         "enabled", "threshold1", "threshold2",
         "r0", "g0", "b0", "r1", "g1", "b1", "r2", "g2", "b2"});

    // Service: the_circle.clear_layer(profile, strip, layer)
    register_service(
        &TheCircleComponent::on_clear_layer,
        "clear_layer",
        {"profile", "strip", "layer"});

    // Service: the_circle.bind_entity(profile, strip, layer, entity_id, value_min, value_max)
    register_service(
        &TheCircleComponent::on_bind_entity,
        "bind_entity",
        {"profile", "strip", "layer", "entity_id", "value_min", "value_max"});

    // Service: the_circle.rename_profile(profile, name)
    register_service(
        &TheCircleComponent::on_rename_profile,
        "rename_profile",
        {"profile", "name"});

    // Service: the_circle.save_profiles() – persist all profiles to flash
    register_service(
        &TheCircleComponent::on_save_profiles,
        "save_profiles",
        {});

    // Service: the_circle.next_profile() – cycle forward with wrap
    register_service(
        &TheCircleComponent::on_next_profile_svc,
        "next_profile",
        {});

    // Service: the_circle.prev_profile() – cycle backward with wrap
    register_service(
        &TheCircleComponent::on_prev_profile_svc,
        "prev_profile",
        {});

    // Service: the_circle.get_profile_config(profile) – export profile as JSON
    register_service(
        &TheCircleComponent::on_get_profile_config,
        "get_profile_config",
        {"profile"});

    // Service: the_circle.refresh_profiles_list() – export profile overview
    register_service(
        &TheCircleComponent::on_refresh_profiles_list,
        "refresh_profiles_list",
        {});

    // Service: the_circle.configure_control_layer(profile, slot, type, param0, entity_id)
    register_service(
        &TheCircleComponent::on_configure_control_layer,
        "configure_control_layer",
        {"profile", "slot", "type", "param0", "entity_id"});

    // Service: the_circle.configure_activate_rule(profile, trigger, seconds, entity_id)
    // A separate action, since v3.4: Home Assistant requires every field of an
    // action, so a new field above would break the callers written for v3.3.
    register_service(
        &TheCircleComponent::on_configure_activate_rule,
        "configure_activate_rule",
        {"profile", "trigger", "seconds", "entity_id"});

    // Service: the_circle.clear_control_layer(profile, slot)
    register_service(
        &TheCircleComponent::on_clear_control_layer,
        "clear_control_layer",
        {"profile", "slot"});

    // ── Load saved profiles from flash ────────────────────────────────────
    // Ref: F5 – profiles survive reboot via NVS preferences
    int restored_profile = 0;
    if (this->storage_.load(this->profiles_, this->num_profiles_, restored_profile)) {
      this->current_profile_ = this->base_profile_ = restored_profile;
      ESP_LOGI("the_circle", "Restored active profile: %d", restored_profile);

      // Re-subscribe to HA entities for all loaded bindings
      resubscribe_all_entities_();
    }

    // ── Restore the block ─────────────────────────────────────────────────
    this->block_pref_ = global_preferences->make_preference<bool>(BLOCK_HASH);
    if (!this->block_pref_.load(&this->blocked_)) this->blocked_ = false;
    if (this->blocked_) ESP_LOGI("the_circle", "Block restored: the rings stay off");

    // Publish the initial state
    if (this->on_profile_changed_) this->on_profile_changed_(this->current_profile_);
    notify_changed_();

    ESP_LOGI("the_circle", "Setup complete, %d profiles, %d layers/strip",
             this->num_profiles_, this->layers_per_strip_);
  }

  /**
   * loop() – called every ~16ms.
   * 1. Change profile if a pad was pressed alone
   * 2. Switch profile if an activate rule starts or ends
   * 3. Inject local sensor values into control primitives
   * 4. Evaluate triggers (buzzer)
   * 5. Evaluate block and gates → if closed, render black
   * 6. Render visual layers onto strips
   */
  void loop() override {
    uint32_t now = millis();

    // Throttle rendering to ~60fps (16ms)
    if (now - this->last_render_ms_ < 16) return;
    this->last_render_ms_ = now;

    // ── Continue a requested save, one slot per frame ────────────────
    this->storage_.step(this->profiles_, this->num_profiles_, this->base_profile_);

    // ── A pad pressed alone; it does nothing while blocked ────────────
    const int step = this->pads_.take_single(now);
    if (step != 0 && !this->blocked_) {
      this->on_pad_.trigger();
      if (step > 0) next_profile(); else prev_profile();
    }

    // ── Rules that show a profile (activate), whatever profile is shown ──
    evaluate_activations_(now);

    Profile &active = this->profiles_[this->current_profile_];

    // ── Inject local sensor values into control primitives ───────────
    inject_sensor_values_(active);

    // ── Evaluate triggers (buzzer) ───────────────────────────────────
    evaluate_triggers_(active, now);

    // ── Evaluate block and gates (lux, mmwave, ha_presence) ──────────
    bool gates_allow = !this->blocked_ && active.evaluate_gates();

    for (int s = 0; s < MAX_STRIPS; s++) {
      if (this->lights_[s] == nullptr) continue;

      if (gates_allow) {
        // Normal render: composite visual layers
        render_strip(active, s, this->lights_[s], now,
                     this->work_buffer_, this->num_leds_[s]);
      } else {
        // Gates blocked: render black
        for (int i = 0; i < this->num_leds_[s]; i++) {
          this->lights_[s]->get(i) = Color::BLACK;
        }
      }

      this->lights_[s]->schedule_show();
    }
  }

  /// A restart must not cut a save short.
  /// Ref: esphome/core/component.h (on_safe_shutdown)
  void on_safe_shutdown() override {
    this->storage_.finish(this->profiles_, this->num_profiles_, this->base_profile_);
  }

 private:
  ProfileStorage storage_;

  // ── Strip references ───────────────────────────────────────────────────
  light::LightState *light_states_[MAX_STRIPS]{nullptr, nullptr, nullptr};
  light::AddressableLight *lights_[MAX_STRIPS]{nullptr, nullptr, nullptr};
  int num_leds_[MAX_STRIPS]{0, 0, 0};

  // ── Profiles ───────────────────────────────────────────────────────────
  Profile profiles_[MAX_PROFILES_DEFAULT];
  int current_profile_{0};  // on the rings now
  int base_profile_{0};     // where the activate rules go back to; the one saved to flash

  // ── Touch pads and block ───────────────────────────────────────────────
  Pads pads_;
  bool blocked_{false};
  ESPPreferenceObject block_pref_;
  Trigger<> on_pad_;       // one pad alone
  Trigger<> on_pads_off_;  // two pads, rings switched off
  Trigger<> on_pads_on_;   // two pads, rings switched on

  bool lights_on_() const {
    for (auto *light : this->light_states_) {
      if (light != nullptr && light->remote_values.is_on()) return true;
    }
    return false;
  }

  // ── Activate rules in progress ────────────────────────────────────────
  // Oldest first: the last one is shown. At most one per profile.
  struct Activation {
    int profile;
    uint32_t started_ms;
  };
  std::vector<Activation> activations_;
  int num_profiles_{MAX_PROFILES_DEFAULT};
  int layers_per_strip_{MAX_LAYERS_DEFAULT};

  // ── Edit cursor (F6) ──────────────────────────────────────────────────
  // Determines which layer the UI entities are reading/writing.
  int edit_profile_{0};
  int edit_strip_{0};
  int edit_layer_{0};
  int edit_color_index_{0};  // which of the 4 color slots is being edited

 public:
  // ── F6: Edit cursor accessors ─────────────────────────────────────────
  int get_edit_profile() const { return edit_profile_; }
  int get_edit_strip() const { return edit_strip_; }
  int get_edit_layer() const { return edit_layer_; }
  int get_edit_color_index() const { return edit_color_index_; }
  int get_current_profile() const { return current_profile_; }
  int get_num_profiles() const { return num_profiles_; }
  int get_layers_per_strip() const { return layers_per_strip_; }

  void set_edit_profile(int v) { edit_profile_ = v; }
  void set_edit_strip(int v) { edit_strip_ = v; }
  void set_edit_layer(int v) { edit_layer_ = v; }
  void set_edit_color_index(int v) { edit_color_index_ = v; }

  // ── F6: Profile name accessors ────────────────────────────────────────
  // Public because they are called by ProfileNameText in ui_entities.cpp.
  // Ref: F6 Layer Editor UI – profile name text entity.

  /**
   * Get the name of the profile at the edit cursor.
   */
  const char *get_edit_profile_name() {
    if (edit_profile_ < 0 || edit_profile_ >= num_profiles_) return "";
    return profiles_[edit_profile_].name;
  }

  /**
   * Set the name of the profile at the edit cursor.
   */
  void set_edit_profile_name(const std::string &name) {
    if (edit_profile_ < 0 || edit_profile_ >= num_profiles_) return;
    profiles_[edit_profile_].set_name(name.c_str());
    ESP_LOGI("the_circle", "Profile %d renamed to: %s", edit_profile_, name.c_str());
  }

  /**
   * Get the Primitive at the current edit cursor position.
   * Returns nullptr if no primitive is set at that layer.
   */
  Primitive *get_edit_primitive() {
    if (edit_profile_ < 0 || edit_profile_ >= num_profiles_) return nullptr;
    if (edit_strip_ < 0 || edit_strip_ >= MAX_STRIPS) return nullptr;
    if (edit_layer_ < 0 || edit_layer_ >= layers_per_strip_) return nullptr;
    auto &ly = profiles_[edit_profile_].layers[edit_strip_][edit_layer_];
    return ly.primitive;
  }

  /**
   * Set a new primitive at the current edit cursor position.
   * Handles binding cleanup/creation.
   */
  void set_edit_primitive(PrimitiveType type) {
    // Remove old bindings
    remove_bindings_for(edit_profile_, edit_strip_, edit_layer_);
    // Create new primitive
    Primitive *prim = create_primitive(type);
    profiles_[edit_profile_].set_layer(edit_strip_, edit_layer_, prim);
  }

  /**
   * Bind the current edit cursor's primitive to an HA entity.
   */
  void bind_edit_entity(const std::string &entity_id, float vmin, float vmax) {
    auto *prim = get_edit_primitive();
    if (!prim) return;
    remove_bindings_for(edit_profile_, edit_strip_, edit_layer_);
    prim->ha_entity_id = entity_id;
    prim->value_map_min = vmin;
    prim->value_map_max = vmax;
    prim->ha_bound = !entity_id.empty();
    if (prim->ha_bound) {
      subscribe_to_entity(edit_profile_, edit_strip_, edit_layer_, entity_id);
    }
  }

  // Expose profile array for save/load
  Profile *get_profiles() { return profiles_; }

  /**
   * Switch active profile (public, called by ActiveProfileSelect and service).
   */
  // NB #14470: i parametri int dei servizi registrati via register_service()
  // devono essere int32_t — ESPHome definisce get_execute_arg_value/
  // to_service_arg_type solo per <int32_t>, non <int>. Vedi README.
  void on_set_profile(int32_t profile_index) {
    if (profile_index < 0 || profile_index >= this->num_profiles_) {
      ESP_LOGW("the_circle", "Invalid profile index %d", (int) profile_index);
      return;
    }
    // A choice made by hand, or by an automation, wins over the rules
    if (!this->activations_.empty()) {
      ESP_LOGI("the_circle", "Activate: %d rules in progress cancelled by the new choice",
               (int) this->activations_.size());
      this->activations_.clear();
    }
    this->base_profile_ = profile_index;
    show_profile_(profile_index);
  }

  /// Put a profile on the rings and tell Home Assistant.
  void show_profile_(int profile) {
    this->current_profile_ = profile;
    ESP_LOGI("the_circle", "Active profile: %d (%s)", profile, this->profiles_[profile].name);
    if (this->on_profile_changed_) this->on_profile_changed_(profile);
    notify_changed_();
  }

  /**
   * Cycle to the next profile. Wraps from last → first.
   * Ref: Touch Right handler, spec "cycling if reaching profile 1 or 10"
   */
  void next_profile() {
    int next = (this->current_profile_ + 1) % this->num_profiles_;
    on_set_profile(next);
  }

  /**
   * Cycle to the previous profile. Wraps from first → last.
   * Ref: Touch Left handler, spec "cycling if reaching profile 1 or 10"
   */
  void prev_profile() {
    int prev = (this->current_profile_ - 1 + this->num_profiles_) % this->num_profiles_;
    on_set_profile(prev);
  }

 private:

  // ── Rendering ──────────────────────────────────────────────────────────
  Color work_buffer_[MAX_LEDS];
  uint32_t last_render_ms_{0};

  // ── Local sensor references ────────────────────────────────────────────
  sensor::Sensor *lux_sensor_{nullptr};
  sensor::Sensor *presence_distance_sensor_{nullptr};
  output::FloatOutput *buzzer_output_{nullptr};

  // ── Buzzer state ───────────────────────────────────────────────────────
  bool buzzer_playing_{false};
  uint32_t buzzer_step_ms_{0};
  int buzzer_step_{0};
  int buzzer_preset_{-1};

  // ── RTTTL-style buzzer presets ─────────────────────────────────────────
  // Each preset is an array of {frequency_hz, duration_ms, pause_ms} triples.
  // Terminated by {0, 0, 0}.
  struct BuzzerNote { uint16_t freq; uint16_t dur; uint16_t pause; };

  static const BuzzerNote *get_buzzer_preset(int index) {
    // Preset 0: notify – 2 short beeps
    static const BuzzerNote p0[] = {
        {1000, 80, 80}, {1000, 80, 0}, {0, 0, 0}};
    // Preset 1: alert – 3 ascending tones
    static const BuzzerNote p1[] = {
        {800, 120, 60}, {1000, 120, 60}, {1200, 120, 0}, {0, 0, 0}};
    // Preset 2: alarm – rapid beeping (6 beeps)
    static const BuzzerNote p2[] = {
        {2000, 50, 50}, {2000, 50, 50}, {2000, 50, 50},
        {2000, 50, 50}, {2000, 50, 50}, {2000, 50, 0}, {0, 0, 0}};
    // Preset 3: chime – ding-dong
    static const BuzzerNote p3[] = {
        {1200, 200, 100}, {900, 300, 0}, {0, 0, 0}};
    // Preset 4: success – ascending scale
    static const BuzzerNote p4[] = {
        {523, 100, 30}, {659, 100, 30}, {784, 100, 30}, {1047, 200, 0}, {0, 0, 0}};
    // Preset 5: error – descending scale
    static const BuzzerNote p5[] = {
        {800, 150, 50}, {600, 150, 50}, {400, 250, 0}, {0, 0, 0}};

    static const BuzzerNote *presets[] = {p0, p1, p2, p3, p4, p5};
    if (index < 0 || index > 5) return p0;
    return presets[index];
  }

  // ── Activate rules ─────────────────────────────────────────────────────
  // Ref: docs/SPEC.md – "Release 3.3"

  /// The activate rule of a profile, or nullptr.
  ActivatePrimitive *activate_rule_(int profile) {
    Primitive *prim = this->profiles_[profile].control_layers[ACTIVATE_SLOT].primitive;
    return prim && prim->type == PRIM_ACTIVATE ? static_cast<ActivatePrimitive *>(prim) : nullptr;
  }

  /// Start the rules whose trigger has happened and end those that are over.
  void evaluate_activations_(uint32_t now) {
    bool changed = false;
    for (int p = 0; p < this->num_profiles_; p++) {
      auto *rule = activate_rule_(p);
      if (!rule || !rule->take_trigger()) continue;
      if (this->blocked_) {  // lost, not postponed
        ESP_LOGD("the_circle", "Activate: rule of profile %d ignored, blocked", p);
        continue;
      }
      changed = true;

      if (rule->stays()) {
        // Nothing to go back to any more
        ESP_LOGI("the_circle", "Activate: %s %s, profile %d stays",
                 rule->ha_entity_id.c_str(), rule->event(), p);
        this->activations_.clear();
        this->base_profile_ = p;
        continue;
      }
      // The last rule started goes on top; if it was in progress, its time restarts
      remove_activation_(p);
      this->activations_.push_back({p, now});
      if (rule->until_back()) {
        ESP_LOGI("the_circle", "Activate: %s %s, profile %d until it changes again",
                 rule->ha_entity_id.c_str(), rule->event(), p);
      } else {
        ESP_LOGI("the_circle", "Activate: %s %s, profile %d for %g s",
                 rule->ha_entity_id.c_str(), rule->event(), p, rule->params[0]);
      }
    }

    for (size_t i = 0; i < this->activations_.size();) {
      const Activation &a = this->activations_[i];
      auto *rule = activate_rule_(a.profile);
      if (rule && (rule->until_back() ? rule->holds() : now - a.started_ms < rule->duration_ms())) {
        i++;
        continue;
      }
      ESP_LOGI("the_circle", "Activate: rule of profile %d over", a.profile);
      this->activations_.erase(this->activations_.begin() + i);
      changed = true;
    }
    if (!changed) return;

    const int wanted = this->activations_.empty() ? this->base_profile_ : this->activations_.back().profile;
    if (wanted != this->current_profile_) show_profile_(wanted);
  }

  /// Forget a rule in progress. Returns whether there was one.
  bool remove_activation_(int profile) {
    for (size_t i = 0; i < this->activations_.size(); i++) {
      if (this->activations_[i].profile != profile) continue;
      this->activations_.erase(this->activations_.begin() + i);
      return true;
    }
    return false;
  }

  /// End a rule in progress because it is being changed or removed.
  void cancel_activation_(int profile) {
    if (!remove_activation_(profile)) return;
    ESP_LOGI("the_circle", "Activate: rule of profile %d cancelled", profile);
    const int wanted = this->activations_.empty() ? this->base_profile_ : this->activations_.back().profile;
    if (wanted != this->current_profile_) show_profile_(wanted);
  }

  /**
   * Inject local sensor values into control primitives of the active profile.
   * - LUX_GATE reads from BH1750 sensor
   * - MMWAVE_GATE reads from LD2410 detection_distance sensor
   */
  void inject_sensor_values_(Profile &profile) {
    for (int c = 0; c < MAX_CONTROL_LAYERS; c++) {
      auto &cl = profile.control_layers[c];
      if (!cl.enabled || !cl.primitive) continue;

      if (cl.primitive->type == PRIM_LUX_GATE && this->lux_sensor_) {
        cl.primitive->ha_value = this->lux_sensor_->state;
      }
      else if (cl.primitive->type == PRIM_MMWAVE_GATE && this->presence_distance_sensor_) {
        cl.primitive->ha_value = this->presence_distance_sensor_->state;
      }
    }
  }

  /**
   * Evaluate trigger control primitives (buzzer).
   * If a buzzer trigger fires, start playing the preset sound.
   */
  void evaluate_triggers_(Profile &profile, uint32_t now) {
    // Check buzzer triggers
    for (int c = 0; c < MAX_CONTROL_LAYERS; c++) {
      auto &cl = profile.control_layers[c];
      if (!cl.enabled || !cl.primitive) continue;
      if (cl.primitive->type != PRIM_BUZZER) continue;

      if (cl.primitive->evaluate_trigger(now) && !this->blocked_) {
        auto *bp = static_cast<BuzzerPrimitive *>(cl.primitive);
        start_buzzer_preset_(bp->get_sound_preset(), now);
      }
    }

    // Continue playing buzzer if active
    if (this->buzzer_playing_) {
      play_buzzer_step_(now);
    }
  }

  /**
   * Start playing a buzzer preset.
   */
  void start_buzzer_preset_(int preset, uint32_t now) {
    this->buzzer_preset_ = preset;
    this->buzzer_step_ = 0;
    this->buzzer_step_ms_ = now;
    this->buzzer_playing_ = true;
    ESP_LOGD("the_circle", "Buzzer: playing preset %d", preset);
  }

  /**
   * Step through the buzzer preset sequence.
   * Uses the LEDC output to generate tones at specified frequencies.
   */
  void play_buzzer_step_(uint32_t now) {
    if (!this->buzzer_output_) {
      this->buzzer_playing_ = false;
      return;
    }

    const BuzzerNote *notes = get_buzzer_preset(this->buzzer_preset_);
    const BuzzerNote &note = notes[this->buzzer_step_];

    // End of sequence
    if (note.freq == 0 && note.dur == 0) {
      this->buzzer_output_->set_level(0.0f);
      this->buzzer_playing_ = false;
      return;
    }

    uint32_t elapsed = now - this->buzzer_step_ms_;

    if (elapsed < note.dur) {
      // Playing tone
      // ESPHome LEDC: set_level for volume, frequency is set separately
      // We approximate by using set_level > 0 for on
      this->buzzer_output_->set_level(0.5f);
    } else if (elapsed < note.dur + note.pause) {
      // In pause between notes
      this->buzzer_output_->set_level(0.0f);
    } else {
      // Move to next note
      this->buzzer_step_++;
      this->buzzer_step_ms_ = now;
    }
  }

  // ══════════════════════════════════════════════════════════════════════
  // HA Service handlers
  // ══════════════════════════════════════════════════════════════════════

  /**
   * Configure a layer with a primitive type and parameters.
   * Ref: service the_circle.configure_layer
   *
   * This is the main configuration entry point. It:
   *   1. Creates the appropriate Primitive subclass
   *   2. Sets its color, params, intensity
   *   3. Optionally binds to an HA entity
   */
  void on_configure_layer(int32_t profile, int32_t strip, int32_t layer, int32_t type,
                          int32_t color_r, int32_t color_g, int32_t color_b,
                          float param0, float param1,
                          float param2, float param3,
                          std::string entity_id,
                          float value_min, float value_max,
                          int32_t intensity) {
    if (!validate_indices(profile, strip, layer)) return;

    // Remove any existing bindings for this layer before reconfiguring
    remove_bindings_for(profile, strip, layer);

    // Create primitive by type
    auto prim_type = static_cast<PrimitiveType>(type);
    Primitive *prim = create_primitive(prim_type);
    if (!prim) {
      ESP_LOGW("the_circle", "Unknown primitive type %d", (int) type);
      return;
    }

    // Set primary color
    prim->colors[0] = Color(color_r, color_g, color_b);
    // Set params
    prim->params[0] = param0;
    prim->params[1] = param1;
    prim->params[2] = param2;
    prim->params[3] = param3;
    // Set intensity
    prim->intensity =
        (uint8_t) std::min<int32_t>(255, std::max<int32_t>(0, intensity));

    warn_corrected_params(*prim, profile, strip, layer);
    if (entity_id.empty() && needs_entity(*prim)) {
      ESP_LOGW("the_circle", "P%d S%d L%d: type %d needs an entity",
               (int) profile, (int) strip, (int) layer, (int) type);
    }

    // Install into profile (transfers ownership, deletes old primitive)
    this->profiles_[profile].set_layer(strip, layer, prim);

    // HA entity binding (coordinate-based, after primitive is installed)
    if (!entity_id.empty()) {
      prim->ha_entity_id = entity_id;
      prim->value_map_min = value_min;
      prim->value_map_max = value_max;
      prim->ha_bound = true;
      subscribe_to_entity(profile, strip, layer, entity_id);
    }

    ESP_LOGI("the_circle", "Configured P%d S%d L%d: type=%d entity=%s",
             (int) profile, (int) strip, (int) layer, (int) type, entity_id.c_str());
    notify_changed_();
  }

  /**
   * Set a specific color slot on a layer.
   * Ref: service the_circle.set_layer_color
   */
  void on_set_layer_color(int32_t profile, int32_t strip, int32_t layer,
                          int32_t color_index, int32_t r, int32_t g, int32_t b) {
    if (!validate_indices(profile, strip, layer)) return;
    if (color_index < 0 || color_index >= MAX_COLORS) return;

    auto &ly = this->profiles_[profile].layers[strip][layer];
    if (ly.primitive) {
      ly.primitive->colors[color_index] = Color(r, g, b);
      notify_changed_();
    }
  }

  /**
   * Configure threshold modifier on a layer.
   * Ref: service the_circle.set_threshold
   */
  void on_set_threshold(int32_t profile, int32_t strip, int32_t layer,
                        int32_t enabled, float threshold1, float threshold2,
                        int32_t r0, int32_t g0, int32_t b0,
                        int32_t r1, int32_t g1, int32_t b1,
                        int32_t r2, int32_t g2, int32_t b2) {
    if (!validate_indices(profile, strip, layer)) return;

    auto &ly = this->profiles_[profile].layers[strip][layer];
    if (!ly.primitive) return;

    ly.primitive->threshold.enabled = (enabled != 0);
    ly.primitive->threshold.threshold1 = threshold1;
    ly.primitive->threshold.threshold2 = threshold2;
    ly.primitive->threshold.colors[0] = Color(r0, g0, b0);
    ly.primitive->threshold.colors[1] = Color(r1, g1, b1);
    ly.primitive->threshold.colors[2] = Color(r2, g2, b2);
    notify_changed_();
  }

  /**
   * Clear (remove) a layer.
   * Ref: service the_circle.clear_layer
   */
  void on_clear_layer(int32_t profile, int32_t strip, int32_t layer) {
    if (!validate_indices(profile, strip, layer)) return;
    // Remove bindings before clearing the layer
    remove_bindings_for(profile, strip, layer);
    this->profiles_[profile].clear_layer(strip, layer);
    ESP_LOGI("the_circle", "Cleared P%d S%d L%d", (int) profile, (int) strip, (int) layer);
    notify_changed_();
  }

  /**
   * Bind (or rebind) an HA entity to an existing layer.
   * Ref: service the_circle.bind_entity
   */
  void on_bind_entity(int32_t profile, int32_t strip, int32_t layer,
                      std::string entity_id,
                      float value_min, float value_max) {
    if (!validate_indices(profile, strip, layer)) return;

    auto &ly = this->profiles_[profile].layers[strip][layer];
    if (!ly.primitive) {
      ESP_LOGW("the_circle", "No primitive at P%d S%d L%d", (int) profile, (int) strip, (int) layer);
      return;
    }

    // Remove old bindings for this layer
    remove_bindings_for(profile, strip, layer);

    ly.primitive->ha_entity_id = entity_id;
    ly.primitive->value_map_min = value_min;
    ly.primitive->value_map_max = value_max;
    ly.primitive->ha_bound = !entity_id.empty();

    if (ly.primitive->ha_bound) {
      subscribe_to_entity(profile, strip, layer, entity_id);
    }

    ESP_LOGI("the_circle", "Bound P%d S%d L%d -> %s [%.1f, %.1f]",
             (int) profile, (int) strip, (int) layer, entity_id.c_str(), value_min, value_max);
    notify_changed_();
  }

  /**
   * Save all profiles to flash, a slot at a time from loop().
   * Ref: service the_circle.save_profiles
   * Ref: F5 – NVS persistence via storage.h
   */
  void on_save_profiles() {
    this->storage_.start_save();
  }

  /**
   * Service wrappers for next/prev profile cycling.
   * Ref: touch left/right handlers, service the_circle.next_profile / prev_profile
   */
  void on_next_profile_svc() { this->next_profile(); }
  void on_prev_profile_svc() { this->prev_profile(); }

  /**
   * Rename a profile.
   * Ref: service the_circle.rename_profile
   */
  void on_rename_profile(int32_t profile, std::string name) {
    if (profile < 0 || profile >= this->num_profiles_) return;
    this->profiles_[profile].set_name(name.c_str());
    ESP_LOGI("the_circle", "Profile %d renamed to: %s", (int) profile, name.c_str());
    notify_changed_();
  }

  // ══════════════════════════════════════════════════════════════════════
  // JSON export service handlers
  // ══════════════════════════════════════════════════════════════════════

  /**
   * Service handler: export a specific profile's config.
   * Publishes to profile_config_sensor_: the whole JSON if it fits in a Home
   * Assistant state (255 characters), otherwise only {"p":0,"rev":12}. The full
   * JSON is always available through export_profile().
   *
   * JSON format (compact, only non-empty layers):
   * {"p":0,"n":"Clock","a":1,"s":[
   *   {"i":0,"l":[
   *     {"i":0,"t":1,"c":[[255,0,0]],"p":[0,3,0,0],"int":200,
   *      "eid":"sensor.x","vx":360,"hv":90,
   *      "th":{"on":1,"t1":33,"t2":66,"c":[[0,255,0],[255,255,0],[255,0,0]]}}
   *   ]}
   * ]}
   */
  void on_get_profile_config(int32_t profile) {
    if (profile < 0 || profile >= this->num_profiles_) {
      ESP_LOGW("the_circle", "get_profile_config: invalid index %d", (int)profile);
      return;
    }
    if (!this->profile_config_sensor_) return;

    std::string json = serialize_profile_(profile);
    if (json.size() > MAX_HA_STATE_LEN) {
      json = "{\"p\":" + std::to_string(profile) + ",\"rev\":" + std::to_string(this->revision_) + "}";
    }
    this->profile_config_sensor_->publish_state(json);
    ESP_LOGD("the_circle", "Published profile %d config (%d bytes)", (int)profile, (int)json.size());
  }

  /**
   * Service handler: refresh the profiles overview list.
   * Publishes to profiles_list_sensor_.
   */
  void on_refresh_profiles_list() {
    notify_changed_();
  }

  /**
   * Configure a control layer on a profile.
   * @param profile  Profile index
   * @param slot     0=buzzer, 1=lux_gate, 2=mmwave_gate, 3=ha_presence_gate, 4=activate
   * @param type     Primitive type (14–17, 26)
   * @param param0   Main parameter (sound preset / lux threshold / distance)
   * @param entity_id  HA entity for buzzer and ha_presence_gate
   *
   * Ref: service the_circle.configure_control_layer
   */
  void on_configure_control_layer(int32_t profile, int32_t slot, int32_t type,
                                   float param0, std::string entity_id) {
    configure_control_(profile, slot, type, param0, 0.0f, entity_id);
  }

  /**
   * Configure the rule that shows a profile.
   * @param profile    Profile index
   * @param trigger    0 = the entity turns on, 1 = turns off, 2 = changes
   * @param seconds    Time shown; 0 = it stays, -1 = until the entity changes again
   * @param entity_id  HA entity with the states on and off
   *
   * Ref: service the_circle.configure_activate_rule, docs/SPEC.md – "Release 3.4"
   */
  void on_configure_activate_rule(int32_t profile, int32_t trigger, float seconds, std::string entity_id) {
    configure_control_(profile, ACTIVATE_SLOT, PRIM_ACTIVATE, seconds, (float) trigger, entity_id);
  }

  /// Install a rule, for the two actions above.
  void configure_control_(int32_t profile, int32_t slot, int32_t type, float param0, float param1,
                          const std::string &entity_id) {
    if (profile < 0 || profile >= this->num_profiles_) return;
    if (slot < 0 || slot >= MAX_CONTROL_LAYERS) return;

    auto prim_type = static_cast<PrimitiveType>(type);
    Primitive *prim = create_primitive(prim_type);
    if (!prim || !prim->is_control()) {
      ESP_LOGW("the_circle", "Type %d is not a control primitive", (int)type);
      if (prim) delete prim;
      return;
    }

    // The activate rule has its own slot, and nothing else goes there
    if ((prim_type == PRIM_ACTIVATE) != (slot == ACTIVATE_SLOT)) {
      ESP_LOGW("the_circle", "Type %d does not go in slot %d (type %d is for slot %d only)",
               (int) type, (int) slot, (int) PRIM_ACTIVATE, ACTIVATE_SLOT);
      delete prim;
      return;
    }

    prim->params[0] = param0;
    prim->params[1] = param1;
    warn_corrected_params(*prim, profile, -1, slot);
    if (entity_id.empty() && needs_entity(*prim)) {
      ESP_LOGW("the_circle", "Control layer P%d C%d: type %d needs an entity",
               (int) profile, (int) slot, (int) type);
    }

    // Drop the binding of the rule being replaced
    remove_bindings_for(profile, -1, slot);
    if (slot == ACTIVATE_SLOT) cancel_activation_(profile);

    // Installed before the binding, so that a state already known reaches it
    this->profiles_[profile].set_control_layer(slot, prim);

    // HA binding for buzzer, ha_presence_gate and activate
    if (!entity_id.empty()) {
      prim->ha_entity_id = entity_id;
      prim->ha_bound = true;
      prim->value_map_min = 0.0f;
      prim->value_map_max = 1.0f;
      // Use special coordinates: strip=-1 signals control layer
      subscribe_to_entity(profile, -1, slot, entity_id);
    }

    ESP_LOGI("the_circle", "Control layer P%d C%d: type=%d param0=%.1f param1=%.0f entity=%s",
             (int)profile, (int)slot, (int)type, prim->params[0], prim->params[1], entity_id.c_str());
    notify_changed_();
  }

  /**
   * Clear a control layer.
   * Ref: service the_circle.clear_control_layer
   */
  void on_clear_control_layer(int32_t profile, int32_t slot) {
    if (profile < 0 || profile >= this->num_profiles_) return;
    if (slot < 0 || slot >= MAX_CONTROL_LAYERS) return;
    remove_bindings_for(profile, -1, slot);
    if (slot == ACTIVATE_SLOT) cancel_activation_(profile);
    this->profiles_[profile].clear_control_layer(slot);
    ESP_LOGI("the_circle", "Cleared control layer P%d C%d", (int)profile, (int)slot);
    notify_changed_();
  }

  // ══════════════════════════════════════════════════════════════════════
  // Helpers
  // ══════════════════════════════════════════════════════════════════════

 public:
  /**
   * Limit the parameters of a new primitive (types 18+) and say so in the log.
   * Ref: docs/SPEC.md – "Rules for all primitives"
   */
  static void warn_corrected_params(Primitive &prim, int profile, int strip, int layer) {
    const uint8_t corrected = limit_params(prim);
    for (int i = 0; i < 4; i++) {
      if (corrected & (1 << i)) {
        ESP_LOGW("the_circle", "P%d S%d L%d: param%d out of range, set to %g",
                 profile, strip, layer, i, prim.params[i]);
      }
    }
  }

 private:
  /**
   * Validate profile/strip/layer indices.
   */
  bool validate_indices(int profile, int strip, int layer) {
    if (profile < 0 || profile >= this->num_profiles_ ||
        strip < 0 || strip >= MAX_STRIPS ||
        layer < 0 || layer >= this->layers_per_strip_) {
      ESP_LOGW("the_circle", "Invalid indices: P%d S%d L%d", profile, strip, layer);
      return false;
    }
    return true;
  }

  /**
   * Re-subscribe to all HA entities found in loaded profiles.
   * Called after loading to restore dynamic bindings.
   *
   * Scans all profiles/strips/layers for ha_bound primitives and
   * creates coordinate-based bindings + HA subscriptions.
   *
   * Ref: F4 binding system + F5 persistence
   */
  void resubscribe_all_entities_() {
    int count = 0;
    for (int p = 0; p < this->num_profiles_; p++) {
      for (int s = 0; s < MAX_STRIPS; s++) {
        for (int l = 0; l < MAX_LAYERS_DEFAULT; l++) {
          auto &ly = this->profiles_[p].layers[s][l];
          if (!ly.enabled || !ly.primitive) continue;
          if (!ly.primitive->ha_bound) continue;
          if (ly.primitive->ha_entity_id.empty()) continue;

          subscribe_to_entity(p, s, l, ly.primitive->ha_entity_id);
          count++;
        }
      }
      // Control layers (buzzer, HA presence gate, activate): strip = -1, layer = slot
      for (int c = 0; c < MAX_CONTROL_LAYERS; c++) {
        auto &cl = this->profiles_[p].control_layers[c];
        if (!cl.enabled || !cl.primitive) continue;
        if (!cl.primitive->ha_bound || cl.primitive->ha_entity_id.empty()) continue;

        subscribe_to_entity(p, -1, c, cl.primitive->ha_entity_id);
        count++;
      }
    }
    ESP_LOGI("the_circle", "Re-subscribed %d HA entity bindings", count);
  }

  // ══════════════════════════════════════════════════════════════════════
  // F4: HA Entity Binding System
  // ══════════════════════════════════════════════════════════════════════
  //
  // Design:
  //   Bindings are stored as coordinate-based references (profile/strip/layer),
  //   NOT raw Primitive pointers. This solves lifetime issues when layers are
  //   reconfigured (new Primitive replaces old one).
  //
  //   Subscriptions to HA are deduplicated: we only call
  //   subscribe_homeassistant_state() once per unique entity_id. The callback
  //   fans out to all bindings for that entity.
  //
  //   String states (e.g. "home"/"not_home") are mapped to float via a
  //   configurable string→value map, or via a built-in default map.
  //
  // Ref: CustomAPIDevice::subscribe_homeassistant_state()
  //   https://esphome.io/components/api/ (homeassistant_states)

  /**
   * Coordinate-based binding: which profile/strip/layer listens to which entity.
   */
  struct EntityBinding {
    std::string entity_id;
    int profile;
    int strip;
    int layer;
  };

  /**
   * Entities we have already subscribed to, to avoid duplicate
   * subscribe_homeassistant_state() calls (ESPHome does not deduplicate
   * internally), each with its last state: Home Assistant sends a state only
   * when it changes, so a layer configured later gets it from here.
   */
  struct Subscription {
    std::string entity_id;
    std::string state;
    bool received;
  };
  std::vector<Subscription> subscribed_entities_;

  /**
   * All active bindings (coordinate-based).
   */
  std::vector<EntityBinding> bindings_;

  /**
   * Built-in string→float mappings for common non-numeric HA states.
   * Used when the entity state cannot be parsed as a float.
   *
   * Ref: Spec – entities like person.* return "home"/"not_home"
   */
  static float map_string_state(const std::string &state) {
    // ── Presence / person states ──
    if (state == "home")      return 1.0f;
    if (state == "not_home")  return 0.0f;
    // ── Binary on/off ──
    if (state == "on")        return 1.0f;
    if (state == "off")       return 0.0f;
    // ── Boolean ──
    if (state == "true")      return 1.0f;
    if (state == "false")     return 0.0f;
    // ── Availability ──
    if (state == "unavailable" || state == "unknown") return -1.0f;
    // ── Lock states ──
    if (state == "locked")    return 1.0f;
    if (state == "unlocked")  return 0.0f;
    // ── Cover states ──
    if (state == "open")      return 1.0f;
    if (state == "closed")    return 0.0f;
    if (state == "opening")   return 0.5f;
    if (state == "closing")   return 0.5f;
    // ── Alarm states ──
    if (state == "disarmed")  return 0.0f;
    if (state == "armed_home") return 0.5f;
    if (state == "armed_away") return 1.0f;
    if (state == "triggered") return 2.0f;
    // ── HVAC modes ──
    if (state == "heat")      return 1.0f;
    if (state == "cool")      return 2.0f;
    if (state == "auto")      return 3.0f;
    if (state == "idle")      return 0.0f;
    // ── Fallback: unparseable string ──
    return 0.0f;
  }

  /**
   * Subscribe to an HA entity state for a specific layer.
   * Coordinate-based: bindings reference (profile, strip, layer),
   * so they remain valid even when the Primitive is replaced.
   *
   * Deduplicates: only subscribes once per unique entity_id.
   */
  void subscribe_to_entity(int profile, int strip, int layer,
                           const std::string &entity_id) {
    // Add binding (coordinate-based)
    EntityBinding binding;
    binding.entity_id = entity_id;
    binding.profile = profile;
    binding.strip = strip;
    binding.layer = layer;
    this->bindings_.push_back(binding);

    // Subscribe only if we haven't already for this entity_id
    bool already_subscribed = false;
    for (const auto &sub : this->subscribed_entities_) {
      if (sub.entity_id == entity_id) {
        already_subscribed = true;
        Primitive *prim = bound_primitive_(binding);
        // Not for a buzzer: it must not sound because it was configured
        if (sub.received && prim && prim->type != PRIM_BUZZER) {
          bool valid;
          float value = parse_state_(sub.state, valid);
          prim->on_state(sub.state, value, valid, millis());
        }
        break;
      }
    }

    if (!already_subscribed) {
      subscribe_homeassistant_state(
          &TheCircleComponent::on_ha_state_changed_,
          entity_id);
      this->subscribed_entities_.push_back({entity_id, "", false});
      ESP_LOGD("the_circle", "Subscribed to HA entity: %s", entity_id.c_str());
    }
  }

  /**
   * Remove all bindings for a specific layer.
   * Called when a layer is cleared or reconfigured.
   */
  void remove_bindings_for(int profile, int strip, int layer) {
    bindings_.erase(
        std::remove_if(bindings_.begin(), bindings_.end(),
                       [profile, strip, layer](const EntityBinding &b) {
                         return b.profile == profile &&
                                b.strip == strip &&
                                b.layer == layer;
                       }),
        bindings_.end());
    // Note: we do NOT unsubscribe from the HA entity because
    // other layers may still use it, and ESPHome doesn't support
    // unsubscribe. Orphaned subscriptions are harmless (callback
    // finds no matching binding and does nothing).
  }

  /**
   * HA state change callback.
   * Dispatches to all primitives bound to this entity via coordinates.
   *
   * Handles both numeric and string states:
   *   - Tries std::stof first (covers sensors, numbers, percentages)
   *   - Falls back to map_string_state() for non-numeric (person, binary_sensor, etc.)
   *
   * Ref: subscribe_homeassistant_state callback: (std::string entity_id, std::string state)
   */
  // Callback stato HA – firma moderna (const std::string &, StringRef).
  // Migrata dalla vecchia (std::string, std::string) deprecata (rimozione
  // 2027.1.0). StringRef è null-terminated: .c_str() è sicuro; supporta ==
  // e .empty(). Ref: custom_api_device.h (overload StringRef).
  void on_ha_state_changed_(const std::string &entity_id, StringRef state) {
    const std::string state_str(state.c_str());
    bool valid;
    const float val = parse_state_(state_str, valid);
    const uint32_t now = millis();

    ESP_LOGD("the_circle", "HA state: %s = %s → %.2f",
             entity_id.c_str(), state.c_str(), val);

    for (auto &sub : this->subscribed_entities_) {
      if (sub.entity_id != entity_id) continue;
      sub.state = state_str;
      sub.received = true;
    }

    // Fan out to all bound primitives, whatever profile is shown
    for (const auto &b : this->bindings_) {
      if (b.entity_id != entity_id) continue;
      Primitive *prim = bound_primitive_(b);
      if (prim) prim->on_state(state_str, val, valid, now);
    }
  }

  /**
   * A Home Assistant state as a number: numeric first, then map_string_state().
   * @param valid  Set to false for unavailable and unknown (the result is -1)
   */
  static float parse_state_(const std::string &state, bool &valid) {
    valid = state != "unavailable" && state != "unknown";
    if (!valid) return -1.0f;
    char *end = nullptr;
    const float numeric = strtof(state.c_str(), &end);
    if (end != state.c_str() && (*end == '\0' || *end == ' ')) return numeric;
    return map_string_state(state);
  }

  /// The primitive at the coordinates of a binding, or nullptr.
  Primitive *bound_primitive_(const EntityBinding &b) {
    if (b.profile < 0 || b.profile >= this->num_profiles_) return nullptr;
    Layer *layer = nullptr;
    if (b.strip == -1) {
      // Control layer: strip = -1, layer = slot
      if (b.layer >= 0 && b.layer < MAX_CONTROL_LAYERS)
        layer = &this->profiles_[b.profile].control_layers[b.layer];
    } else if (b.strip >= 0 && b.strip < MAX_STRIPS && b.layer >= 0 && b.layer < this->layers_per_strip_) {
      layer = &this->profiles_[b.profile].layers[b.strip][b.layer];
    }
    return layer && layer->enabled ? layer->primitive : nullptr;
  }

  // ══════════════════════════════════════════════════════════════════════
  // JSON export text sensors + serialization
  // ══════════════════════════════════════════════════════════════════════

  text_sensor::TextSensor *profiles_list_sensor_{nullptr};
  text_sensor::TextSensor *profile_config_sensor_{nullptr};

  /// Longest state Home Assistant accepts.
  static constexpr size_t MAX_HA_STATE_LEN = 255;

  std::function<void(int)> on_profile_changed_{nullptr};
  uint32_t revision_{0};

  /**
   * Tell Home Assistant that profiles changed.
   * Publishes {"active":1,"rev":12} on the profiles list sensor: short enough
   * for a state, and always different, so a card knows when to read again.
   */
  void notify_changed_() {
    this->revision_++;
    if (!this->profiles_list_sensor_) return;
    this->profiles_list_sensor_->publish_state(
        "{\"active\":" + std::to_string(this->current_profile_) +
        ",\"rev\":" + std::to_string(this->revision_) + "}");
  }

  /**
   * Serialize the profiles overview.
   */
  std::string serialize_profiles_list_() {
    std::string json = "{\"active\":";
    json += std::to_string(this->current_profile_);
    json += ",\"count\":";
    json += std::to_string(this->num_profiles_);
    json += ",\"layers\":";  // per strip, since v3.0
    json += std::to_string(this->layers_per_strip_);
    json += ",\"types\":";  // highest type, since v3.1
    json += std::to_string(PRIM_MAX - 1);
    json += ",\"triggers\":3";  // ways to start an activate rule, since v3.4
    json += ",\"leds\":[";
    for (int s = 0; s < MAX_STRIPS; s++) {
      if (s > 0) json += ",";
      json += std::to_string(this->num_leds_[s]);
    }
    json += "],\"profiles\":[";
    for (int p = 0; p < this->num_profiles_; p++) {
      if (p > 0) json += ",";
      json += "{\"i\":";
      json += std::to_string(p);
      json += ",\"n\":\"";
      json += escape_json_(this->profiles_[p].name);
      json += "\"}";
    }
    json += "]}";
    return json;
  }

  /**
   * Serialize a single profile to compact JSON.
   * Only includes strips and layers in use, to save space.
   */
  std::string serialize_profile_(int p) {
    auto &prof = this->profiles_[p];
    std::string json = "{\"p\":";
    json += std::to_string(p);
    json += ",\"n\":\"";
    json += escape_json_(prof.name);
    json += "\",\"s\":[";

    bool first_strip = true;
    for (int s = 0; s < MAX_STRIPS; s++) {
      if (prof.layer_count[s] == 0) continue;
      if (!first_strip) json += ",";
      first_strip = false;
      json += "{\"i\":";
      json += std::to_string(s);
      json += ",\"l\":[";

      bool first_layer = true;
      for (int l = 0; l < this->layers_per_strip_; l++) {
        auto &ly = prof.layers[s][l];
        if (!ly.enabled || !ly.primitive) continue;

        if (!first_layer) json += ",";
        first_layer = false;

        json += serialize_layer_(l, ly.primitive);
      }
      json += "]}";
    }

    // Control layers (buzzer and gates): "i" is the slot
    json += "],\"cl\":[";
    bool first_control = true;
    for (int c = 0; c < MAX_CONTROL_LAYERS; c++) {
      auto &cl = prof.control_layers[c];
      if (!cl.enabled || !cl.primitive) continue;
      if (!first_control) json += ",";
      first_control = false;
      json += serialize_layer_(c, cl.primitive);
    }
    json += "]}";
    return json;
  }

  /**
   * Serialize a single layer/primitive to JSON.
   * What has its default value is left out: int 255, vn 0, vx 100, hv 0,
   * thresholds off, black colors after the first.
   * Ref: docs/SPEC.md – "Data for the card"
   */
  std::string serialize_layer_(int layer_idx, const Primitive *prim) {
    std::string json = "{\"i\":";
    json += std::to_string(layer_idx);
    json += ",\"t\":";
    json += std::to_string(prim->type);

    // Colors: [[r,g,b],...], without the black ones at the end
    int colors = MAX_COLORS;
    while (colors > 1 && is_black_(prim->colors[colors - 1])) colors--;
    json += ",\"c\":";
    json += serialize_colors_(prim->colors, colors);

    // Params: [p0,p1,p2,p3], and the others only if used
    int params = 8;
    while (params > 4 && prim->params[params - 1] == 0.0f) params--;
    json += ",\"p\":[";
    for (int i = 0; i < params; i++) {
      if (i > 0) json += ",";
      json += to_string_compact_(prim->params[i]);
    }
    json += "]";

    if (prim->intensity != 255) json += ",\"int\":" + std::to_string(prim->intensity);

    // HA binding
    if (prim->ha_bound && !prim->ha_entity_id.empty()) {
      json += ",\"eid\":\"";
      json += escape_json_(prim->ha_entity_id);
      json += "\"";
      if (prim->value_map_min != 0.0f) json += ",\"vn\":" + to_string_compact_(prim->value_map_min);
      if (prim->value_map_max != 100.0f) json += ",\"vx\":" + to_string_compact_(prim->value_map_max);
      if (prim->ha_value != 0.0f) json += ",\"hv\":" + to_string_compact_(prim->ha_value);
    }

    // Threshold
    if (prim->threshold.enabled) {
      json += ",\"th\":{\"on\":1,\"t1\":";
      json += to_string_compact_(prim->threshold.threshold1);
      json += ",\"t2\":";
      json += to_string_compact_(prim->threshold.threshold2);
      json += ",\"c\":";
      json += serialize_colors_(prim->threshold.colors, 3);
      json += "}";
    }
    json += "}";
    return json;
  }

  static bool is_black_(const Color &c) { return c.r == 0 && c.g == 0 && c.b == 0; }

  /// [[r,g,b],[r,g,b]]
  static std::string serialize_colors_(const Color *colors, int count) {
    std::string json = "[";
    for (int i = 0; i < count; i++) {
      if (i > 0) json += ",";
      json += "[" + std::to_string(colors[i].r) + "," + std::to_string(colors[i].g) + "," +
              std::to_string(colors[i].b) + "]";
    }
    return json + "]";
  }

  /**
   * Escape a string for JSON (handles quotes and backslashes).
   */
  static std::string escape_json_(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
      if (c == '"') out += "\\\"";
      else if (c == '\\') out += "\\\\";
      else out += c;
    }
    return out;
  }

  static std::string escape_json_(const char *s) {
    return escape_json_(std::string(s));
  }

  /**
   * Float to compact string (no trailing zeros).
   */
  static std::string to_string_compact_(float v) {
    if (!std::isfinite(v)) return "0";  // NaN and infinity are not valid JSON
    if (v == (int)v) return std::to_string((int)v);
    char buf[48];
    snprintf(buf, sizeof(buf), "%.3f", v);  // 3 decimals: fractions such as 0.05 survive
    return std::string(buf);
  }
};

}  // namespace the_circle
}  // namespace esphome
