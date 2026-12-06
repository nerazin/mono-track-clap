/* Mono Track SUPER, loaded from the built bundle like a host. What the comparison with the firmware cannot see (it takes
 * the plug-in's block words as given): which track a note, a parameter and a state reach, and where its sound comes out.
 * usage: super_test "build/Mono Track.clap"
 *  - sixteen plug-ins; SUPER's parameters (six tracks' and its own) with unique ids, the track in each name; its own
 *    all automatable, which is what Bitwig lists; no remote page holds a hidden one
 *  - a note plays the track of its channel, 1-6, and no other channel plays
 *  - the auto track channel, 1 unless set: its notes play the track shown, before that channel's own track; off, they
 *    do not; a note-off goes to the track its note-on went to, whatever is shown by then
 *  - OUT AB/CD/EF put a track on those outputs; 6xMONO puts track n alone on output n
 *  - NEIBOR: an FX machine hears the track before it, on track 4 track 3 (the other DSP sends it) and on track 1
 *    track 3 as well (its own DSP's last); nothing hears track 6
 *  - INP A+B: an FX machine passes the plug-in's input with no note
 *  - MACHINE renames a track's SYN knobs, sets them to the machine's defaults and tells the host
 *  - a parameter event reaches its own track only, and reads back
 *  - state: round trip to the same bytes and the same sound; a cut, a wrong and a single track's state refused;
 *    0.24.0's, with no auto track channel, loads with it off
 *  - 48 kHz: it sounds, and reports the resampler's latency
 *  - its own parameters' texts round trip */
#include <clap/clap.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
enum { NPARAM = 81, TRACKS = 6, STRIDE = 256, OWN = TRACKS * STRIDE, MACHINE = 0, OUT_AB, OUT_CD, OUT_EF, INPUT, PER, ROUTING = TRACKS * PER, EDIT, AUTO, OWNED,
       AMP_DEC = 10, AMP_REL = 11, LEVEL = 56, FRAMES = 22050 };
enum { SAW = 2, PULS = 3, THRU = 8 };
#define T(t, id) ((t) * STRIDE + (id))
#define O(t, k) (OWN + (t) * PER + (k))

typedef union { clap_event_header_t h; clap_event_param_value_t v; clap_event_note_t n; } Event;
typedef struct { clap_input_events_t api; Event v[64]; uint32_t n; } Events;
static uint32_t ev_size(const clap_input_events_t *e) { return ((const Events *)e->ctx)->n; }
static const clap_event_header_t *ev_get(const clap_input_events_t *e, uint32_t i) { return &((const Events *)e->ctx)->v[i].h; }
static int callbacks, info_rescans;
static void c_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; info_rescans += (f & CLAP_PARAM_RESCAN_INFO) != 0; }
static void c_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void host_cb(const clap_host_t *h) { (void)h; }
static const clap_host_params_t c_params = {c_rescan, c_clear, host_cb};
static const void *c_ext(const clap_host_t *h, const char *id) { (void)h; return !strcmp(id, CLAP_EXT_PARAMS) ? &c_params : NULL; }
static void c_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "test", "", "", "1", c_ext, host_cb, host_cb, c_callback};
static const clap_plugin_factory_t *factory;

typedef struct { uint8_t *data; uint64_t size, pos, cap; } Buffer;
static int64_t buf_write(const clap_ostream_t *s, const void *p, uint64_t n) {
   Buffer *b = s->ctx;
   if (b->size + n > b->cap) { b->cap = 2 * (b->size + n); b->data = realloc(b->data, b->cap); }
   memcpy(b->data + b->size, p, n);
   b->size += n;
   return (int64_t)n;
}
static int64_t buf_read(const clap_istream_t *s, void *p, uint64_t n) { Buffer *b = s->ctx; if (n > b->size - b->pos) n = b->size - b->pos; memcpy(p, b->data + b->pos, n); b->pos += n; return (int64_t)n; }

