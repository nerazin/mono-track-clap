/* mono_track_super.h - Mono Track SUPER: six tracks on the unit's two DSP kernels.
 *
 * Part of mono_track_clap.c (included there). Each track is a whole Mono Track
 * (a Plugin: its parameters, sequencer, patterns, editor model), created here
 * and never given to the host. This file keeps the six, gives each a machine,
 * and runs their block words through the kernels of mono_six.h, which add what
 * lies between tracks: NEIBOR, the mix buses, AB=MIX and 6xMONO.
 *
 * Parameter ids: track t's parameter i is t x 256 + i; SUPER's own start at
 * 6 x 256. Notes go by MIDI channel, 1-6, and on the auto track channel to the
 * track shown. The editor is the one of the track EDIT TRACK names.
 * SPDX-License-Identifier: GPL-3.0-only */

enum { SU_MACHINES = MT_VO6 };   /* SUPER stays as 0.25.0 left it: the fifteen machines it had; Mono Super goes on from here */
enum { SU_TRACKS = 2 * MK_TRACKS, SU_STRIDE = 256, SU_OWN = SU_TRACKS * SU_STRIDE };
enum { SU_MACHINE, SU_OUT_AB, SU_OUT_CD, SU_OUT_EF, SU_INPUT, SU_PER,   /* a track's */
       SU_ROUTING = SU_TRACKS * SU_PER, SU_EDIT, SU_AUTO, SU_PARAMS };
enum { SU_PARAMS_V1 = SU_AUTO };   /* 0.24.0 had no AUTO TRACK CH */
static const char *const su_input[7] = {"NEIBOR", "INP A", "INP B", "INP A+B", "BUS AB", "BUS CD", "BUS EF"};
static const char *const su_routing[3] = {"NORMAL", "AB=MIX", "6xMONO"};
static const char *const su_per[SU_PER] = {"MACHINE", "OUT AB", "OUT CD", "OUT EF", "INPUT"};
static const unsigned char su_first[SU_TRACKS] = {MT_SAW, MT_PULS, MT_ENS, MT_STAT, MT_PAR, MT_DYN};

typedef struct {
   clap_plugin_t plugin;
   const clap_host_t *host;
   Plugin *track[SU_TRACKS];
   _Atomic uint64_t value[SU_PARAMS];
   _Atomic bool changed;              /* a machine or EDIT TRACK changed: the host rescans, the editor follows */
   _Atomic uint8_t told;              /* tracks whose MACHINE the editor set: the host is told as of a knob, begin, value, end */
   /* main thread */
   int shown;                         /* the track whose editor is open */
   bool gui, hidden;                  /* hidden: the host hid the editor and has not shown it since */
   void *parent;
   /* audio thread */
   bool active, direct;
   uint32_t latency, blocks;
   int pos;
   MonoSix six;
   uint8_t auto_at[128];              /* the track + 1 that took each key's note-on from the auto track channel, for its note-off */
   int32_t adc[MK_BUS], ext[2][MT_FRAMES], ext_last[2];   /* the input block being collected; RINGMOD's EXT, one sample behind */
   double out[3][2][MT_FRAMES];
   Resampler up, down[3];
} Super;

#ifdef MT_CHECK   /* the lab's firmware comparison sees every block of the six */
void (*mt_super_hook)(const int32_t words[SU_TRACKS][MT_WORDS], const int32_t *adc, const int32_t bus[3][MK_BUS]);
#endif

static double su_value(const Super *u, int k) { return bits_to(atomic_load_explicit(&u->value[k], memory_order_relaxed)); }
static double su_hi(int k) { return k == SU_AUTO ? 16 : k == SU_ROUTING ? 2 : k == SU_EDIT ? SU_TRACKS - 1 : k % SU_PER == SU_MACHINE ? SU_MACHINES - 1 : k % SU_PER == SU_INPUT ? 6 : 1; }
static double su_def(int k) {
   if (k >= SU_ROUTING) return k == SU_AUTO;   /* channel 1: what a host sends unless told otherwise */
   return k % SU_PER == SU_MACHINE ? su_first[k / SU_PER] : k % SU_PER == SU_OUT_AB ? 1 : k % SU_PER == SU_INPUT ? 3 : 0;
}

/* A track takes a machine: its SYN page at the machine's defaults and its init at the next frame. The envelope's DEC and REL
 * follow only between an instrument and an effect, which is held open.
 * shortcut: what the unit's own assign routine resets is not traced, see ROADMAP 7.1; port it before calling this the unit's. */
