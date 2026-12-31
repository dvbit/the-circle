// Tests of the profile storage, run on a computer:
//   g++ -std=gnu++20 -Itests/stubs -Icomponents/the_circle tests/test_storage.cpp -o /tmp/t && /tmp/t
// With an argument, the flash is first filled from a file written by another
// version of the component (list of: key, size, bytes).
#include "storage.h"
#include <cstdio>
#include <fstream>

namespace esphome { Flash flash; Preferences prefs; Preferences *global_preferences = &prefs; }
using namespace esphome;
using namespace esphome::the_circle;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #cond); } } while (0)

static const int N = MAX_PROFILES_DEFAULT;

// A layer whose content depends on its position
static Primitive *sample(int p, int s, int l) {
  Primitive *prim = create_primitive((PrimitiveType) (1 + (p + s + l) % 13));
  prim->params[0] = p * 100 + s * 10 + l;
  prim->params[3] = 0.5f;
  prim->colors[1] = Color(p, s, l);
  prim->intensity = 100 + l;
  prim->ha_entity_id = "sensor.p" + std::to_string(p) + "_" + std::to_string(s) + std::to_string(l);
  prim->ha_bound = true;
  prim->value_map_max = 360;
  prim->threshold.enabled = l % 2;
  prim->threshold.threshold1 = l;
  return prim;
}

static bool same(const Primitive *a, const Primitive *b) {
  LayerData x, y;
  primitive_to_layer_data(a, x);
  primitive_to_layer_data(b, y);
  return memcmp(&x, &y, sizeof(x)) == 0;
}

static int save(ProfileStorage &st, Profile *pr, int active) {
  const int before = flash.writes;
  st.start_save();
  while (st.is_saving()) {
    const int w = flash.writes;
    st.step(pr, N, active);
    CHECK(flash.writes - w <= 1);  // at most one write per frame
  }
  CHECK(flash.pending.empty());
  return flash.writes - before;
}

int main(int argc, char **argv) {
  int active = 0;
  if (argc > 1) {  // profiles written by 2.2
    std::ifstream in(argv[1], std::ios::binary);
    uint32_t key, len;
    while (in.read((char *) &key, 4) && in.read((char *) &len, 4)) {
      std::vector<uint8_t> d(len);
      in.read((char *) d.data(), len);
      flash.stored[key] = d;
    }
    CHECK(!flash.stored.empty());
    static Profile old[N];
    static ProfileStorage st;
    CHECK(st.load(old, N, active));
    CHECK(active == 6);
    for (int p = 0; p < N; p++) {
      CHECK(std::string(old[p].name) == "Old " + std::to_string(p));
      for (int s = 0; s < MAX_STRIPS; s++)
        for (int l = 0; l < MAX_LAYERS_DEFAULT; l++) {
          Primitive *want = (l < 6 && (p + s + l) % 3) ? sample(p, s, l) : nullptr;
          CHECK(same(old[p].layers[s][l].primitive, want));
          delete want;
        }
      CHECK(old[p].control_layers[1].primitive && old[p].control_layers[1].primitive->params[0] == 40 + p);
    }
    CHECK(save(st, old, active) == 0);  // nothing changed: the flash is not used
    flash = Flash();
  }

  // Every slot gets its own key
  {
    std::map<uint32_t, int> keys;
    keys[storage_hash(0)]++;
    for (int p = 0; p < N; p++) {
      keys[storage_hash(1 + p)]++;
      for (int s = 0; s < MAX_STRIPS; s++) for (int l = 0; l < MAX_LAYERS_DEFAULT; l++) keys[layer_hash(p, s, l)]++;
      for (int c = 0; c < MAX_CONTROL_LAYERS; c++) keys[control_layer_hash(p, c)]++;
    }
    CHECK(keys.size() == 1 + 10 + 300 + 50);
  }

  // Empty flash, then everything full, then a restart
  static Profile a[N], b[N], c[N];
  static ProfileStorage sa, sb, sc;
  CHECK(!sa.load(a, N, active));
  for (int p = 0; p < N; p++) {
    a[p].set_name(("Name " + std::to_string(p)).c_str());
    for (int s = 0; s < MAX_STRIPS; s++) for (int l = 0; l < MAX_LAYERS_DEFAULT; l++) a[p].set_layer(s, l, sample(p, s, l));
    a[p].set_control_layer(0, create_primitive(PRIM_BUZZER));
    a[p].set_control_layer(4, create_primitive(PRIM_ACTIVATE));
    a[p].control_layers[4].primitive->params[0] = -1;
    a[p].control_layers[4].primitive->params[1] = p % 2;
  }
  CHECK(save(sa, a, 3) == 1 + 10 + 300 + 20);
  CHECK(flash.max_pending == 1);  // never more than one slot waiting in RAM
  CHECK(sb.load(b, N, active));
  CHECK(active == 3);
  for (int p = 0; p < N; p++) {
    CHECK(!strcmp(a[p].name, b[p].name));
    for (int s = 0; s < MAX_STRIPS; s++) for (int l = 0; l < MAX_LAYERS_DEFAULT; l++)
      CHECK(same(a[p].layers[s][l].primitive, b[p].layers[s][l].primitive));
    CHECK(b[p].control_layers[0].primitive != nullptr);
    CHECK(same(a[p].control_layers[4].primitive, b[p].control_layers[4].primitive));
  }

  // 20 saves in a row, each with one change: one write each, nothing accumulates
  const int objects = flash.objects;
  for (int i = 0; i < 20; i++) {
    b[7].layers[1][9].primitive->params[1] = 1000 + i;
    CHECK(save(sb, b, 3) == 1);
  }
  CHECK(flash.objects == objects + 1);

  // Keys of v2.2 for the first four rules
  CHECK(control_layer_hash(2, 3) == storage_hash(411) && control_layer_hash(9, 4) == storage_hash(449));

  // A cleared layer stays cleared after a restart
  b[2].clear_layer(0, 8);
  b[2].clear_control_layer(0);
  CHECK(save(sb, b, 3) == 2);
  CHECK(sc.load(c, N, active));
  CHECK(c[2].layers[0][8].primitive == nullptr);
  CHECK(c[2].control_layers[0].primitive == nullptr);
  CHECK(c[7].layers[1][9].primitive->params[1] == 1019);

  // A failed write is tried again at the next save
  c[0].set_name("Again");
  flash.broken = true;
  sc.start_save();
  sc.finish(c, N, 3);
  flash.broken = false;
  flash.pending.clear();
  CHECK(save(sc, c, 3) == 1);

  printf(failures ? "%d checks FAILED\n" : "storage: all checks passed\n", failures);
  return failures != 0;
}