static const clap_plugin_t *create(double rate) {
   const clap_plugin_t *p = factory->create_plugin(factory, &host, "works.reconstruction.monotrack.super");
   CHECK(p && p->init(p) && p->activate(p, rate, 1, 4096), "create");
   return p;
}
static void done(const clap_plugin_t *p) { p->deactivate(p); p->destroy(p); }
static void set(const clap_plugin_t *p, int id, double v) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)id, NULL, -1, -1, -1, -1, v};
   params->flush(p, &ev.api, NULL);
   if (callbacks) { callbacks = 0; p->on_main_thread(p); }
}
static double get(const clap_plugin_t *p, int id) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   double v = -1;
   CHECK(params->get_value(p, (clap_id)id, &v), "get %d", id);
   return v;
}
/* FRAMES frames: a note on `channel` from frame 64 (none for key -1), noise at the input if asked. out: six channels, A-F. */
static float out[6][FRAMES];
static void render(const clap_plugin_t *p, int channel, int key, int noise) {
   static float in[2][FRAMES];
   uint32_t seed = 7;
   for (int i = 0; i < FRAMES; ++i)
      for (int c = 0; c < 2; ++c) { seed = seed * 1664525u + 1013904223u; in[c][i] = noise ? (float)((int32_t)(seed >> 8) - 0x800000) / 0x2000000 : 0; }
   for (int done_ = 0; done_ < FRAMES; done_ += 64) {
      float *o[3][2] = {{out[0] + done_, out[1] + done_}, {out[2] + done_, out[3] + done_}, {out[4] + done_, out[5] + done_}}, *i2[2] = {in[0] + done_, in[1] + done_};
      clap_audio_buffer_t ob[3], ib;
      memset(ob, 0, sizeof ob);
      memset(&ib, 0, sizeof ib);
      for (int b = 0; b < 3; ++b) { ob[b].data32 = o[b]; ob[b].channel_count = 2; }
      ib.data32 = i2;
      ib.channel_count = 2;
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if (key >= 0 && done_ == 64)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, (int16_t)channel, (int16_t)key, 1.0};
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = FRAMES - done_ < 64 ? (uint32_t)(FRAMES - done_) : 64;
      pr.steady_time = -1;
      pr.audio_outputs = ob;
      pr.audio_outputs_count = 3;
      pr.audio_inputs = &ib;
      pr.audio_inputs_count = 1;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   for (int c = 0; c < 6; ++c)
      for (int i = 0; i < FRAMES; ++i) CHECK(isfinite(out[c][i]) && fabsf(out[c][i]) <= 1.0f, "output %c at %d", 'A' + c, i);
}
static void note_off(const clap_plugin_t *p, int channel, int key) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   clap_audio_buffer_t ob[3];
   memset(ob, 0, sizeof ob);
   for (int b = 0; b < 3; ++b) { ob[b].data32 = o; ob[b].channel_count = 2; }
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_OFF, 0}, -1, 0, (int16_t)channel, (int16_t)key, 0};
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.audio_outputs = ob;
   pr.audio_outputs_count = 3;
   pr.in_events = &ev.api;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
}
static double tail(int c) { double s = 0; for (int i = FRAMES - 2000; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / 2000); }
static double rms(int c) { double s = 0; for (int i = 0; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / FRAMES); }
/* which of the six outputs carry sound, a bit each */
static int loud(void) { int m = 0; for (int c = 0; c < 6; ++c) m |= (rms(c) > 1e-4) << c; return m; }
static void info(const clap_plugin_t *p, int id, clap_param_info_t *pi) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   for (uint32_t i = 0; i < params->count(p); ++i) { CHECK(params->get_info(p, i, pi), "info %u", i); if ((int)pi->id == id) return; }
   CHECK(0, "no parameter %d", id);
}