static void set_machine(Plugin *s, int m) {
   if (m == s->machine) return;
   const bool turned = MT_FX(m) != MT_FX(s->machine);
   s->machine = m;
   s->plugin.desc = &descriptors[m];
   for (int k = 0; k < 8; ++k) {
      set_value(s, P_SYN + k, def_of(m, k));
      atomic_store_explicit(&s->ui.active[P_SYN + k], -1, memory_order_relaxed);
   }
   if (turned) { set_value(s, P_AMP + W_DEC, def_of(m, P_AMP + W_DEC)); set_value(s, P_AMP + W_REL, def_of(m, P_AMP + W_REL)); }
   atomic_store_explicit(&s->start_note, start_of(m, 7), memory_order_relaxed);
   for (int i = 0; i < MT_VOICES; ++i) s->voice[i].settled = false;
}

static void su_set(Super *u, int k, double x) {
   x = clamp(x, 0, su_hi(k));
   atomic_store_explicit(&u->value[k], to_bits(x), memory_order_relaxed);
   if (k < SU_ROUTING && k % SU_PER == SU_MACHINE) set_machine(u->track[k / SU_PER], (int)lrint(x));
   else if (k != SU_EDIT) return;
   atomic_store(&u->changed, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
}

/* Word 37's bits that are not the track's own: the buses it goes to, an FX machine's input, the unit's routing mode. */
static uint32_t su_route(const Super *u, int t) {
   static const uint32_t input[7] = {MK_AUX_IN, MK_AUX_IN | MK_ADC_L, MK_AUX_IN | MK_ADC_R, MK_AUX_IN | MK_ADC_L | MK_ADC_R,
      MK_BUS_IN | MK_BUS_AB, MK_BUS_IN | MK_BUS_CD, MK_BUS_IN | MK_BUS_EF};
   const int mode = (int)lrint(su_value(u, SU_ROUTING));
   uint32_t r = mode == 1 ? MK_AB_MIX : mode == 2 ? MK_6_MONO : 0;
   if (MT_FX(u->track[t]->machine)) r |= input[(int)lrint(su_value(u, SU_PER * t + SU_INPUT))];
   for (int b = 0; b < 3; ++b)
      if (su_value(u, SU_PER * t + SU_OUT_AB + b) >= 0.5) r |= 1u << b;
   return r;
}

/* One block of all six, as native_frame's of one. */
static void su_block(Super *u) {
   const bool frame_start = u->blocks++ % 3 == 0;
   int32_t w[SU_TRACKS][MT_WORDS], bus[3][MK_BUS];
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      Voice *v = &s->voice[0];
      if (frame_start) control_frame(s, v);
      memcpy(w[t], v->cpu.block, sizeof w[t]);
      w[t][W_ROUTE] = (int32_t)(((uint32_t)w[t][W_ROUTE] & (MT_LP_KEY | MT_HP_KEY)) | su_route(u, t));
      memcpy(v->track.ext, u->ext, sizeof u->ext);
   }
   m6_block(&u->six, (const int32_t (*)[MT_WORDS])w, u->adc, bus);
#ifdef MT_CHECK
   if (mt_super_hook) mt_super_hook((const int32_t (*)[MT_WORDS])w, u->adc, (const int32_t (*)[MK_BUS])bus);
#endif
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      s->voice[0].cpu.block[W_NOTE] = s->voice[0].cpu.block[W_FTRIG] = 0;   /* one-shots: only the frame's first block carries them */
      if (!frame_start) continue;
      publish_lfos(s);
      if (s->queued) { memset(s->queue, QUEUE_NONE, sizeof s->queue); s->queued = false; }
   }
   for (int b = 0; b < 3; ++b)
      for (int i = 0; i < MK_BUS; ++i) u->out[b][i & 1][i >> 1] = bus[b][i] / 8388608.0;
}

/* One frame at 44.1 kHz. A block takes the 16 input frames before it, so what an FX machine makes of the input is a block late. */
static void su_native(Super *u, const double in[2], double out[3][2]) {
   if (u->pos == 0) su_block(u);
   for (int c = 0; c < 2; ++c) {
      u->adc[2 * u->pos + c] = word_of(in[c]);
      u->ext[c][u->pos] = u->ext_last[c];
      u->ext_last[c] = u->adc[2 * u->pos + c];
   }
   for (int b = 0; b < 3; ++b) { out[b][0] = u->out[b][0][u->pos]; out[b][1] = u->out[b][1][u->pos]; }
   u->pos = (u->pos + 1) % MT_FRAMES;
}

static void su_frame(Super *u, const double in[2], double out[3][2]) {
   if (u->direct) { su_native(u, in, out); return; }
   rs_push(&u->up, (Frame){{in[0], in[1]}});
   while (!rs_ready(&u->down[0])) {
      /* shortcut: the input is taken as it comes, a frame early or late against the output; align it as the FX plug-ins do
       * (plug_activate's offset) if the input's timing at other rates must be exact. */
      const Frame f = rs_ready(&u->up) ? rs_pop(&u->up) : (Frame){{0, 0}};
      double y[3][2];
      su_native(u, f.x, y);
      for (int b = 0; b < 3; ++b) rs_push(&u->down[b], (Frame){{y[b][0], y[b][1]}});
   }
   for (int b = 0; b < 3; ++b) {
      const Frame f = rs_pop(&u->down[b]);
      out[b][0] = f.x[0];
      out[b][1] = f.x[1];
   }
}

/* The editor's machine picks to the host: a whole gesture each, so they are edits it can undo. */
static void su_ui_flush(Super *u, const clap_output_events_t *out) {
   if (!out || !out->try_push) return;
   for (int t = 0; t < SU_TRACKS; ++t) {
      if (!(atomic_load_explicit(&u->told, memory_order_acquire) >> t & 1)) continue;
      const clap_id id = (clap_id)(SU_OWN + SU_PER * t + SU_MACHINE);
      const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, su_value(u, SU_PER * t + SU_MACHINE)};
      if (!push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, (int)id) || !out->try_push(out, &e.header)
          || !push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, (int)id)) return;   /* a full queue: again at the next flush */
      atomic_fetch_and_explicit(&u->told, (uint8_t)~(1u << t), memory_order_acq_rel);
   }
}

static void su_reset(Super *u) {
   MonoTrack *at[SU_TRACKS];
   for (int t = 0; t < SU_TRACKS; ++t) {
      reset(u->track[t]);
      at[t] = &u->track[t]->voice[0].track;
   }
   m6_reset(&u->six, at);
   u->blocks = 0;
   u->pos = 0;
   memset(u->auto_at, 0, sizeof u->auto_at);
   memset(u->adc, 0, sizeof u->adc);
   memset(u->ext, 0, sizeof u->ext);
   memset(u->ext_last, 0, sizeof u->ext_last);
   memset(u->out, 0, sizeof u->out);
   rs_reset(&u->up);
   for (int b = 0; b < 3; ++b) rs_reset(&u->down[b]);
}

static void su_free(Super *u) {
   free(u->up.kernel);
   u->up.kernel = NULL;
   for (int b = 0; b < 3; ++b) { free(u->down[b].kernel); u->down[b].kernel = NULL; }
}

static bool su_init(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_init(&u->track[t]->plugin);
   return true;
}
static void su_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_destroy(&u->track[t]->plugin);
   su_free(u);
   free(u);
}
static bool su_activate(const clap_plugin_t *p, double rate, uint32_t min, uint32_t max) {
   (void)min; (void)max;
   Super *u = p->plugin_data;
   if (u->active || !isfinite(rate) || rate < 8000 || rate > 768000) return false;
   u->direct = rate == NATIVE;
   if (!u->direct) {
      bool ok = rs_prepare(&u->up, rate, NATIVE);
      for (int b = 0; b < 3; ++b) ok = ok && rs_prepare(&u->down[b], NATIVE, rate);
      if (!ok) { su_free(u); return false; }
   }
   for (int t = 0; t < SU_TRACKS; ++t) { u->track[t]->rate = rate; u->track[t]->direct = true; }
   su_reset(u);
   u->active = true;
   const uint32_t latency = u->direct ? 0 : (uint32_t)lround(u->down[0].half * rate / NATIVE);
   if (latency != u->latency) {
      u->latency = latency;
      const clap_host_latency_t *hl = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_LATENCY) : NULL;
      if (hl && hl->changed) hl->changed(u->host);
   }
   return true;
}
static void su_deactivate(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   su_free(u);
   u->active = false;
}
static void su_plug_reset(const clap_plugin_t *p) { su_reset(p->plugin_data); }