int main(int argc, char **argv) {
   CHECK(argc > 1, "usage: super_test bundle");
   char path[4096];
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Track", argv[1]);
   void *lib = dlopen(path, RTLD_NOW);
   CHECK(lib, "dlopen: %s", dlerror());
   const clap_plugin_entry_t *entry = dlsym(lib, "clap_entry");
   CHECK(entry && entry->init(argv[1]), "entry");
   factory = entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
   CHECK(factory && factory->get_plugin_count(factory) == 17, "seventeen plug-ins");

   {  /* parameters */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      const uint32_t n = params->count(p);
      CHECK(n == TRACKS * NPARAM + OWNED, "%u parameters", n);
      static clap_id seen[TRACKS * NPARAM + OWNED];
      for (uint32_t i = 0; i < n; ++i) {
         clap_param_info_t pi;
         CHECK(params->get_info(p, i, &pi), "info %u", i);
         for (uint32_t j = 0; j < i; ++j) CHECK(seen[j] != pi.id, "id %u twice", pi.id);
         seen[i] = pi.id;
         double v;
         CHECK(params->get_value(p, pi.id, &v) && v == pi.default_value && v >= pi.min_value && v <= pi.max_value, "default of %s", pi.name);
         if (pi.id < OWN) CHECK(pi.name[0] == '1' + (char)(pi.id / STRIDE) && pi.name[1] == ' ', "track in the name: %s", pi.name);
         else CHECK(pi.flags & CLAP_PARAM_IS_AUTOMATABLE, "%s is not automatable: Bitwig would not list it", pi.name);
         if (pi.id >= OWN) for (int k = 0; k <= (int)pi.max_value; ++k) {   /* its own: every value's text reads back */
            char text[64];
            double back = -1;
            CHECK(params->value_to_text(p, pi.id, k, text, sizeof text) && params->text_to_value(p, pi.id, text, &back) && back == k, "%s at %d: %s", pi.name, k, text);
         }
      }
      clap_param_info_t pi;
      info(p, T(2, 0), &pi);
      CHECK(!strcmp(pi.name, "3 PCH2") && !strcmp(pi.module, "TRACK 3/SYN"), "track 3's first knob: %s in %s", pi.name, pi.module);
      const clap_plugin_remote_controls_t *remote = p->get_extension(p, CLAP_EXT_REMOTE_CONTROLS);
      CHECK(remote && remote->count(p) == TRACKS * 8, "remote pages");
      for (uint32_t i = 0; i < remote->count(p); ++i) {   /* a page holds its own track's parameters, and none that is hidden */
         clap_remote_controls_page_t page;
         CHECK(remote->get(p, i, &page), "page %u", i);
         for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k) {
            if (page.param_ids[k] == CLAP_INVALID_ID) continue;
            info(p, (int)page.param_ids[k], &pi);
            CHECK(page.param_ids[k] / STRIDE == i / 8 && !(pi.flags & CLAP_PARAM_IS_HIDDEN), "page %u holds %s", i, pi.name);
         }
      }
      const clap_plugin_audio_ports_t *ports = p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
      CHECK(ports->count(p, true) == 1 && ports->count(p, false) == 3, "ports");
      done(p);
   }
   {  /* a note's channel is its track; the outputs */
      for (int ch = 0; ch < 8; ++ch) {
         const clap_plugin_t *p = create(44100);
         render(p, ch, 60, 0);
         CHECK(loud() == (ch < TRACKS ? 3 : 0), "channel %d: outputs %x", ch + 1, loud());
         done(p);
      }
      const clap_plugin_t *p = create(44100);
      set(p, O(0, OUT_AB), 0);
      set(p, O(0, OUT_CD), 1);
      render(p, 0, 60, 0);
      CHECK(loud() == 0xc, "track 1 on CD: outputs %x", loud());
      set(p, O(0, OUT_EF), 1);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x3c, "track 1 on CD and EF: outputs %x", loud());
      done(p);
      for (int t = 0; t < TRACKS; ++t) {
         p = create(44100);
         set(p, OWN + ROUTING, 2);
         render(p, t, 60, 0);
         CHECK(loud() == 1 << t, "6xMONO, track %d: outputs %x", t + 1, loud());
         done(p);
      }
   }
   {  /* the auto track channel; 6xMONO, so output n is track n */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + EDIT, 3);
      CHECK(get(p, OWN + AUTO) == 1, "the auto track channel is %g", get(p, OWN + AUTO));
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 3, "channel 1 with track 4 shown: outputs %x", loud());
      p->reset(p);
      render(p, 1, 60, 0);
      CHECK(loud() == 1 << 1, "channel 2 is track 2 still: outputs %x", loud());
      set(p, OWN + AUTO, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "off, channel 1 is track 1: outputs %x", loud());
      set(p, OWN + AUTO, 9);
      p->reset(p);
      render(p, 8, 60, 0);
      CHECK(loud() == 1 << 3, "the unit's channel 9: outputs %x", loud());
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "and channel 1 is track 1 then: outputs %x", loud());
      /* a held note, another track shown, the key let go: the note ends where it began */
      set(p, OWN + AUTO, 1);
      set(p, OWN + EDIT, 2);
      set(p, T(2, AMP_DEC), 127);
      set(p, T(2, AMP_REL), 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 2 && tail(2) > 1e-3, "a held note on track 3: outputs %x, its end %g", loud(), tail(2));
      set(p, OWN + EDIT, 4);
      render(p, 0, -1, 0);
      CHECK(tail(2) > 1e-3, "it holds while another track is shown: %g", tail(2));
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(2) < 1e-5, "its note-off reached it: %g", tail(2));
      done(p);
   }
   {  /* NEIBOR: the track before; tracks 4 and 1 hear track 3, as on the emulated unit; nothing hears track 6 */
      static const int pair[9][3] = {{0, 1, 1}, {1, 2, 1}, {2, 3, 1}, {3, 4, 1}, {4, 5, 1}, {2, 0, 1}, {5, 0, 0}, {5, 3, 0}, {5, 1, 0}};   /* source, effect, heard */
      for (int i = 0; i < 9; ++i) {
         const int from = pair[i][0], t = pair[i][1];
         const clap_plugin_t *p = create(44100);
         set(p, O(t, MACHINE), THRU);
         set(p, O(t, INPUT), 0);
         set(p, O(t, OUT_AB), 0);
         set(p, O(t, OUT_EF), 1);
         set(p, O(from, OUT_AB), 0);
         render(p, from, 60, 0);
         CHECK(loud() == (pair[i][2] ? 0x30 : 0), "NEIBOR on track %d, track %d playing: outputs %x", t + 1, from + 1, loud());
         done(p);
      }
      /* and when: track 3 reaches track 4 as late as its buses reach the outputs, two blocks after track 4 reaches 5 */
      int start[2];
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *p = create(44100);
         set(p, O(3 + i, MACHINE), THRU);
         set(p, O(3 + i, INPUT), 0);
         set(p, O(2 + i, OUT_AB), 0);
         render(p, 2 + i, 60, 0);
         for (start[i] = 0; start[i] < FRAMES && out[0][start[i]] == 0; ++start[i]) {}
         done(p);
      }
      CHECK(start[0] == start[1] + 32 && start[0] < FRAMES, "track 3 into 4 starts at %d, track 4 into 5 at %d", start[0], start[1]);
   }
   {  /* the input through an FX machine, no note */
      const clap_plugin_t *p = create(44100);
      set(p, O(4, MACHINE), THRU);
      set(p, O(4, OUT_AB), 0);
      set(p, O(4, OUT_CD), 1);
      render(p, 0, -1, 0);
      CHECK(loud() == 0, "no input: outputs %x", loud());
      render(p, 0, -1, 1);
      CHECK(loud() == 0xc, "the input on CD: outputs %x", loud());
      done(p);
   }
   {  /* MACHINE */
      const clap_plugin_t *p = create(44100);
      clap_param_info_t pi;
      set(p, T(0, 4), 99);
      set(p, T(0, AMP_DEC), 20);
      callbacks = info_rescans = 0;
      set(p, O(0, MACHINE), PULS);
      info(p, T(0, 4), &pi);
      CHECK(!strcmp(pi.name, "1 PW") && get(p, T(0, 4)) == 64 && pi.default_value == 64, "PULS on track 1: %s at %g", pi.name, get(p, T(0, 4)));
      CHECK(info_rescans == 1, "%d info rescans", info_rescans);
      CHECK(get(p, T(0, AMP_DEC)) == 20, "an instrument for an instrument keeps DEC: %g", get(p, T(0, AMP_DEC)));
      set(p, O(0, MACHINE), THRU);
      CHECK(get(p, T(0, AMP_DEC)) == 127 && get(p, T(0, AMP_REL)) == 127, "an effect is held open");
      info(p, T(1, 4), &pi);
      CHECK(!strcmp(pi.name, "2 PW"), "track 2 is as it was: %s", pi.name);
      /* a parameter reaches its own track only */
      set(p, T(3, LEVEL), 17);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, LEVEL)) == (t == 3 ? 17 : 127), "LEVEL of track %d: %g", t + 1, get(p, T(t, LEVEL)));
      done(p);
   }
   {  /* state */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, O(1, MACHINE), THRU);
      set(p, O(1, INPUT), 0);
      set(p, O(1, OUT_CD), 1);
      set(p, O(5, MACHINE), SAW);
      set(p, T(5, 0), 90);
      set(p, T(0, LEVEL), 80);
      set(p, OWN + ROUTING, 1);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(state->save(p, &os) && a.size > 8 && !memcmp(a.data, "MTSU", 4), "save");
      CHECK(state->load(q, &is), "load");
      os.ctx = &b;
      CHECK(state->save(q, &os) && b.size == a.size && !memcmp(a.data, b.data, a.size), "the state loaded is the state saved");
      clap_param_info_t pi;
      info(q, T(5, 0), &pi);
      CHECK(!strcmp(pi.name, "6 UNIL") && get(q, T(5, 0)) == 90 && get(q, O(1, INPUT)) == 0, "track 6 after the load: %s", pi.name);
      static float first[6][FRAMES];
      render(p, 0, 60, 0);
      memcpy(first, out, sizeof first);
      CHECK(loud() == 0xf, "track 1 on AB, through track 2's THRU on AB and CD: outputs %x", loud());
      render(q, 0, 60, 0);
      CHECK(!memcmp(first, out, sizeof first), "the loaded one sounds as the saved one");
      /* refused: cut short, one byte more, another magic, a track's own state */
      for (int k = 0; k < 4; ++k) {
         Buffer bad = {malloc(a.size + 1), a.size, 0, a.size + 1};
         memcpy(bad.data, a.data, a.size);
         if (k == 0) bad.size -= 5;
         if (k == 1) bad.data[bad.size++] = 0;
         if (k == 2) bad.data[3] = 'X';
         if (k == 3) bad.data[8 + 8 * OWNED + 4] ^= 1;   /* track 1's state under another machine's name */
         is.ctx = &bad;
         CHECK(!state->load(q, &is), "bad state %d taken", k);
         free(bad.data);
      }
      {  /* 0.24.0's state: version 1, without the last of SUPER's own parameters, which is off then */
         const uint64_t cut = 8 + 8 * (uint64_t)AUTO;
         Buffer old = {malloc(a.size), a.size - 8, 0, a.size};
         memcpy(old.data, a.data, cut);
         memcpy(old.data + cut, a.data + cut + 8, a.size - cut - 8);
         old.data[7] = 1;
         is.ctx = &old;
         CHECK(state->load(q, &is) && get(q, OWN + AUTO) == 0 && get(q, OWN + ROUTING) == 1, "0.24.0's state: auto track channel %g", get(q, OWN + AUTO));
         free(old.data);
         a.pos = 0;
         is.ctx = &a;
         CHECK(state->load(q, &is) && get(q, OWN + AUTO) == 1, "and this version's again");
      }
      Buffer still = {0};
      os.ctx = &still;
      CHECK(state->save(q, &os) && still.size == a.size && !memcmp(still.data, a.data, a.size), "a refused state changes nothing");
      const clap_plugin_t *one = factory->create_plugin(factory, &host, "works.reconstruction.monotrack.saw");
      CHECK(one && one->init(one), "a single track");
      const clap_plugin_state_t *one_state = one->get_extension(one, CLAP_EXT_STATE);
      a.pos = 0;
      is.ctx = &a;
      CHECK(!one_state->load(one, &is), "a single track took SUPER's state");
      Buffer single = {0};
      os.ctx = &single;
      is.ctx = &single;
      CHECK(one_state->save(one, &os) && !state->load(q, &is), "SUPER took a single track's state");
      one->destroy(one);
      free(a.data); free(b.data); free(still.data); free(single.data);
      done(p);
      done(q);
   }
   {  /* another rate */
      const clap_plugin_t *p = create(48000);
      const clap_plugin_latency_t *latency = p->get_extension(p, CLAP_EXT_LATENCY);
      CHECK(latency->get(p) > 0 && latency->get(p) < 200, "latency at 48 kHz: %u", latency->get(p));
      render(p, 2, 48, 0);
      CHECK(loud() == 3, "48 kHz: outputs %x", loud());
      done(p);
   }
   puts("PASS: SUPER's parameters, channels, outputs, NEIBOR, input, machines, state and rates");
   return 0;
}