/* A parameter event goes to its track with the track's own id; a note to the track of its channel. */
static void su_event(Super *u, const clap_event_header_t *h) {
   if (!h || h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
   const bool is_value = h->type == CLAP_EVENT_PARAM_VALUE && h->size >= sizeof(clap_event_param_value_t);
   if (is_value || (h->type == CLAP_EVENT_PARAM_MOD && h->size >= sizeof(clap_event_param_mod_t))) {
      union { clap_event_param_value_t value; clap_event_param_mod_t mod; } e;
      memcpy(&e, h, is_value ? sizeof e.value : sizeof e.mod);
      const clap_id id = is_value ? e.value.param_id : e.mod.param_id;
      if (id >= SU_OWN) {
         if (is_value && id - SU_OWN < SU_PARAMS && isfinite(e.value.value)) su_set(u, (int)(id - SU_OWN), e.value.value);
         return;
      }
      if (id % SU_STRIDE == P_POLY) return;   /* POLY is the unit's own six tracks: not within one of them */
      if (is_value) e.value.param_id = id % SU_STRIDE; else e.mod.param_id = id % SU_STRIDE;
      event(u->track[id / SU_STRIDE], &e.value.header);
      return;
   }
   int channel, key = -1;   /* key: a note's, on or off */
   bool on = false;
   if ((h->type == CLAP_EVENT_NOTE_ON || h->type == CLAP_EVENT_NOTE_OFF) && h->size >= sizeof(clap_event_note_t)) {
      const clap_event_note_t *e = (const void *)h;
      channel = e->channel;
      key = e->key;
      on = h->type == CLAP_EVENT_NOTE_ON;
   } else if (h->type == CLAP_EVENT_MIDI && h->size >= sizeof(clap_event_midi_t)) {
      const clap_event_midi_t *e = (const void *)h;
      channel = e->data[0] & 0x0f;
      if ((e->data[0] & 0xe0) == 0x80) { key = e->data[1] & 0x7f; on = (e->data[0] & 0xf0) == 0x90 && e->data[2] > 0; }
   } else return;
   if (channel < 0) channel = 0;
   /* The unit's AUTO TRACK CH: its notes play the track selected, here the one shown. It comes before a track's own channel,
    * and a note-off goes where its note-on went, whatever is shown by then. */
   if (channel == (int)lrint(su_value(u, SU_AUTO)) - 1) {
      int t = (int)lrint(su_value(u, SU_EDIT));
      if (key >= 0 && key < 128) {
         if (on) u->auto_at[key] = (uint8_t)(t + 1);
         else if (u->auto_at[key]) { t = u->auto_at[key] - 1; u->auto_at[key] = 0; }
      }
      event(u->track[t], h);
   } else if (channel < SU_TRACKS) event(u->track[channel], h);
}

static clap_process_status su_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Super *u = p->plugin_data;
   if (!u->active || !pr || pr->audio_outputs_count < 1) return CLAP_PROCESS_ERROR;
   for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
      const clap_audio_buffer_t *o = &pr->audio_outputs[b];
      if (o->channel_count < 2 || (!o->data32 && !o->data64)) return CLAP_PROCESS_ERROR;
   }
   bool playing = false;
   double beat = 0, per_frame = 0;
   for (int t = 0; t < SU_TRACKS; ++t) playing = process_begin(u->track[t], pr, &beat, &per_frame);
   const clap_input_events_t *ev = pr->in_events;
   const uint32_t count = ev && ev->size && ev->get ? ev->size(ev) : 0;
   uint32_t next = 0;
   for (uint32_t n = 0; n < pr->frames_count; ++n) {
      /* shortcut: no seq_ahead here, so a PATTERN change on the very sample its step starts is late by the unit's rule;
       * give each track its own view of the events if that matters. */
      if (playing)
         for (int t = 0; t < SU_TRACKS; ++t) seq_advance(u->track[t], (beat + n * per_frame) * 24.0, per_frame * 24.0);
      for (; next < count; ++next) {
         const clap_event_header_t *h = ev->get(ev, next);
         if (h && h->time > n) break;
         su_event(u, h);
      }
      double x[2] = {0, 0}, y[3][2];
      if (pr->audio_inputs_count) {   /* a missing input is silence */
         const clap_audio_buffer_t *b = &pr->audio_inputs[0];
         for (uint32_t c = 0; c < 2 && c < b->channel_count; ++c)
            x[c] = b->data32 && b->data32[c] ? b->data32[c][n] : b->data64 && b->data64[c] ? b->data64[c][n] : 0;
      }
      su_frame(u, x, y);
      for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
         clap_audio_buffer_t *o = &pr->audio_outputs[b];
         for (int c = 0; c < 2; ++c)
            if (o->data32) o->data32[c][n] = (float)y[b][c]; else o->data64[c][n] = y[b][c];
      }
   }
   for (; next < count; ++next) su_event(u, ev->get(ev, next));
   for (int t = 0; t < SU_TRACKS; ++t) ui_flush(u->track[t], pr->out_events);
   su_ui_flush(u, pr->out_events);
   for (uint32_t b = 0; b < pr->audio_outputs_count; ++b) pr->audio_outputs[b].constant_mask = 0;
   return CLAP_PROCESS_CONTINUE;
}

/* ---- ports: the unit's input A/B and its outputs A/B, C/D, E/F ----------------- */

static uint32_t su_ports_count(const clap_plugin_t *p, bool input) { (void)p; return input ? 1 : 3; }
static bool su_ports_get(const clap_plugin_t *p, uint32_t i, bool input, clap_audio_port_info_t *port) {
   static const char *const out[3] = {"Out A/B", "Out C/D", "Out E/F"};
   if (i >= su_ports_count(p, input) || !port) return false;
   memset(port, 0, sizeof *port);
   port->id = i;
   snprintf(port->name, sizeof port->name, "%s", input ? "In A/B" : out[i]);
   port->flags = (i ? 0 : CLAP_AUDIO_PORT_IS_MAIN) | CLAP_AUDIO_PORT_SUPPORTS_64BITS | CLAP_AUDIO_PORT_REQUIRES_COMMON_SAMPLE_SIZE;
   port->channel_count = 2;
   port->port_type = CLAP_PORT_STEREO;
   port->in_place_pair = CLAP_INVALID_ID;
   return true;
}
static const clap_plugin_audio_ports_t su_ports = {su_ports_count, su_ports_get};

/* ---- parameters ---------------------------------------------------------------- */

static uint32_t su_params_count(const clap_plugin_t *p) { (void)p; return SU_TRACKS * NPARAM + SU_PARAMS; }
static bool su_params_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *pi) {
   const Super *u = p->plugin_data;
   if (i >= su_params_count(p) || !pi) return false;
   char name[sizeof pi->name], module[sizeof pi->module];
   if (i < SU_TRACKS * NPARAM) {
      const int t = (int)i / NPARAM, id = (int)i % NPARAM;
      if (!params_info(&u->track[t]->plugin, (uint32_t)id, pi)) return false;
      pi->id = (clap_id)(t * SU_STRIDE + id);
      if (id == P_POLY) pi->flags = CLAP_PARAM_IS_HIDDEN;
      snprintf(name, sizeof name, "%d %s", t + 1, pi->name);
      snprintf(module, sizeof module, "TRACK %d/%s", t + 1, pi->module);
      memcpy(pi->name, name, sizeof name);
      memcpy(pi->module, module, sizeof module);
      return true;
   }
   const int k = (int)i - SU_TRACKS * NPARAM, f = k % SU_PER;
   memset(pi, 0, sizeof *pi);
   pi->id = (clap_id)(SU_OWN + k);
   pi->max_value = su_hi(k);
   pi->default_value = su_def(k);
   /* all automatable, MACHINE and EDIT TRACK too: Bitwig lists no parameter that is not, and they have no other control yet */
   pi->flags = CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_REQUIRES_PROCESS | (su_hi(k) > 1 ? CLAP_PARAM_IS_ENUM : 0);
   if (k >= SU_ROUTING) {
      snprintf(pi->name, sizeof pi->name, "%s", k == SU_ROUTING ? "ROUTING" : k == SU_EDIT ? "EDIT TRACK" : "AUTO TRACK CH");
      snprintf(pi->module, sizeof pi->module, "SUPER");
   } else {
      snprintf(pi->name, sizeof pi->name, "%d %s", k / SU_PER + 1, su_per[f]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ROUTING", k / SU_PER + 1);
   }
   return true;
}
static bool su_params_get(const clap_plugin_t *p, clap_id id, double *v) {
   const Super *u = p->plugin_data;
   if (!v) return false;
   if (id >= SU_OWN) {
      if (id - SU_OWN >= SU_PARAMS) return false;
      *v = su_value(u, (int)(id - SU_OWN));
      return true;
   }
   return params_get(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, v);
}
static const char *su_name(int k, int v) {
   if (k == SU_ROUTING) return su_routing[v];
   static const char *const number[17] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
   if (k == SU_AUTO) return number[v];
   if (k == SU_EDIT) return number[v + 1];
   return k % SU_PER == SU_MACHINE ? machines[v].name + strlen("Mono Track ") : k % SU_PER == SU_INPUT ? su_input[v] : v ? "ON" : "OFF";
}
static bool su_params_to_text(const clap_plugin_t *p, clap_id id, double v, char *out, uint32_t cap) {
   const Super *u = p->plugin_data;
   if (!out || !cap) return false;
   if (id < SU_OWN) return params_to_text(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, v, out, cap);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS || !isfinite(v)) return false;
   snprintf(out, cap, "%s", su_name(k, (int)lrint(clamp(v, 0, su_hi(k)))));
   return true;
}
static bool su_params_from_text(const clap_plugin_t *p, clap_id id, const char *text, double *v) {
   const Super *u = p->plugin_data;
   if (!text || !v) return false;
   if (id < SU_OWN) return params_from_text(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, text, v);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS) return false;
   while (*text == ' ') ++text;
   for (int i = 0; i <= (int)su_hi(k); ++i)
      if (!strcasecmp(text, su_name(k, i))) { *v = i; return true; }
   return false;
}
static void su_params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
   Super *u = p->plugin_data;
   const uint32_t n = in && in->size && in->get ? in->size(in) : 0;
   for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (h && (h->type == CLAP_EVENT_PARAM_VALUE || h->type == CLAP_EVENT_PARAM_MOD)) su_event(u, h);
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      seq_pattern(u->track[t]);
      ui_flush(u->track[t], out);
   }
   su_ui_flush(u, out);
}
static const clap_plugin_params_t su_params = {su_params_count, su_params_info, su_params_get, su_params_to_text, su_params_from_text, su_params_flush};

/* ---- state: "MTSU", a version, SUPER's own parameters, then each track's state behind its length. Version 1 (0.24.0) has
 * no AUTO TRACK CH and loads with it off, as it played; version 2 has it. ------------- */

typedef struct { uint8_t *at; uint64_t left; } SuBytes;
static int64_t su_write(const clap_ostream_t *st, const void *b, uint64_t size) {
   SuBytes *m = st->ctx;
   if (size > m->left) return -1;
   memcpy(m->at, b, size);
   m->at += size;
   m->left -= size;
   return (int64_t)size;
}
#define SU_HEAD (8 + 8 * SU_PARAMS)
static bool su_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Super *u = p->plugin_data;
   uint8_t head[SU_HEAD] = {'M', 'T', 'S', 'U', 0, 0, 0, 2}, *buf = malloc(4 + STATE_MAX);
   for (int k = 0; k < SU_PARAMS; ++k)
      for (int b = 0; b < 8; ++b) head[8 + 8 * k + b] = (uint8_t)(to_bits(su_value(u, k)) >> (8 * b));
   bool ok = buf && put(st, head, sizeof head);
   for (int t = 0; t < SU_TRACKS && ok; ++t) {
      SuBytes m = {buf + 4, STATE_MAX};
      const clap_ostream_t mem = {&m, su_write};
      ok = state_save_for(&u->track[t]->plugin, &mem, context);
      const uint32_t size = (uint32_t)(m.at - buf - 4);
      for (int b = 0; b < 4; ++b) buf[b] = (uint8_t)(size >> (8 * b));
      ok = ok && put(st, buf, 4 + size);
   }
   free(buf);
   return ok;
}
static void su_main(const clap_plugin_t *p);
static bool su_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Super *u = p->plugin_data;
   const uint64_t cap = SU_HEAD + SU_TRACKS * (4 + (uint64_t)STATE_MAX);
   uint8_t *buf = malloc(cap + 1);   /* one more: a longer state is no state */
   uint64_t got = 0;
   while (buf && got < cap + 1) {
      const int64_t n = st && st->read ? st->read(st, buf + got, cap + 1 - got) : -1;
      if (n < 0) { free(buf); return false; }
      if (n == 0) break;
      got += (uint64_t)n;
   }
   const int count = buf && got >= 8 && buf[7] == 1 ? SU_PARAMS_V1 : SU_PARAMS;
   const uint64_t head = 8 + 8 * (uint64_t)count;
   bool ok = buf && got >= head && got <= cap && !memcmp(buf, "MTSU\0\0\0", 7) && (buf[7] == 1 || buf[7] == 2);
   uint64_t at = head, size[SU_TRACKS];
   double own[SU_PARAMS] = {0};   /* what an older state lacks is off */
   for (int k = 0; k < count && ok; ++k) {
      uint64_t bits = 0;
      for (int b = 0; b < 8; ++b) bits |= (uint64_t)buf[8 + 8 * k + b] << (8 * b);
      own[k] = bits_to(bits);
      ok = isfinite(own[k]) && own[k] >= 0 && own[k] <= su_hi(k);
   }
   for (int t = 0; t < SU_TRACKS && ok; ++t) {   /* whole before any of it is taken */
      ok = got - at >= 4;
      if (!ok) break;
      size[t] = buf[at] | (uint64_t)buf[at + 1] << 8 | (uint64_t)buf[at + 2] << 16 | (uint64_t)buf[at + 3] << 24;
      at += 4;
      ok = size[t] >= 8 && got - at >= size[t] && !memcmp(buf + at, machines[(int)lrint(own[SU_PER * t + SU_MACHINE])].magic, 4);
      at += size[t];
   }
   ok = ok && at == got;
   if (ok) {   /* from here on something is taken: a track's state that does not hold leaves the others loaded */
      at = head;
      for (int k = 0; k < SU_PARAMS; ++k) atomic_store_explicit(&u->value[k], to_bits(own[k]), memory_order_relaxed);
      for (int t = 0; t < SU_TRACKS; ++t) {
         set_machine(u->track[t], (int)lrint(own[SU_PER * t + SU_MACHINE]));
         ok = state_take(u->track[t], buf + at + 4, size[t], context) && ok;
         at += 4 + size[t];
      }
      atomic_store(&u->changed, true);
      su_main(p);
   }
   free(buf);
   return ok;
}
static bool su_save(const clap_plugin_t *p, const clap_ostream_t *st) { return su_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool su_load(const clap_plugin_t *p, const clap_istream_t *st) { return su_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t su_state = {su_save, su_load};
static const clap_plugin_state_context_t su_state_context = {su_save_for, su_load_for};

/* ---- remote controls: each track's eight pages ------------------------------------ */

static uint32_t su_remote_count(const clap_plugin_t *p) { (void)p; return SU_TRACKS * 8; }
static bool su_remote_get(const clap_plugin_t *p, uint32_t i, clap_remote_controls_page_t *page) {
   const Super *u = p->plugin_data;
   const Plugin *s = i < su_remote_count(p) ? u->track[i / 8] : NULL;
   if (!s || !remote_get(&s->plugin, i % 8, page)) return false;
   snprintf(page->section_name, sizeof page->section_name, "%u %s", i / 8 + 1, machines[s->machine].name + strlen("Mono Track "));
   page->page_id = i;
   for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k)
      if (page->param_ids[k] == P_POLY) page->param_ids[k] = CLAP_INVALID_ID;   /* hidden here */
      else if (page->param_ids[k] != CLAP_INVALID_ID) page->param_ids[k] += (i / 8) * SU_STRIDE;
   return true;
}
static const clap_plugin_remote_controls_t su_remote = {su_remote_count, su_remote_get};
static uint32_t su_latency_get(const clap_plugin_t *p) { return ((const Super *)p->plugin_data)->latency; }
static const clap_plugin_latency_t su_latency = {su_latency_get};

/* ---- the editor: the one of the track EDIT TRACK names ----------------------------- */

#ifndef MT_CHECK
static const clap_plugin_t *su_shown(const clap_plugin_t *p) { const Super *u = p->plugin_data; return &u->track[u->shown]->plugin; }
static bool su_gui_create(const clap_plugin_t *p, const char *api, bool floating) {
   Super *u = p->plugin_data;
   if (u->gui) return false;
   u->shown = (int)lrint(su_value(u, SU_EDIT));
   u->gui = gui_create(su_shown(p), api, floating);
   return u->gui;
}
static void su_gui_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   gui_destroy(su_shown(p));
   u->gui = u->hidden = false;
   u->parent = NULL;
}
static bool su_gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_get_size(su_shown(p), w, h); }
static bool su_gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_adjust(su_shown(p), w, h); }
static bool su_gui_set_size(const clap_plugin_t *p, uint32_t w, uint32_t h) { return gui_set_size(su_shown(p), w, h); }
static bool su_gui_set_parent(const clap_plugin_t *p, const clap_window_t *w) {
   Super *u = p->plugin_data;
   if (!gui_set_parent(su_shown(p), w)) return false;
   u->parent = w->cocoa;
   return true;
}
static bool su_gui_show(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = false; return gui_show(su_shown(p)); }
static bool su_gui_hide(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = true; return gui_hide(su_shown(p)); }
static const clap_plugin_gui_t su_gui_ext = {
   gui_supported, gui_preferred, su_gui_create, su_gui_destroy, gui_set_scale, su_gui_get_size, gui_can_resize, gui_hints,
   su_gui_adjust, su_gui_set_size, su_gui_set_parent, gui_set_transient, gui_suggest_title, su_gui_show, su_gui_hide,
};
int mt_ui_track(const clap_plugin_t *p) { const Plugin *s = p->plugin_data; return s->super ? s->base / SU_STRIDE : -1; }
const char *mt_ui_machine_name(int m) { return m >= 0 && m < SU_MACHINES ? machines[m].name + strlen("Mono Track ") : NULL; }
void mt_ui_show_track(const clap_plugin_t *p, int t) {
   const Plugin *s = p->plugin_data;
   if (s->super && t >= 0 && t < SU_TRACKS) su_set(s->super, SU_EDIT, t);
}
void mt_ui_set_machine(const clap_plugin_t *p, int m) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || m < 0 || m >= SU_MACHINES) return;
   su_set(u, SU_PER * (s->base / SU_STRIDE) + SU_MACHINE, m);
   atomic_fetch_or_explicit(&u->told, (uint8_t)(1u << (s->base / SU_STRIDE)), memory_order_acq_rel);
   ui_request_flush(s);
}
/* Another track, or the same with another machine, in the window that is open: its editor in place of the old one. */
static void su_show(Super *u, int t) {
   Plugin *old = u->track[u->shown], *s = u->track[t];
   u->shown = t;
   if (!u->gui) return;
   const uint32_t w = old->gui_w, h = old->gui_h;
   gui_destroy(&old->plugin);
   s->gui_w = w;
   s->gui_h = h;
   u->gui = gui_create(&s->plugin, CLAP_WINDOW_API_COCOA, false);
   if (!u->gui) return;
   if (u->parent) mt_gui_set_parent(s->gui, u->parent);
   if (u->hidden) mt_gui_hide(s->gui);
}
#endif

static void su_main(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_on_main(&u->track[t]->plugin);
   if (!atomic_exchange(&u->changed, false)) return;
   const clap_host_params_t *hp = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_PARAMS) : NULL;
   if (hp && hp->rescan) hp->rescan(u->host, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
   const clap_host_remote_controls_t *hr = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_REMOTE_CONTROLS) : NULL;
   if (hr && hr->changed) hr->changed(u->host);
#ifndef MT_CHECK
   su_show(u, (int)lrint(su_value(u, SU_EDIT)));
#endif
}

static const void *su_extension(const clap_plugin_t *p, const char *id) {
   (void)p;
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &su_ports;
   if (!strcmp(id, CLAP_EXT_PARAMS)) return &su_params;
   if (!strcmp(id, CLAP_EXT_STATE)) return &su_state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &su_state_context;
   if (!strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT)) return &su_remote;
   if (!strcmp(id, CLAP_EXT_LATENCY)) return &su_latency;
   if (!strcmp(id, CLAP_EXT_NOTE_PORTS)) return &notes;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &su_gui_ext;
#endif
   return NULL;
}

static const char *const su_features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, NULL};
static const clap_plugin_descriptor_t su_descriptor = { .clap_version = CLAP_VERSION_INIT, .id = "works.reconstruction.monotrack.super",
   .name = "Mono Track SUPER", .vendor = "Independent DSP", .url = "", .manual_url = "", .support_url = "", .version = MT_VERSION,
   .description = "Six Monomachine tracks on its two DSP kernels, with NEIBOR, the mix buses, AB=MIX and 6xMONO, ported from its code",
   .features = su_features };

static Plugin *plugin_new(const clap_host_t *host, int m);
static const clap_plugin_t *su_new(const clap_host_t *host) {
   Super *u = calloc(1, sizeof *u);
   if (!u) return NULL;
   u->host = host;
   for (int k = 0; k < SU_PARAMS; ++k) atomic_init(&u->value[k], to_bits(su_def(k)));
   atomic_init(&u->changed, false);
   atomic_init(&u->told, 0);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t] = plugin_new(host, su_first[t]);
      if (!s) {
         while (t--) free(u->track[t]);
         free(u);
         return NULL;
      }
      s->base = t * SU_STRIDE;
      s->super = u;
      set_value(s, P_POLY, 0);
   }
   u->plugin = (clap_plugin_t){
      .desc = &su_descriptor, .plugin_data = u, .init = su_init, .destroy = su_destroy,
      .activate = su_activate, .deactivate = su_deactivate, .start_processing = plug_start,
      .stop_processing = plug_stop, .reset = su_plug_reset, .process = su_process,
      .get_extension = su_extension, .on_main_thread = su_main,
   };
   return &u->plugin;
}
