# Mono Track

A whole track of the Elektron Monomachine around sixteen of its machines, as
CLAP plug-ins for Bitwig (macOS, universal binary): nine instruments around
synth machines, and seven audio effects around all of its FX machines. Each
one is the machine with everything the unit puts after it: EQ, filter with key
tracking and its envelope, DIST, the AMP envelope, SRR, the tempo-synced delay,
LEVEL, and the three LFOs. A seventeenth, Mono Track SUPER, is six such tracks at
once, mixed as the unit's two DSPs mix them.

The DSP is a fixed-point C port of Monomachine OS 1.32B, written from its
DSP56300 kernel and machines. The LFOs and knob smoothing are a port of its
main-CPU code. Both were checked sample for sample against that code running
in emulators. No firmware code is in this repository. Its tables are generated
from formulas at start-up, except the oscillators' band-limited impulse (515
words, used by SWAVE and RINGMOD), which no formula reproduces and which is
copied from the firmware (the same table Mono Ringmod and Mono SWAVE ship).

The bundle `Mono Track.clap` holds:

| Plug-in | Machine |
|---|---|
| Mono Track GND SIN | GND SIN |
| Mono Track GND NOIS | GND NOIS |
| Mono Track SWAVE SAW | SWAVE SAW |
| Mono Track SWAVE PULS | SWAVE PULS |
| Mono Track SWAVE ENS | SWAVE ENS, with its chorus |
| Mono Track FM+ STAT | FM+ STAT |
| Mono Track FM+ PAR | FM+ PAR |
| Mono Track FM+ DYN | FM+ DYN |
| Mono Track VO-6 | VO-6, the voice machine: vowels and consonants |
| Mono Track FX THRU | THRU: the input, through the track |
| Mono Track FX REVERB | REVERB |
| Mono Track FX CHORUS | CHORUS |
| Mono Track FX DYNAMIX | DYNAMIX |
| Mono Track FX RINGMOD | RINGMOD, with a sidechain for EXT |
| Mono Track FX PHASER | PHASER |
| Mono Track FX FLANGER | FLANGER |
| Mono Track SUPER | Six tracks at once, a machine on each, mixed as the unit mixes them (below) |

Each is monophonic, as a Monomachine track is, until POLY is on. Each has 128
patterns, A01 to H16, of up to 64 steps with trigs and parameter locks, and an
editor window that shows the one playing.

## VO-6

The unit's voice machine (0.26.0): a pulse and noise through four formants, with a consonant in front of the vowel
at each trig. Its SYN knobs:

- **VOC1, VOC2**: the first and second formant, which between them make the vowel.
- **V-SW**: ON from 64 up, the vowel sounds after the consonant; OFF, it is cut short, for words that end on a
  consonant. With no consonant the vowel sounds either way.
- **VOIC**: from a voice (the pulse) to a whisper (noise).
- **CONS**: the consonant, one of `-` (none), B, D, F, G, H, J, K, L, M, N, P, R, RR, S, SJ, T, TJ, TH, V, Z. The
  knob's value is shown as its name, and a name can be typed.
- **CLEN, CVOL**: the consonant's length and volume, for those that have them.
- **TUNE**.

A trig starts the consonant; while it sounds, the formants and the pitch stay where the last vowel left them. The
machine follows the track's AMP envelope: once that has fallen away, the vowel does too. Its tables are built from
formulas: the formants' input gains are those of two-pole resonators of 50, 75, 100 and 150 Hz bandwidth whose
peak sits at the asked frequency, scaled to a noise gain of 1 (one entry of 6,272 is one LSB off and corrected).

## The FX machines

An FX plug-in is an FX track: the host's audio is the track's input, as the
unit's INP A+B routing reads its inputs, and everything after the machine is
the same track as on the instruments.

- **It passes audio with no note.** The AMP envelope starts open, from the
  attack the firmware begins at power-on, and its DEC and REL default to 127
  (endless), so it stays open. The main OS gives every machine DEC and REL 64
  when one is assigned; 127 is the plug-in's default for an effect, as
  Monomodule's FX tracks have it.
- **Notes still play the track.** A note trigs the AMP envelope, the filter
  envelope and the LFOs, as a trig on an FX track does on the unit. Turn DEC or
  REL down for a gated effect. RINGMOD's oscillator follows the note, with
  PORT's glide.
- **LP KEY and HP KEY are on by default**, as on the unit: clearing a kit turns both
  on for every track, and assigning a machine leaves them as they are (read from the
  main OS). A new effect starts on note 0, as a track's pitch is 0 in the OS image, and
  there the key tracking moves nothing you hear. From the first note on, the filter
  follows the last one: after C4 the high-pass at BASE 0 sits at 65 Hz, −16 dB at 50 Hz
  and −4 dB at 100 Hz. A reset by the host forgets the note.
- **RINGMOD's oscillator** starts on that note too: 8 Hz, until a note comes.
- **Effects saved before 0.15.0** sound as they did. They keep the LP KEY and HP KEY they
  were saved with, and start on C4, then and whenever they are saved again. The state of
  an effect made since does not load in an older version.
- **RINGMOD's EXT** takes its carrier from the plug-in's second input, Ext In
  (a sidechain), one sample behind the main input, as Mono Ringmod does. On the
  unit EXT reads the inputs themselves.
- **Latency** is one block, 16 samples at 44.1 kHz: a block is computed once
  its 16 input samples are in. It is reported to the host.
- **Start.** The machines that mute or ramp after they are assigned (REVERB 256
  blocks, CHORUS and FLANGER 128, DYNAMIX's gain 1024, RINGMOD 4) run that
  start on silence, so the effect is there from the first sample.
- **POLY** makes six FX tracks on the same input, each with its own envelopes
  and, on RINGMOD, its own pitch.
- **CHORUS** is a new port of the FX-CHORUS machine (P:$14767b): three taps per
  side, each swept by one phase of a sine LFO (0, 120 and 240 degrees), a
  low-pass (LP) in the feedback only, and WID turning the right side's LFO. The
  other machines are the cores of Mono Reverb, Mono Dynamix, Mono Ringmod, Mono
  Phaser and Mono Flanger.

## Mono Track SUPER

Six tracks in one plug-in, each a whole Mono Track with its own machine, knobs, LFOs and patterns. Between them it
adds what only the unit's two DSPs do together:

- **Tracks 1-3 and 4-6 are two groups**, as the unit has two DSPs of three tracks.
- **OUT AB, OUT CD, OUT EF** (per track): the buses the track is added to. They are the plug-in's three stereo
  outputs, A/B the main one. Every sum goes through the unit's 24-bit limiter.
- **INPUT** (per track, read by an FX machine):
  - **NEIBOR**: the track before. Track 4 hears track 3, which the other DSP sends with its buses, as late as
    those reach the outputs (32 samples after track 4 reaches track 5); before 0.26.1 it heard nothing. Track 1 is the
    first of its DSP and gets that DSP's third track, track 3, two or three blocks late. Nothing hears track 6.
  - **INP A, INP B, INP A+B**: the plug-in's audio input.
  - **BUS AB, BUS CD, BUS EF**: that bus as it stands when the track runs. On tracks 1-3 that is the earlier tracks
    of the group; on 4-6 it is all of tracks 1-3 and the earlier ones of 4-6. A track that also goes out to the
    bus it reads replaces it: an insert.
- **ROUTING**: NORMAL; AB=MIX, all three buses summed on A/B; 6xMONO, track n alone on output n, A to F.
- **MACHINE** (per track): any of the fifteen that 0.25.0 had (VO-6 is not among them here; it is in Mono Super). The track's SYN knobs take that machine's defaults; between an
  instrument and an effect, AMP's DEC and REL go to 64 or to 127 (an effect is held open). In the editor the
  machine's name at the top left is a button: a click lists the fifteen, a click on one takes it, Up, Down and
  Return work as in the LFOs' lists, and a click elsewhere or Esc closes it.
- **Notes** reach the track of their MIDI channel, 1 to 6. Other channels play nothing.
- **AUTO TRACK CH** (OFF, 1 to 16): the unit's auto track channel. Notes on it play the track shown (the lit TRACK
  button), whichever track has that channel as its own; a note's release goes to the track that got the note, even
  when another is shown by then. It is 1 unless set, where the unit has 9, because a host sends channel 1 unless
  told otherwise: what you play goes to the track you see, and a held step in its editor takes the key as its note.
  With it at 1, track 1 is played by channel only while it is the one shown; set it to 9 or OFF to play track 1 on
  channel 1 at all times, as on the unit. A project saved by 0.24.0 loads with it OFF, as it played.
- **TRACK 1 to 6**, in the editor where a single track has POLY: the track the window shows, the lit one. A click
  on another brings that track's editor in its place, at the same size. It is the EDIT TRACK parameter in the host.
  What an editor holds only while it is open (latched trigs, a setup window, the LFO tab, KEYBOARD CAPTURE's state)
  starts anew with each track.

A track's parameters carry its number in the host: `3 AMP ATK`, in `TRACK 3/AMP`. There is no POLY: on the unit
POLY spreads a track over the six, which is not built here.

What an FX machine makes of the plug-in's input comes out one block (16 samples at 44.1 kHz) late; at other rates
the input is not aligned to the sample.

## The editor

The top row is the unit's data pages: SYN, AMP, FILT, EFX and LFO1-3. The SYN page is titled
with the machine's name, as the unit's OS names it, and an icon. The right
column holds the track's settings, including KIT ASSIGN's VEL and KEY SETUP and the pattern grid, and the bottom row 16 steps: one page of the
pattern, each a pad with its AMP, FILT and LFO trigs in three lanes above it. The editor is 44 points taller since 0.23.0, for the
lanes; a project's saved width opens at the new shape. Pressing an
LFO tab and sliding across the others switches to each one under the pointer.
The top-left corner shows, faintly, the name, the version and the commit the
build came from, such as `Mono Track 0.8.0 (ff94ab5)`. A `+` after the commit marks a build with
uncommitted changes.

While its window has the focus, the editor has a thin light frame, and Esc is the editor's. The letters on the trigs and on REC, ERASE and
CLR LOCKS, and KEYBOARD CAPTURE's ON, are bright only while a key would really reach the editor. With capture on and the focus elsewhere, ON is filled grey, still plainly on.
A button's name above it (POLY, KEYBOARD CAPTURE, VEL, KEY, HPF, LPF) is only its name: a click on it does nothing, only one on the box presses it.
A knob is only as tall as its dial: a drag, a scroll or a click on its name or on its value line does nothing, and a double-click on the value types it.

The window resizes from 0.5x to 2x, keeping its shape, by any edge or corner: an edge follows the pointer,
a corner goes as near to it as the shape allows, and the edges that are not dragged stay where they are. With ⌥ it grows and
shrinks around its centre instead; ⇧ changes nothing, except that a corner goes the shorter of the two ways. Bitwig
corrects each size it is given around the window's top left corner, so where something else should stay, the plug-in moves
the window back. A double-click on the title bar makes the window as large as fits the screen; a second one does not undo that.

Beside the version, faint until the pointer is on it, is the window's size: `SIZE 125%`, or `DEFAULT SIZE` where it has that. A click
opens a menu: 50, 75, 100, 125 and 150% resize this window (those that do not fit its screen are gray), and a window that
would reach over the screen's edge is moved back onto it. The line under them, `Set 125% as Default Size`, makes the present size the
one at which new instances of every machine open. So do projects saved
before 0.8.4 and instances whose editor was never opened. The default is kept in
`~/Library/Application Support/Mono Track.settings`; delete its `editor_width` line to go back to 100%. The project saves each instance's size.
Presets hold no size, where the host says that it is loading one, and undo does not move the window. A project saved by
0.8.4 does not load in an older version, nor does an instance whose DEFAULT kept KEYBOARD CAPTURE off in one older than 0.17.7.

The menu's last line, **Hide Precise Values**, leaves only the Monomachine's own numbers: it hides the LFOs' cycles (in their tabs
too), DTIM's echo and every value in real units, in the editor and in the host's own texts. ENS's intervals and the FM+ ratios are
the unit's texts, so they stay. A typed unit is still understood. It is a setting of every instance, not of the project: kept in the same file
as `hide_precise 1`, and followed at once by every editor in this process and within half a second by those in others. Versions before 0.14.0
drop that line when they save a default size.

The editor runs in the host's process, so it never lets an error out of its drawing: an exception
there would close the host with every plug-in in it. A text it cannot draw (the system returned no font
or colour) is skipped, and the editor is drawn again 0.1 s later. Both cases are written to `~/Library/Logs/Mono Track.log`,
at most 200 lines per process. Before 0.8.1, a missing font closed Bitwig's plug-in host. Under heavy load macOS now and
then returns no font for a few milliseconds, so since 0.8.6 the editor asks for each font once and keeps it; until then a
skipped text could stay blank.

Each edit of the pattern (a trig, a lock, CLR LOCKS, PST, PST LOCKS, SPEED, LEN, a pattern's PST) is a named step in the
host's undo list (CLAP's `clap.undo/4`, with a state snapshot), and a drag or a scroll is one step.
The pattern is not made of parameters, so a host that rebuilds a plug-in from its undo history
needs these steps. Bitwig does that after its plug-in host crashes. Before 0.8.1 the editor only marked the state dirty,
and such a rebuild brought back the knobs but not the trigs, locks or SCALE. Hosts without
`clap.undo/4` are still told the state changed.

Each LFO tab shows its LFO: the wave it plays over one cycle, on a zero line,
and a dot where it is now, trailing a short light-blue plume. The wave is drawn from its shape rather than from
samples, so it stays clean at any speed. RND shows its eight steps as they are
played. From about 4 cycles a second, where a moving dot starts to flicker, the
dot fades out and the whole wave fades to pink; from 12 the graph is pink and
holds still. With DPTH at 0 the graph is dimmed. Under its name the tab has the LFO's cycle as a note
value, which SPD shows in full (see the LFO controls below).

In HOLD the LFO keeps running unheard, and it sends the value its last trig sampled.
The graph shows that sample as a dot on the wave, where the LFO was when it was taken.
The dot stays there until the next trig, at any speed. A faint ring runs on where the LFO is
now, which is where the next trig will sample it. Before the first trig there is no dot, and
the LFO sends 0. In POLY each voice holding a key has its own LFOs and its own sample,
so there is a dot for each of them. The newest voice's dot is the largest and is drawn on top.
The ring follows the newest voice. Once every key is up, only the newest voice's dot is
left, though released voices keep sounding through their release.

The ring in an LFO tab's top-left corner is the LFO's pin. Drag it onto a knob's dial to make that knob
the LFO's destination; it sets PAGE and DEST. The pointer is an open hand over the ring and a closed
hand while it holds the pin.
- While you drag, the knob under the pin is already the destination, so you hear it. Dropping
  keeps it. Over anything else the LFO points where it did before. Dropping there, pressing Esc or
  closing the editor leaves it so.
- A tab under the pin opens its LFO's knobs, so one LFO can go to another's, or to its own. When the drag
  ends, the pin's own tab shows again.
- **PTCH** has no knob, so a spot for it appears beside the tabs during the drag. It keeps DEST's
  range if the LFO was on PTCH already, else sets 2OCT. Everything the pin cannot go to is gray.
- While a trig is held, the pin writes PAGE and DEST locks to the held steps instead. If the holds
  change, the drag ends there.
- A right-click or ctrl-click on the ring takes the pin with no button held: it follows the pointer until you
  click a knob or PTCH, and the press drops it there. A click anywhere else does nothing. Another right-click or
  ctrl-click, or Esc, puts it back; on another LFO's ring it takes that pin instead. Outside the window it is over
  nothing, and it goes on when the pointer returns, even if another window had the focus meanwhile.
- A destination the pin only hovers over is heard but not saved: a project saved meanwhile has the old one.
  If the host loads a state meanwhile, as an undo may, the pin is gone and the loaded PAGE and DEST stay.
- The whole drag is one undo step, "LFO1 to FILT BASE". The host is not told of the knobs passed over,
  so they are not recorded as automation. Nor is the drop: the host reads the new PAGE and DEST, as after a preset.

On a knob, the needle is the stored value. An amber arc goes to a lock sounding
now, and a violet arc shows what the host's modulation adds.

A knob's or slider's value lights up under the pointer. Double-click it to type
a new value, in any form the knob reads: a number, a name (AMP, VOL, 1OCT),
a ratio (3/2, 1/8), Hz, on SPD and DTIM a length (1/4, 1/8T, 250 ms), or any unit the knob shows (8 Hz, −20 dB, 2:1, +2 oct). Enter or a click elsewhere takes it, Esc drops it, and
text that reads as no value beeps and stays. While a step is held, the typed
value is that step's lock. On an LFO's TRIG and WAVE the double-click opens a list of every value instead, the one shown ticked and where the
value was: a click on a line sets it, or locks it, as a typed value is; Up and Down move the lit line and Return or Enter picks it; Esc or a
click elsewhere closes it. Opened for held trigs, it goes when the last of them is let go. It is drawn in the editor, not a menu, so other
keys never move it, and a trig held by its key stays held while you choose. A double-click on a knob's dial resets it.

A scroll turns the knob (on its dial), slider or LEN under the pointer. Up, by a wheel or two fingers, is clockwise and more, whatever macOS's
natural scrolling is set to. A tool that inverts the wheel by itself may turn it round.

**Trigs** run on the host's transport, one per sixteenth note at 1X, and follow
its position. As on the unit, a step holds three trigs, AMP, FILTER and LFO, a
pitch and a NOTE OFF, and plays them the way the unit's sequencer does: through
the same note and controller handling as notes from MIDI, so POLY, its chords and
PORT treat them alike.

- **A pitch with all three trigs** is a note at velocity 100. It lasts until the
  next one, or a NOTE OFF step: the sequencer sends the note-off of the note it
  holds before the next note, so it never plays legato. HOLD and DEC usually end
  the sound before that.
- **Some of the trigs with a pitch** move the pitch without the missing ones: with
  FILTER alone the oscillator goes to the new note under the sound already playing.
- **Trigs with no pitch** (pitchless) restart what they name; the last pitch goes on.
- **A trigless step with a pitch** moves the pitch alone.
- **NOTE OFF** ends the note the sequencer holds, or, with none, releases the AMP
  envelope.
- **Locks end at an AMP trig**, as on the unit.
- MIDI TRIGS (below) are the host's notes' alone; a step's trigs are its own.

The editor shows each step's LED in the unit's colours with all three trigs
selected: red for all three, green for some or none (a trigless step, or locks),
yellow for NOTE OFF. A step's note shows under its key, `+2` after it for a chord of
two more notes. Above the pads the three lanes, AMP, FILT and LFO, show and set each
trig on its own, as the unit's TRIG SELECT on AMP, FILTER or LFO does, with no TRIG
SELECT to switch: every lane is there at once.
Patterns of 0.21 and older keep their trigs as FILTER and LFO, with no pitch:
they sound as they did, but those trigs no longer end locks (MIDI notes still do,
with NOTE ENDS on).

| Do this | To get this |
|---|---|
| Click a step | Place a trig on all three, with the last note played through MIDI (C4 before one), or take its trigs away |
| Shift-click a step | Place a NOTE OFF, or take it away, as the unit's FUNCTION + TRIG |
| Hold a step and play a note through MIDI | That note on the step, with all three trigs; several held steps take it together. Keys played while that one is still down are a chord's, up to five more notes, which sound in POLY |
| Click a cell in the AMP, FILT or LFO lane | That trig of the step alone, on or off; no pitch comes with it, and a NOTE OFF there goes |
| Up and Down, or Left and Right, while holding steps | Their notes a semitone, or an octave, up or down, as the unit's arrows while a [TRIG] is held. A step with no note takes the last one played first. With no step held the arrows stay with the host |
| Press and hold it | See its locks without changing it |
| Right-click or ctrl-click it | Latch the hold, so the mouse is free. Several can be held. Do it again to release, or press Esc to release all of them. Closing the window releases them too. |
| Turn a knob while holding | Lock that value to the held steps. The stored value does not change. A drag or scroll belongs to the trigs held when it began: if they change, the rest of it does nothing, including a trackpad's momentum. |
| Click a knob's dial while holding | Lock it at its value, or remove its lock. A click on its value does nothing, so a double-click there types the lock and leaves the lock as it was. |
| **CPY** / **PST** under a selected trig | Copy the step's trigs, its note, its chord and all its locks, or replace this step with the copy, as the unit's NOTE COPY. A trig is selected by a right-click latch or a held key. PST is gray until something is copied, and CPY is gray on an empty step. The copy lasts while the plug-in is loaded and is not saved with the project. |
| **CLR LOCKS**, or the `D` key | Remove all locks from the held steps |
| **REC**, or the `A` key | Live recording: see below. A press turns it on or off. Held down for longer than 0.25 s, it is on only until it is let go. |
| **ERASE**, or the `S` key (held, while REC is on) | Take the trig and all the locks off every step the playhead comes to. |
| **DEFAULT**, beside KEYBOARD CAPTURE | Lit while KEYBOARD CAPTURE is not as this instance's editor opens: a click makes it open that way, on or off. It is this instance's, kept in the project as the window's size is, and not in a preset; other instances open with it on. |
| **NOTE ENDS** (on by default) | A MIDI note ends the locks of earlier steps. Off, only a trig or Stop ends them, as on the unit. |
| **KEYBOARD CAPTURE** (on when the editor opens, unless DEFAULT kept it off in this instance) | `12345678` and `QWERTYUI` act as the 16 trigs of the page shown: tap to toggle, hold to edit. `A`, `S` and `D` under them are REC, ERASE and CLR LOCKS. They follow the key's position, so any keyboard layout works. Other keys stay with the host. The editor takes keys only while its window has the focus, which any click in it gives, a right-click too; off, every key but Esc stays with the host. What a key holds (a trig, ERASE, REC) ends when Cmd goes down, since macOS does not report releases while it is. |
| **Esc** | Put back a pin being dragged, else close the SETUP window if one is open, else release every latched trig, else let go of a selected page, else ask the host to close the editor: one thing a press. While a value is typed, Esc only drops it. It works with KEYBOARD CAPTURE off too. A host that refuses gets the key. Bitwig 6.1 answers a plug-in's close request by closing the window but leaves the device's window button lit, so there Esc presses the window's own close button. |

**REC** is the unit's LIVE RECORDING, for locks. While it is on and the host plays:
- **Turning a knob** (dragged, scrolled, typed or reset) locks its value on the nearest step: this one in the step's first
  half, the next one in its second. At 2X and 3/4X it turns to the next step after 2 of the step's 3 or 8 MIDI clocks, as the
  unit does. A step with no trig becomes a trigless one.
- **Holding a knob down** locks every step the playhead comes to, turned or not. Until it is let go, no old lock, note or
  trig takes its value away.
- **A scroll holds its knob as a drag does**: on a trackpad until the fingers are lifted and the glide after it has ended,
  with a wheel until 0.25 s after the last notch. One knob is held at a time, so nothing scrolls while one is dragged.
- **ERASE** is the unit's NO key. It goes first: a knob held down at the same time still locks the step.
- **The host hears nothing of it.** The parameter stays where it is and no automation is written. What you turn sounds
  at once, as a lock does, until a note or a trig ends it. A knob starts from what sounds, the host's modulation aside.
- **With a step held**, a knob locks that step instead, as always. Switches, TRK LV and the SETUP windows are the host's as ever.
- **The host's Stop ends recording**, as the unit's STOP does. So does REC, closing the editor, and loading a state. REC
  pressed while the host is stopped waits for it to play. Until then knobs work as usual.
- **One pass is one undo step**, told to the host when recording ends. If you edit the pattern in some other way
  meanwhile, that edit's step has what was recorded up to it.
- REC flashes while it records. It is not saved.

Trigs are not recorded, since they play no notes yet.

**VEL** and **KEY SETUP** are the unit's KIT ASSIGN window, its KEY VEL and KEY
TRK tabs. Each opens a small window over the LFO page and its tabs with two rows of **PAGE**,
**DEST** and **ADD**. KEY's also has **HPF** and **LPF**, the filters' key
tracking. Click SETUP again, the ×, or anywhere outside the window to close it.
While a window is open, the rest of the editor ignores the mouse.

Each row adds the note's velocity (VEL) or note number (KEY), times ADD, to the
parameter that PAGE and DEST pick, as the unit does:
- **PAGE and DEST** read as an LFO's. PTCH's DEST is the range.
- **ADD** runs from −64 to +63. At velocity or note 127 and ADD +63 a parameter
  moves 125 steps, and PTCH moves by about its range: 1/12 is +1.007 semitones.
  On PTCH its text has how far it moves the pitch at velocity or note 127, as `+63 (+12.1 st)`.
- **Defaults** are a cleared kit's: VEL row 1 on AMP VOL, KEY row 1 on the
  first SYN knob, both rows 2 on PTCH 1/12, all at ADD 0, so nothing changes
  until ADD is turned. HPF and LPF are on.
- **POLY:** each voice uses its own note's velocity and key.

**SCALE** sets up the pattern, as the unit's SCALE key and SCALE SETUP window do.
A pattern has 2 to 64 steps in pages of 16, and the pads show one page.

| Do this | To get this |
|---|---|
| Drag or scroll **LEN** | Set the length, 2 to 64 steps. Shift for fine. Double-click for 16. |
| Click the speed (**1X**) | Cycle 1X, 2X, 3/4X and 3/2X. A step is then a sixteenth, a thirty-second, an eighth-note triplet or a sixteenth-note triplet. |
| Click page **1** to **4** | Show that page on the pads. A page past the end extends the pattern to the end of that page, as the unit's SCALE setting does. |
| Press a page and slide across the others | Show each page under the pointer, as the LFO tabs do. The slide only reaches pages the pattern has; it never extends it. |
| Double-click page **1** to **4** | End the pattern with that page: 16, 32, 48 or 64 steps. The steps after it stay, dimmed. |
| Right-click or ctrl-click page **1** to **4** | Show and select that page: its button turns amber, and **CPY**, **PST** and **PST LOCKS** appear above the pages. They are for the page shown, so a click on another page moves them there. Do it again to let go, or press Esc, or close the window. A page past the end cannot be selected; a click extends the pattern first. |
| **CPY** | Copy the page, as the unit's TRACK PAGE COPY does: all 16 steps, past the pattern's end too, their trigs and all their locks, a trigless step's included. Gray on a page with nothing on it. |
| **PST** | Replace the page shown with the copy: nothing that was on it stays. One undo step. |
| **PST LOCKS** | Replace only its locks and leave its trigs. One undo step. Not on the unit. |

A page's copy and a step's copy are kept apart. Like the step's, the page's copy lasts while the plug-in is loaded and is
not saved with the project. A page is 16 steps: one bar only at 1X, half a bar at 2X, one and a half at 3/4X.

When the pattern grows onto a page that holds nothing, that page is filled from a
lower one, as on the unit: page 2 from page 1, page 3 from page 1, page 4 from
page 2. A page that holds anything is kept. Steps past the end are dimmed, and
they stay in the pattern when it gets shorter. While the playhead is on a page,
that page's button is outlined white, with a tick where the playhead is. If the
pattern gets shorter than the page shown, the pads go back to page 1, as the
unit's do. Showing another page lets go of latched and keyboard holds.

**The LED bar above each trig** is red for a trig and green for a trigless step
(locks but no trig), the unit's colours. Its seven cells are the seven data
pages, and a page with a lock on that step turns amber. A step with locks pulses,
in place of the unit's rapid flash. A white line marks the playing step.

**A blue line below a trig** appears when a MIDI note lands on that step during
playback, and fades.

**While a trig is held**, its locked knobs get an inverted amber label, like the
unit's inverted LCD field, and show the locked value. A faint dot near the knob's
centre marks the stored value, so you see how far the lock moves away from it. All
other knobs dim. The
section titles and LFO tabs count the locks they hold.

**MIDI TRIGS** (AMP, FILT, LFO, all on by default; AMP was SYN before 0.23.0) choose what a
MIDI note trigs: the machine and AMP envelope, the filter envelope, and the LFOs. With AMP
off, a note only sets the pitch. A step's trigs are its own lanes'.

## Patterns

Each instance has 128 patterns, A01 to H16, as the unit's eight banks of sixteen. A pattern holds its trigs, its locks, LEN
and SPEED. The kit, every knob, is the instance's own and stays as it is when the pattern changes. The editor shows and edits the
pattern playing.

**PATTERN BANK** (A to H) and **PATTERN NUMBER** (1 to 16) pick the pattern: C05 is BANK C and NUMBER 5. They are two
parameters so that automation draws each in a few steps. In the editor the PATTERN button, in the right column, reads the
pattern playing, and `A01 → A05` while a change waits. A click opens a grid of all 128, banks A to H down and 1 to 16 across,
where VEL and KEY SETUP open:
- the pattern playing is lit, the one waiting is outlined and pulses, and those with something in them are filled;
- a click on one picks it, as setting BANK and NUMBER does, and moves the blue frame there; the grid stays open, so the next one
  can be tried at once;
- a right-click or ctrl-click, or the arrow keys, move the frame, and Return picks the pattern in it;
- CPY copies the framed pattern and PST replaces the framed one with it: trigs, locks, LEN and SPEED, one undo step. An empty
  pattern has nothing to copy;
- CHANGE, at the bottom right, is PATTERN CHANGE: AT END or NOW, the one in use lit;
- Esc, the ×, a click outside it or the PATTERN button close it.

BANK and NUMBER are also in the host's device panel and on the TRACK remote-control page, for automation and modulators. A
modulator's amount is shown by the host as a share of the parameter's range: one pattern up is 1/15 of NUMBER's (0.067), one
bank 1/7 of BANK's (0.143). A pick in the grid from another bank sets BANK, then NUMBER.
**PATTERN CHANGE** says when a new one starts:

- **AT END** (the default), as on the unit: while the host plays, the change waits until the pattern playing has played to its end.
  The new one then starts on its step 1, with its own length and speed. The unit's step counter passes the end one MIDI clock
  (a 96th note) before the next bar's first step, so the change must come before that. Automation set on the bar line where the
  old pattern ends comes one time round too late; set it anywhere in the pattern before. Asking for the playing pattern again
  takes a waiting change back.
- **NOW**: the pattern changes now. It is placed where it would be had it played from the start of the song, as after a jump of the
  host's playhead. In a step's first MIDI clock that step plays from the new pattern; later in the step, the next step does.
  Automation on a bar line works as drawn.
- Stopped, at a start and after a jump, the pattern changes at once either way. A change on the first sample a start plays, which
  is how hosts send automation at a start, is in before the first step.

A project holds every pattern that has something in it: a trig, a pitch, a lock, a length other than 16 or a speed other than 1X.
Until a pattern other than A01 has something, or BANK, NUMBER or PATTERN CHANGE is moved, it is saved as older versions save it;
after that it does not load in versions before 0.21.0. Once a step has an AMP trig, a NOTE OFF, a pitch or a chord, the project
(state version 11) loads only in 0.22.0 and later. Older projects load into A01; one saved by 0.19.0 to 0.20.1 keeps its pattern,
whose single PATTERN parameter is now BANK and NUMBER. Automation drawn for that PATTERN now moves BANK.

## Signal flow

The order is the kernel's, per 16-sample block:

```
note + PORT glide + TUNE + master tune + LFO/bend pitch
        │
        ▼
     machine ─► EQ ─► filter (HP + LP) + DIST ─► AMP (envelope, VOL, PAN) ─► SRR ─► [ENS chorus]
                        ▲                                                             │
     filter envelope ───┤                                                     dry ────┼──► delay
     key tracking ──────┘                                                             ▼      │
                                                                                    LEVEL ◄──┘
                                                                                      │
                                                                                 24-bit limit ─► out
```

LEVEL scales the delay's echoes too, as on the unit. Key tracking follows the
whole pitch (glide, TUNE, LFO on PTCH, bend, master tune), so a pitch LFO also
sweeps a key-tracked filter.

## Remote-control pages

Bitwig's remote controls have the unit's seven data pages, and an eighth for
the track's own settings. All knobs can be automated and modulated.

| Page | Knobs |
|---|---|
| **SYN** | The machine's eight knobs, with the unit's names (below). Knobs a machine does not read are left out. |
| **AMP** | ATK HOLD DEC REL DIST VOL PAN PORT |
| **FILT** | BASE WDTH HPQ LPQ ATK DEC BOFS WOFS |
| **EFX** | EQF EQG SRR DTIM DSND DFB DBAS DWID |
| **LFO1, LFO2, LFO3** | PAGE DEST TRIG WAVE MULT SPD INTL DPTH |
| **TRACK** | LEVEL, LP KEY, HP KEY, BEND, MASTER TUNE, POLY, PATTERN BANK, PATTERN NUMBER |

SYN by machine:

| Machine | Knobs |
|---|---|
| GND SIN | TUNE |
| GND NOIS | ST RED STON TUNE |
| SWAVE SAW | UNIL UNIW UNIX SUBX SUB1 SUB2 TUNE |
| SWAVE PULS | UNIL UNIW SUB1 SUB2 PW PWAD PWRS TUNE |
| SWAVE ENS | PCH2 PCH3 PCH4 WAVE PW CHRL CHRW TUNE |
| FM+ STAT | 1FRQ 1FIN 1ENV 1FB 2FRQ 2VOL TONE TUNE |
| FM+ PAR | 1FRQ 1ENV 2FRQ 2ENV 3FRQ 3ENV TONE TUNE |
| FM+ DYN | 1FRQ 1FEN 1VOL 1VEN 2FRQ 2ENV 2FB TUNE |
| THRU | INP |
| REVERB | DEC DAMP GATE MIX HP LP INP |
| CHORUS | DEL DEP SPD MIX FB WID LP INP |
| DYNAMIX | ATK REL THRS MIX RAT GAIN RMS INP |
| RINGMOD | WAVE EXT MIX INP |
| PHASER | CNTR DEP SPD MIX FB WID INP |
| FLANGER | DEL DEP SPD MIX FB WID INP |

Values read as on the unit's display, taken from the knob descriptors in its
main OS:

- Knobs the unit shows as −64 to +63 read as the value − 64: TUNE, PW on PULS
  and ENS, 1FIN on FM+ STAT, 1FEN and 1VEN on FM+ DYN, INP on CHORUS, DYNAMIX,
  RINGMOD, PHASER and FLANGER (not on THRU and REVERB), CNTR on PHASER, FB on
  PHASER and FLANGER, DIST, PAN, BOFS, WOFS, EQG and DSND. Their centre reads 0.0, with no sign, as KIT ASSIGN's ADD reads 0.
  All others read 0–127.
- NOIS's STON and PULS's PWRS read OFF or ON (64 and up).
- FM+ STAT's and PAR's 1FRQ, 2FRQ and 3FRQ read the listed ratio, 1/64 to 4.
- FM+ DYN's 1FRQ and 2FRQ read their ratio as the unit writes it: a fraction
  for the listed ratios ("1/4", "9/64"), else three decimals below 1 and two
  above, cut off (".046", "1.33"). At 127 they read 2.0 and 4.0, like the
  unit's display; the ratios there are 1.98 and 3.94.
- ENS's PCH2, PCH3 and PCH4 show each oscillator's interval to the first in
  semitones. Equal-tempered steps read as whole semitones ("+7 st"), and the
  just intervals show their cents and the ratio the unit names them by
  ("+7.02 st (3/2)", "-3.86 st (4/5)"); the editor puts the ratio on a second
  line. The unit writes the steps "+07". At unison the oscillator is muted, so
  the knob reads OFF.

Typed values work the same way: semitones or a ratio such as "3/2" on ENS, a
ratio such as "3/16" or "1.5" on the FM+ frequencies, OFF or ON.

On two kinds of knob the unit's display names a different step from the one it
plays, and the plug-in names the step that plays:

- **ENS PCH2-4.** The display picks the interval as knob × 33 / 128 rounded
  down; the DSP's table is centred, half a step earlier. On 64 of the 128 knob
  values the display names the interval below the one that sounds.
- **FM+ STAT and PAR xFRQ.** The display's list has 5/32 in the wrong place
  (after 3/8), so from 27 to 53 it names the next ratio up. The DSP also picks
  one step higher than the display at 5, 21, 37, ... 117 (every 16).

Both come from reading the main OS and the DSP code; they were not checked on a
unit.

The LFO controls:

- **PAGE**: PTCH, SYNT, AMP, FILT, EFFX, LFO1, LFO2, LFO3, MIDI. MIDI has no
  effect here, since a plug-in has no MIDI track to send to.
- **DEST**: the knob on that page, shown by name. On PTCH it is the range,
  1/12 to 16OC; on MIDI, LEN VEL PB PCHG CC 1-4.
- **TRIG**: FREE, TRIG, HOLD, ONE, HALF. A note is the LFO trig.
- **WAVE**: TRI, ITRI, SAW, ISAW, SQR, ISQR, EXP, IEXP, RMP, IRMP, RND.
- **MULT**: 1X to 64X. **SPD**, **INTL** and **DPTH**: 0–127.
- **DPTH on PTCH** has how far the LFO moves the pitch beside its number, by DEST's range, as `127 (±3.07 st)`; below a semitone in cents.
  127 is ±26 ct at 1/12, ±51 ct at 2/12, ±1.79 st at 7/12, ±3.07 st at 1OCT, and twice that for each range above, to ±49.1 st at 16OC.
  EXP and RMP only raise it (`+`), IEXP and IRMP only lower it (`−`), and RND goes half as far. It goes by DEST as it sounds, and by PAGE and WAVE as stored.
- **INTL** (interlace) switches the LFO off and on in turn; its text has one cycle of both, as SPD's: `6 (≈1/4 +1%)`, `off` at 0, in ms under 30 ms.
  A cycle is 2 × (2028994560 / (1024 × INTL) / tick + 1) steps of 96 samples, the tick being 24 × BPM: the main OS's timer, which takes a step more
  at each turn. So it follows the tempo, but for that step. At 120 BPM: 1 is ≈1.5 bars, 6 ≈1/4, 32 ≈3/64, 64 ≈3/128, 127 27.9 ms. It is typed as SPD is.

SPD's text has the LFO's cycle beside the number, in the host as `64 (2 bars)` and in the editor on a
second line. One cycle lasts 512 / (SPD × MULT) beats:
- **A bar or longer** it reads in bars of the host's time signature: `1 bar`, `1.28 bars`.
- **Shorter** it reads as the nearest note value, straight (`1/4`), dotted (`3/16`) or triplet (`1/8T`),
  and how much longer or shorter the cycle is: `≈1/4 −6%`. No dotted note can be met exactly; SPD 85 is
  0.4% off.
- **≈** marks every reading that is not exact.
- **From 12 cycles a second** it reads in Hz, as the graph is then pink. At 120 BPM that is 1/16T and faster.
- **SPD 0** reads `stopped`.
- In the editor the cycle is of what sounds: a held step's locks, a sounding lock and the host's modulation
  count, but not another LFO's. The host's text has the stored MULT.
- Outside 30–300 BPM the LFOs run at 30 or 300, as everything on the unit does, so there the note
  values and bars are not the host's.

Typed into SPD in the editor, a cycle picks SPD and MULT: `1/4`, `3/16`, `1/8T`, `1/8.` or `1/8d`
(dotted), `2 bars`, `5 Hz`, `250 ms`. It takes the nearest pair; of equally near ones it keeps MULT as it is, else
takes the lowest MULT, where SPD is finest. Where MULT changes too, both are one undo step and, like
the pin's drop, not recorded as automation. While a step is held they are that step's locks, MULT's only if it
changes. A plain number is SPD's own. A host types one parameter at a time, so there a cycle picks only
SPD, for the MULT there is, and is refused if that cannot reach it.

DTIM's text has how far apart the echoes are, in the host as `63.0 (1/4)` and in the editor on a second
line. The echo comes (DTIM + 1) / 256 of a whole note after the sound, so 63 is a quarter note and the
default 64 is 1.6% longer: `≈1/4 +2%`.
- It reads as SPD's cycle does: the nearest note value, with `≈` where it is not exact, or bars. The longest,
  127, is 1/2, so bars appear only in short time signatures such as 2/4.
- Straight notes are exact from 1/256 (0) to 1/2 (127) and dotted ones from 3/256 (2) to 3/8 (95): `1/8` is 31,
  `3/16` is 47. Triplets never are: `1/8T` is nearest at 20, 1.6% short.
- **Under 30 ms** it reads in milliseconds: such an echo runs into the sound. At 120 BPM that is DTIM 0 to 2.
- The delay rounds DTIM to a whole number, 63.5 to 64, and the text goes by that.
- In the editor it is of what sounds: a held step's lock, a sounding lock and the host's modulation count, but
  not an LFO. The delay glides to a new time, so for a moment after a move the echo is not there yet.
- Outside 30–300 BPM the delay runs at 30 or 300, as the LFOs do.

Typed into DTIM, in the editor or the host, a length picks the nearest DTIM: `1/4`, `3/16`, `1/8T`, `1/8.`,
`0.5 bars`, `250 ms`, `4 Hz`. One out of reach is refused. A plain number is DTIM's own. While a step is held it is
that step's lock.

The FX machines' knobs have what they do beside their number, in the host as `64.0 (8.00 Hz)` and in the editor on a second line:

| Knob | Shows | 0 | 32 | 64 | 96 | 127 |
|---|---|---:|---:|---:|---:|---:|
| INP, all seven | dB | −∞ | −12.0 | 0.0 | +7.0 | +11.9 |
| PHASER, FLANGER SPD | Hz; under 0.1 Hz the period, as `32.3 s` | stopped | 2.00 | 8.00 | 18.0 | 31.5 |
| CHORUS SPD | the same, 16 times slower; 0 to 2 stand still | stopped | 0.12 | 0.50 | 1.12 | 1.97 |
| CHORUS DEL | ms | 0.36 | 5.99 | 11.6 | 17.2 | 22.7 |
| FLANGER DEL | ms, in whole samples | 0.05 | 5.85 | 11.6 | 17.4 | 23.0 |
| CHORUS, FLANGER DEP | ± ms around DEL, so it changes with DEL: at DEL 64 | 0 | 2.8, 2.9 | 5.6, 5.8 | 8.4, 8.7 | 11.2, 11.5 |
| PHASER CNTR | Hz of the middle of its three notches, with no sweep or feedback | 0 | 4.52k | 11.0k | 17.5k | 21.9k |
| PHASER FB | % | −100 | −50.0 | 0.0 | +50.0 | +98.4 |
| FLANGER FB | % | −99.0 | −50.3 | 0.0 | +50.3 | +99.0 |
| CHORUS FB | %, always inverted | −0.8 | −25.8 | −50.8 | −75.8 | −100 |
| PHASER, FLANGER WID | degrees between the LFOs of left and right | 0 | 45 | 90 | 135 | 179 |
| CHORUS WID | the same | 0 | 22 | 45 | 68 | 89 |
| DYNAMIX ATK, RMS | ms to within −20 dB of where it goes | 0.25 | 0.94 | 3.54 | 13.3 | 48.0 |
| DYNAMIX REL | the same, only while the level falls: see below | 2.5 | 7.0 | 19 | 54 | 145 |
| DYNAMIX THRS | dB of power, after INP. 0 dB is a full-scale square wave, and a full-scale sine −3 dB | −75.3 | −57.2 | −39.1 | −21.1 | −3.6 |
| DYNAMIX RAT | n:1 | 1.00 | 1.33 | 1.99 | 3.95 | 85.6 |
| DYNAMIX GAIN | dB | 0.0 | +24.6 | +36.2 | +43.2 | +48.0 |
| REVERB DEC | time to −60 dB | 0.40 s | 0.72 s | 1.29 s | 2.31 s | 4.00 s |
| REVERB GATE | ms it holds after the last rise | 0 | 92.9 | 372 | 836 | off |
| REVERB HP | Hz where it is 3 dB below its top | 15.5 | 104 | 693 | 4.25k | 9.76k |
| REVERB LP, CHORUS LP | Hz where it is 3 dB down; `open` where that is nowhere | 15.5 | 104 | 695 | 4.70k | open |
| MIX: REVERB, CHORUS, DYNAMIX, PHASER, FLANGER | % of the wet, (1 − MIX) × dry + MIX × wet | 0.0 | 25.0 | 50.0 | 75.0 | 99.2 |
| RINGMOD MIX | % of the sound ring-modulated: the input at 127/128 − MIX, the ring at MIX | 0.0 | 25.2 | 50.4 | 75.6 | 100 |
| PHASER DEP | octaves the middle notch sweeps across, around CNTR: at CNTR 64 | 0 | 0.93 | 1.96 | 3.33 | 8.64 |
| REVERB DAMP | Hz: the longest delay line's corner to the shortest's | open | 3.0–6.3k | 888–2.8k | 293–1.5k | 106–821 |
| RINGMOD WAVE | sine to triangle (64) to square, and how far | sine | tri 50% | tri | sqr 50% | sqr 98% |
| RINGMOD EXT | % of the carrier that is the external input | 0.0 | 25.2 | 50.4 | 75.6 | 100 |

- They come from the machines' own arithmetic, rounding included: DEC, HP, LP, and DYNAMIX's ATK, REL and RMS go in whole steps, cut off (63.9 is 63), DEC's in steps of two.
- **REL has no one time.** The gain moves with ATK's time, except on samples where its target has just risen, and those take REL's. So REL is
  heard while the level falls step by step, which the text calls `rise`, the gain's. A sudden drop to silence lets go at ATK's time.
- **DEC** is the delay lines' own time. Measured, the tail takes that long from 90 Hz to 3 kHz, within 7%, at DAMP 0. Above it dies faster: at 8 kHz in
  96% of the time at DEC 0 and 74% at 120, so with every frequency together it takes 4 to 9% less.
- **The filters' 3 dB points are measured ones.** The machines' table is made for two poles in a row, and these filters have one, so they are 1.55 times higher than
  that table's frequencies. HP also lowers the whole reverb, by 0.4 dB at 64 and 15.6 dB at 127.
- **A knob turned up** stops just short of its value, as on the unit, so where it goes in whole steps it plays one step lower than its text. Turned down, or loaded, it plays what it says.
- **MIX** is a straight crossfade, measured on each machine: the output moves along a line with it, and on REVERB and CHORUS, whose wet comes later, an impulse's
  first sample is the dry's share. DYNAMIX's wet is the compressed sound, PHASER's and FLANGER's already have some of the dry in them.
- **PHASER DEP** goes by CNTR, its locks and modulation too: the sweep is CNTR' ± DEP × (1 − |CNTR'|) in the stages' coefficient, so it narrows towards CNTR's ends.
- **DAMP** is a one-pole low-pass in each of the delay lines, each its own: the text has the longest line's corner and the shortest's (the last two lines share one),
  from their coefficients, as DEC's time is. The tail darkens between them.
- **RINGMOD's WAVE** is a triangle at 64, measured: its 3rd and 5th harmonics are 18 and 28 dB down, a triangle's 19 and 28. Above 64 it fades into a square at a
  fifth of the level. The blends are measured as lines between their sounds, on each machine.
- As SPD's and DTIM's, in the editor they are of what sounds: a held step's lock, a sounding lock and the host's modulation count (DEL's on DEP too), but not an LFO.

AMP, FILT and TRK LV have the same on every machine, TRK LV between its name and its number:

| Knob | Shows | 0 | 32 | 64 | 96 | 127 |
|---|---|---:|---:|---:|---:|---:|
| AMP ATK, FILT ATK | time to full, from nothing | 0.73 ms | 10.5 ms | 152 ms | 2.21 s | 30.1 s |
| AMP HOLD | a note value: HOLD / 32 beats | none | 1/4 | 1/2 | 3/4 | ≈0.99 bars |
| AMP DEC, REL | time to −60 dB | 23.2 ms | 200 ms | 1.71 s | 14.2 s | holds |
| AMP DIST | dB: into the filter below the centre, into the clipper above | −86.1 | −42.9 | 0.0 | +24.2 | +35.5 |
| AMP VOL, TRK LV | dB | −∞ | −24.1 | −12.0 | −5.0 | −0.1 |
| AMP PORT | a note value, the same for any interval | off | 17.3 ms | ≈1/8T | ≈3/4 | ≈6.76 bars |
| FILT BASE, HPF off | Hz: where the high-pass is | 3.64 | 29.1 | 466 | 7.46k | 21.0k |
| FILT WDTH, LPF off | Hz: where the low-pass is, WDTH above BASE | 3.64 | 29.1 | 466 | 7.46k | open |
| FILT BASE, HPF on | octaves above the note | −2.00 | +2.00 | +6.00 | +10.0 | +13.0 |
| FILT WDTH, LPF on | the same | −2.00 | +2.00 | +6.00 | +10.0 | open |
| FILT DEC | time from full to nothing, in a straight line | 23.2 ms | 142 ms | 862 ms | 5.26 s | holds |
| FILT BOFS, WOFS | octaves the envelope at full moves them | −14.0 | −3.50 | 0 | +3.50 | +13.6 |

- **BASE and WDTH** read in Hz or in octaves from the note, each by its own switch, HPF and LPF in KEY SETUP. Eight steps are an octave. From the note, BASE 16 is the note itself (`0 oct`),
  24 the octave above, 32 two octaves, its fourth harmonic. The envelope's BOFS and WOFS are not in them. WDTH's text follows BASE, its locks and modulation too.
- **The filter goes from 3.64 Hz to 21 kHz**, so BASE 0 to 8 are one place without the tracking, and so is all from 108. WDTH reads `open` where the low-pass is at its top; with the tracking,
  where it is on every note.
- **HOLD and PORT** follow the host's tempo and bar as DTIM does, and read in ms under 30 ms. HOLD counts in blocks and comes up to 1 ms short.
- **They round differently**, and the texts go by it: ATK and PORT are cut off to whole steps (63.9 is 63), both DECs and REL go up to the next (63.1 is 64).
- **AMP DEC and REL**, measured: at 126 the sound is down by 60 dB after 91 s. The formula says 112, but the DSP cuts each step off to 24 bits.
- **No value:** PAN, whose signed number is its place (constant power, −3 dB each side in the middle), and HPQ and LPQ, whose resonance follows the cutoff,
  and with the key tracking the note.

So has EFX on every machine (DTIM as above), and the synth machines' SYN:

| Knob | Shows | 0 | 32 | 64 | 96 | 127 |
|---|---|---:|---:|---:|---:|---:|
| EQF | Hz | 31.6 | 160 | 810 | 4.11k | 19.8k |
| EQG | dB at EQF; 63 is flat, not 64 | −29.6 | −14.6 | +0.9 | +20.8 | +36.0 |
| SRR | kHz it samples at | off | 9.37 | 5.21 | 3.67 | 2.81 |
| DSND | dB of the send; from 64 up it is ping-pong | 0.0 | −12.0 | off | −12.0 | −0.3 |
| DFB | % that comes back; above 100 it grows | 0.0 | 50.0 | 100 | 150 | 198 |
| DBAS | Hz where the echo's high-pass is 3 dB below its top | 15.5 | 104 | 693 | 4.25k | 9.76k |
| DWID | Hz where its low-pass is 3 dB down, at DBAS + DWID: with DBAS 0 | 15.5 | 104 | 695 | 4.70k | open |
| TUNE, all but NOIS | cents | −200 | −100 | 0 | +100 | +197 |
| SAW, PULS UNIL | dB against the main oscillator | −∞ | −12.0 | −6.0 | −2.5 | −0.1 |
| SAW, PULS SUB1, SUB2 | dB against their own top | −∞ | −12.0 | −6.0 | −2.5 | −0.1 |
| SAW UNIW | cents the two go down and up | 0 | −13/+14 | −27/+27 | −40/+41 | −53/+55 |
| PULS UNIW | cents either way | 0 | ±6.8 | ±14 | ±20 | ±27 |
| PULS, ENS PW | % of the cycle | 1.0 | 25.5 | 50.0 | 74.5 | 98.2 |
| PULS PWAD | Hz the width goes there and back; under 0.1 Hz the period | stopped | 0.67 | 1.35 | 2.02 | 2.67 |
| FM+ STAT 1FIN | times 1FRQ's ratio | ×0.750 | ×0.875 | ×1.000 | ×1.125 | ×1.246 |
| FM+ STAT 2VOL, DYN 1VOL | dB against 64 | −∞ | −12.0 | 0.0 | +14.0 | +19.0 |
| FM+ 1ENV, 2ENV, 3ENV | to 64 dB against its top; above, the time its envelope falls by 60 dB | −∞ | −12.0 dB | 0.0 dB | 639 ms | 41.4 ms |
| FM+ STAT, PAR TONE | Hz where the modulators are 3 dB down | 20.0 | 134 | 894 | 5.98k | 37.7k |
| SAW UNIX | dB of the inner pair against the outer | −∞ | −12.0 | −6.0 | −2.5 | −0.1 |
| NOIS ST | % wide: each side (1 + ST) / 2 of its own noise and (1 − ST) / 2 of the other's | 0.0 | 25.0 | 50.0 | 75.0 | 99.2 |
| ENS CHRL | % of the chorus, the dry at the rest | 0.0 | 25.0 | 50.0 | 75.0 | 99.2 |
| ENS CHRW | dB each side's chorus is at on the other side | 0.0 | −1.2 | −2.5 | −4.1 | −6.0 |
| ENS WAVE | saw to pulse, and how far | saw | pulse 25% | pulse 50% | pulse 76% | pulse |
| NOIS RED | white (a quarter as loud) to pink (64) to red, and how far | white | pink 50% | pink | red 50% | red 98% |
| SAW SUBX | % of the way to a saw an octave down: every other edge of the main saw raised | 0.0 | 50.2 | 66.8 | 75.1 | 80.0 |
| FM+ STAT 1FB, DYN 2FB | radians the operator's own last sample moves its phase by, at full scale | 0.00 | 0.79 | 1.57 | 2.36 | 3.12 |
| DYN 1FEN | Hz its envelope starts operator 1 off by, in the first block: at 1FRQ 64 | −1.24k | −344 | 0 | +1.38k | +4.86k |
| DYN 1VEN | dB operator 1 starts at, as 1VOL's: at 1VOL 64 | 0.0 | 0.0 | 0.0 | +24.6 | +23.8 |

- **SRR** reads what it samples at, which its images show. A block's first sample comes early, since the phase it carries over loses half of its fraction, so that is
  0.1 to 2.5% more than 44.1 kHz / (1 + 0.1172 × SRR). Some neighbours have the same rate.
- **DWID's** text follows DBAS, its locks and modulation too. A level typed for DSND stays on the side DSND is on; from 0.0 it goes up.
- **TONE** is a low-pass behind each operator and another on their sum, both at 88.2 kHz.
- **2VOL and 1VOL** go up as a square to 64. Above it each adds the operator's sample before, 16 × (knob − 64) / 128 times, so the operator gets louder,
  up to +19 dB at 127. Measured up to a 1.9 kHz operator it is within 0.02 dB, except at 127 on that one, which clips and comes 0.5 dB short. 1VOL's text leaves out 1VEN's envelope.
- **The ENVs** have their top at 64. Above it PAR's grow louder as 2VOL does, which their time leaves out.
- **PW** is without PWAD's sweep, UNIW's inner pair on SAW goes half as far, and EQG, DBAS, DWID and TONE go in whole steps, cut off. SRR and SAW's UNIW round.
- **ST** widens only with STON on, which reads `ON`; off, both sides have the left one's mix. STON and PULS's PWRS have the unit's own `ON` and `OFF`.
- **SUBX** in dB would depend on the note: the oscillator's leaky integrator and DC blocker take 4.7 dB (at 58 Hz) to 7 dB (at 1.9 kHz) more from the octave
  down than from the fundamental, measured. Its share of the raised edges is the same on every note; the octave down grows with it on any one note, measured.
- **1FEN and 1VEN** start where their text says and fall back, faster the further from 64 (so 96 can start higher than 127). 1FEN goes by 1FRQ, below 64 half as far;
  1VEN by 1VOL, with which it can push the level through 0, so it starts inverted: at 1VOL 64 1VEN 0 starts at full level, upside down, and dips through
  silence on its way back.

Typed, in the editor or the host, a value with its unit picks the knob's nearest tenth, or a whole value that reads the same: `8 Hz`, `1.2k`, `250 ms`, `-20 dB`, `35%`,
`2:1`, `90 deg`, `off`; on the SPDs also a period, `2 s`; on HOLD and PORT a length, as on DTIM (`1/8T`, `250 ms`); on BASE and WDTH from the note
`1 oct`, `12 st`, or as times its frequency, `x2` or `2x`; on BOFS and WOFS `-3.5 oct` or `7 st`; on TUNE, UNIW, DPTH and ADD `20 ct` or `1 st`. One out of reach is refused. A plain number is the knob's own. While a step is held it is that step's lock, a whole number.

LFO speed, HOLD, the portamento and the delay time all follow the host's tempo. The FX machines' own SPD does not.

The TRACK page:

- **LEVEL** is the track's level, 127 by default (100 before 0.21.1; a project keeps what it saved).
- **LP KEY** and **HP KEY** are the kit's key-tracking switches, LPF and HPF in
  KEY SETUP, both on by default.

KIT ASSIGN's twelve rows (VEL 1 PAGE … KEY 2 ADD) are host parameters too, in
the module ASSIGN, but on no remote-control page.
- **BEND** is the range of MIDI pitch bend, 1/12 to 16OC, sent as KIT ASSIGN
  JOY R/L would be with PAGE PTCH.
- **MASTER TUNE** is 400.0–499.9 Hz.
- **POLY** turns the plug-in into six whole tracks playing one sound.

## How it behaves

- **Notes.** One voice. The last note held wins, and releasing it returns to
  the previous note still held, with a new trig. Each note-on sets KIT ASSIGN's
  velocity and key, legato notes too, and a return to a held note sets the key
  to that note, as the unit does. A note's velocity is the host's, × 127,
  rounded.
- **POLY.** As on the unit, each of the six voices is a whole track, with its
  own envelopes, LFO phases, delay line and SRR. Notes go through a port of the
  firmware's allocator: a free voice that last played the pitch, otherwise the
  one free the longest, and a seventh note steals the oldest. The voices are not
  scaled down, so a chord can reach the 24-bit limiter. Turning POLY on or off
  releases all notes.
- **Locks.** A lock is applied when the playhead reaches its step, trig or no
  trig, and lands at once with no knob smoothing. It holds until the next MIDI
  note or trig that does not lock that parameter. A note on a locked step keeps
  that step's locks. With NOTE ENDS off, only a trig ends a lock. In POLY a lock
  reaches all six voices. Stop returns every parameter to its stored value.
- **A trig in POLY** restarts the filter envelope and LFOs of one voice only, as
  the firmware does for a pitchless trig.
- **Length and speed.** The playhead moves in MIDI clocks, 24 a beat, through a
  port of the sequencer's clock routine: a step lasts 6, 3, 8 or 4 clocks. While
  playing, a new length takes effect when the pattern next comes round to step
  1, and a new speed at the next step, as on the unit. The unit's quirk is kept:
  on step 1 its step counter takes a new speed at once, while that step's own
  timer still runs at the old one, so a speed change during step 1 can play
  step 1 twice, skip step 2, or play it late. At the start, and after the host's playhead jumps, the pattern stands
  where it would be had it played from the start of the song at its present
  length and speed. It then waits for the next step to begin.
- **Timing.** The main CPU's timing is kept: notes and modulation are taken
  every 48 samples, and knobs glide to their new value in steps every 384
  samples, as they do on the unit.
- **Sample rate.** The track runs at 44.1 kHz. At other rates its output (and
  an effect's input) goes through a windowed-sinc resampler, and the latency is
  reported to the host. At 44.1 kHz the latency is 0 on the instruments and 16
  samples on the effects.
- **Start.** An instrument starts with the AMP envelope idle, an effect with it
  open, and both with the delay at its time. NOIS's red noise and ENS's chorus
  start already run in, as they are long before a first note on the unit.

## Differences from the hardware

- **One track.** The buses between tracks are not here: NEIBOR and bus inputs,
  OUT BUS, AB=MIX and 6×MONO. An FX track's input is INP A+B, the host's stereo
  input; INP A and INP B alone are not offered. SID and WAVE, which read a neighbour's pitch, are
  not among these machines. The output is the track's own, after its 24-bit
  limiter.
- **Live recording** records locks only. On the unit a turn moves the kit's value too; here that is a parameter of the
  host's, and it stays. In POLY the unit records only knobs held down, not turns; here both.
  The unit's knobs turn without being held down; here a drag and a scroll both hold. The unit also has a limit of
  62 locked parameters in a pattern, and after a start it records on the step it last recorded on until the middle
  of the first step.
- **The sequencer's notes** go through the plug-in's note handling as the unit's go through its own, but its MULTI TRIG
  transpose and the KIT's scale for a pitch alone are not ported (both 0 here), nor KIT LEGATO and the TRIG TRACK settings.
  A step with NOTE OFF and trigs together, which the unit can hold, sends only the release here; on the unit the release is
  sent twice and the trigs not at all. A chord on a step with no pitch waits on the unit for the next note; here it is not
  played. The editor makes neither. On the unit MIDI notes do not end locks (turn NOTE ENDS off for that). Not included:
  swing, slide, page clear,
  rotating trigs, song mode's offset and length per row, the arpeggiator, MULTI
  TRIG transpose, and KIT ASSIGN's joystick tabs other than pitch bend (the
  vertical axis, MIRR, their second rows).
- **Where a pattern starts.** The unit starts a pattern at step 1 when PLAY is
  pressed. Here the step follows the host's song position, counted from the
  start of the song.
- **Patterns** hold the sequence only. On the unit each pattern names a kit, loaded when it starts; here the kit stays. There is no
  chaining and no song mode, and no program change in or out. PATTERN CHANGE's NOW is the plug-in's own. On the unit a LEN set while a
  change waits becomes the next pattern's length too (the length setter writes the end the next pattern takes); here each
  pattern keeps its own. The unit's pattern copy takes the kit and the pitches too; here a pattern has neither.
- **Removing a trig keeps its locks** (the step turns green), where the unit
  clears them. Use CLR LOCKS. A hold on an empty step does not add a trig.
- **Page copy** copies no pitches, swing or slide, since there are none. The unit lets an empty page be copied,
  and its paste clears the page when nothing was copied; here CPY and PST are gray then. The unit
  keeps at most 62 lock slots in a pattern over its six tracks, and a paste past that loses locks; here none are lost.
- **SRR just after it is turned down.** The firmware's SRR then reads memory
  belonging to other stages and, on the unit, partly to other tracks. The
  plug-in reads those words as 0. In a stress test with SRR jumping at random,
  0.02–0.1% of samples differed for this reason.
- **Neighbouring tracks' low bits.** AMP reads three low-order words that the
  previous track's delay left in shared memory. Here they come from this
  track's own delay, as in a one-track emulation. The effect is at most one
  LSB of 24. REVERB, CHORUS, DYNAMIX and RINGMOD overwrite those words
  themselves, and RINGMOD and FLANGER three of the right side's; the plug-in
  has their values.
- **The analog stage** after the DAC is not modelled.

## Accuracy

| What | Checked against | Amount | Result |
|---|---|---|---|
| Whole DSP track, the 8 synth machines, from random block words | the firmware in a DSP56300 emulator | 115.2 M samples | 0 differ¹ |
| VO-6: the whole track from random block words, with trigs, every consonant, CLEN and V-SW moving, dense and sparse | the same | 920,000 blocks, 29.4 M samples | 0 differ¹ |
| VO-6's tables as the formulas build them: the four formant gain curves and the level follower's logarithm | the firmware's tables | 6,528 entries | 0 differ |
| VO-6 as the built plug-in, with random knobs, LFOs, notes, bends, tempo | the firmware through the host model | 160,000 blocks, 5.1 M samples | 0 differ¹ |
| Whole DSP track, the 7 FX machines, from random block words and random input through the ADC | the same | 89.6 M samples | 0 differ¹ |
| The CHORUS machine alone: every output sample and state word, both delay rings every 16 blocks | the same | 400,000 blocks | 0 differ |
| The built plug-in, with random knobs, LFOs, notes, bends, tempo | the same | 35.8 M samples | 0 differ¹ |
| The built plug-in as an effect, with random input (RINGMOD a sidechain too) as well | the same | 26.9 M samples | 0 differ¹ |
| LFOs, knob slew, block words | the main OS's own code in a 68020 emulator | 200,000 frames | 0 differ |
| POLY's voice allocator | the same | 200,000 note events | 0 differ |
| Which locks a step sends, and returns to the kit | the same | 100,000 steps | 0 differ |
| Locks applied to the words and LFOs | the same | 54,050 locks over 100,000 frames | 0 differ |
| Live recording: the step a turn goes to, the steps a held knob and ERASE reach, and what they leave in the pattern, with length and speed changing at random | the main OS's clock routine, lock recorder and eraser, the same way, with the plug-in's own code | 1.2 M clocks, 300,166 turns, 130,273 steps with a knob held, 130,168 erased | 0 differ |
| The playhead with length and speed changing at random (which step runs at each clock, and the counter's state) | the main OS's clock routine, the same way | 1.6 M clocks, 345,104 steps, 64,254 changes | 0 differ |
| Pattern changes: which step runs at each clock, the counter's state, the pattern playing and the next, with patterns of random lengths and speeds selected at random clocks, the playing one's length and speed changing too | the main OS's clock routine and pattern select, the same way | 1.2 M clocks, 259,588 steps, 24,050 selects, 8,888 changes | 0 differ |
| Which page a longer length fills, and from where | the main OS's length setter | 160,000 lengths, 29,821 fills | 0 differ |
| The page fill: trigs ORed in, locks copied | the main OS's page copy | 3,200 copies | 0 differ |
| CPY and PST of a page (the plug-in's own code) | the main OS's TRACK PAGE COPY and its paste, on random patterns | 20,000 patterns, 40,000 copies, 80,104 pastes, 48,361 of them reaching past the length | 0 differ |
| The same with each step's five trig masks, pitch and chord (0.22.0) | the same, with the step-note routine running | 12,000 patterns, 47,926 pastes | 0 differ |
| A step's notes and trigs: every message the sequencer hands the note and controller handlers, in order, and the notes it holds, in mono and POLY with chords and pitches MIDI holds | the main OS's clock routine with its step routine, the same way, against the plug-in's own code | 2.4 M clocks, 400,000 steps, 605,000 messages | 0 differ |
| Live recording with the five trig masks, trigless steps a turn makes included (0.22.0) | the main OS's clock routine, lock recorder and eraser, with the plug-in's own code | 1.2 M clocks, 299,433 turns | 0 differ |
| KIT ASSIGN's VEL and KEY rows: the setter, the note-on's controllers, the undo and the apply each frame | the main OS's own code in a 68020 emulator | 400,000 frames, 8,105 row edits, 19,952 notes | 0 differ |
| Regression hashes (`tests/test_core.c`) | hashes from the firmware | every machine | pass |
| FM+ DYN's 1FRQ and 2FRQ texts | the main OS's display strings | 256 values | 0 differ |
| SUPER: three tracks on one DSP, any machines, with NEIBOR, the inputs, bus sums, inserts, AB=MIX and 6xMONO, from random block words | each of the firmware's two kernels in the emulator, with its own track loop and mix | 1.2 M blocks, 211 M words | 0 differ¹ |
| The same with nothing zeroed in the firmware and the SRR knobs at rest | the same | 600,000 blocks | 0 differ |
| SUPER's own code: six tracks with random knobs, LFOs, notes, bends, tempo, routing and input | both kernels, joined as below | 320,000 blocks, 30.7 M words | 0 differ¹ |
| The same since 0.26.1, with the first DSP's aux buffer (track 3) passed to the second as the unit's DMA does, on runs with an effect on track 4 (the row above ran before, without it) | the same | 10 runs, 278,000 blocks, 26.7 M words | 0 differ¹ |

¹ With the SRR scratch words above set to 0 in the firmware too. In a group of three tracks those words are partly
another track's, so after an SRR knob drop the unit's one block of SRR output can differ from SUPER's.

Not verified for SUPER:

- **The link between the two DSPs.** It is read from the firmware, not run: the lab's kernel harness has one DSP. As
  read, tracks 1-3 reach the outputs two blocks (32 samples) after tracks 4-6, and one block after in 6xMONO. How the
  unit times the two DSPs' parameters against each other is not known, so the real offset may be a block off. One
  thing was read wrong until 0.26.1: beside its three buses the first DSP also sends its aux buffer, track 3's output,
  which the second takes as track 4's NEIBOR input; earlier versions left track 4's NEIBOR silent. The fix is
  Mono Extra 0.2.1's, checked there on the whole emulated unit (both DSPs, by key scripts): every pair of tracks hears or
  not as on the unit, from the same sample relative to the others. Here it was checked by the two-kernel run above
  with that buffer passed between the kernels, and by the tests.
- **A machine change while it sounds.** What the unit resets then is not traced; SUPER starts the track anew.
- **RINGMOD's EXT in SUPER** takes the plug-in's input one sample late, as the single plug-in's sidechain does.
- **The fade at a kit change** is not built; SUPER has no kits.
- In a host it was tried by hand in Bitwig only. AUTO TRACK CH (0.25.0) was not tried in a host.

**Not verified:**

- Mono Track VO-6 (0.26.0), SUPER's NEIBOR fix (0.26.1) and 0.26.2 were not opened in a host. 0.26.2: an LFO's PAGE or
  MULT set to the value it has no longer makes the host read every parameter's text again (as a drag on them did at each
  move, which stalled Bitwig's editor in Mono Extra).
- It has not been compared with a real Monomachine. It was tried by hand in
  Bitwig on macOS, including the editor's trigs, locks, keyboard and trackpad,
  and in no other host.
- POLY as a whole was not run against the firmware. Its parts were: the
  allocator, the locks, and each voice as a track. The order in which the six
  voices enter the limiter is not traced, and only matters when a chord clips.
- The step timing is the host's transport, not the unit's clock. The clock
  routine was run with an external MIDI clock; its internal timer and swing were
  not run, and swing is not ported.
- The plug-in's own page fill (the editor's LEN and page buttons) is checked by
  the editor test, not against the firmware. The firmware checks cover the rule
  it follows and what a fill copies.
- The patterns were tried in Bitwig by moving the single PATTERN of 0.19.0: stopped, while playing with AT ONCE off and on, and with
  a stop and a jump while a change waited, the editor following each time. The editor's grid (0.20.0) was tried by hand there too,
  and so were knobs that turn only on their dial (0.20.1). In 0.21.0 PATTERN NUMBER was tried there by automation; BANK, CHANGE
  in the grid and the grid staying open were not reported on, nor a project saved with several patterns.
- Bitwig gives a plug-in no way to turn its automation smoothing off (CLAP has no such flag; BANK and NUMBER are stepped, the
  only hint there is). With CHANGE at AT END, automation that changes on the bar line is a pattern late, as the unit is: put the
  change a little before it, or use NOW.
- The FX plug-ins, the 64-step pattern, the VEL SETUP window, KEYBOARD CAPTURE on by default, the saved and default window sizes, the machine titles, Esc and the dot at a locked knob's stored value have not been tried by hand in Bitwig yet. LEVEL's default of 127 (0.21.1) was. The steps' notes and trigs (0.22.0) and the lanes, chords and arrows (0.23.0) were tried there too. With KEYBOARD CAPTURE on, the editor takes `QWERTYUI` and `12345678`, so Bitwig's typing keyboard cannot play its black keys (nor `A S D`, REC, ERASE and CLR LOCKS) into a held step; turn capture off for that. Typing needs the host to pass keys to the
  plug-in's window; the editor test types through AppKit's own field editor.
- Velocity and key were not compared with the unit's own keyboard, whose
  velocity curve (VELOCITY CURVE in the global settings) comes before them.
- The main CPU's and DSP's relative timing (which of a frame's three blocks a
  new word reaches first) follows the emulator's host model. It can shift
  modulation by up to about 1 ms.
- The KIT ASSIGN path for pitch bend was read from the main OS and checked in
  the earlier plug-ins, not re-run against it here.
- RINGMOD's EXT words: the firmware reads them from the input buffer one
  sample behind the machine's input. The emulator does not fill that buffer as
  the unit does, so the harnesses wrote the plug-in's EXT words there; the EXT
  arithmetic is checked, the offset is not.
- POLY on an effect was not run against the firmware, as for the instruments.
- The pattern select was run as the TRIG keys call it, while the unit plays: from step 1, to the pattern's end. Its other callers
  (MIDI program change, song position, chains) were not run. What the plug-in does stopped, at once, at a start, a jump or a
  stop is its own, checked by `clap_test`.

## Build

```bash
./build_macos.sh
cp -R "build/Mono Track.clap" ~/Library/Audio/Plug-Ins/CLAP/
```

## Tests

```bash
tests/check.sh
```

runs all of them on the bundle in `build/` at once, each native, on Intel and with the sanitizers, and `clap-trap` if it is installed. On
an 18-core Mac that takes under half a minute. One at a time:

```bash
cc -std=c99 -O2 -Wno-unused-function tests/test_core.c -lm -o tests/test_core && tests/test_core
xcrun clang -std=c11 -O2 -Wno-unused-function -Wno-missing-field-initializers -I vendor/clap/include tests/clap_test.c -o tests/clap_test && tests/clap_test "build/Mono Track.clap"
```

```bash
xcrun clang -std=c11 -O1 -fobjc-arc -w -I vendor/clap/include tests/gui_test.m -framework Cocoa -o tests/gui_test && tests/gui_test "build/Mono Track.clap"
```

`gui_test` runs its parts side by side, each in a process of its own. They share no state, and the editor's clock is the test's, so nothing
sleeps and no check depends on how busy the machine is. `gui_test "build/Mono Track.clap" - "pin"` runs one part alone.

`tests/super_test.c` (built and run as `clap_test`) loads SUPER from the bundle: its parameters, which track a note's
channel and a parameter reach, the outputs, NEIBOR, the input, MACHINE, its state and another sample rate.

`test_core` needs no firmware. `clap_test` loads the bundle and checks its
pages, parameters, state (including states saved by 0.1.0, 0.2.0 and 0.4, which load as 16 steps at 1X, and
0.5, which load KIT ASSIGN as a cleared kit, and by 0.6 to 0.8.3, which hold no window size), each section's effect on the sound, velocity and key through KIT ASSIGN, POLY, the MIDI TRIG switches, trigs and locks,
the steps' notes (a note from a step, an octave by the next, NOTE OFF, a pitchless AMP trig, a trigless step's pitch, MIDI TRIGS left
alone, stop, POLY's chords and note-offs, an old trig's FILTER and LFO), version 11 states and the bad ones refused, and the patterns:
BANK's, NUMBER's and CHANGE's texts, the states that hold them (0.19.0's PATTERN split into BANK and NUMBER) and the bad ones
refused, a change at the end, taken back, at once, by either parameter and both, in the block of the end, by modulation, at a start, a jump
and a stop, and the next pattern's length and speed.
It also checks that every value's text, typed back, reads the same: on all sixteen
machines, every parameter at 2,033 values, DEST under every PAGE; each machine's state
round trip; and the effects: their ports, defaults and latency, that each passes its input
with no note at 44.1 and 48 kHz, INP at 0, a note reopening a closed AMP, RINGMOD's
sidechain and POLY; that a new effect's key tracking changes nothing before the first note, and that one saved
before 0.15.0 starts on C4. `gui_test` opens the
editor off-screen and drives it with mouse and key events, typed values included, drags its window by every edge and corner
in the order in which Bitwig asks for and sets sizes, with ⌥ and ⇧ too, opens the size menu (a stand-in for the real one) and picks every line of it (in a temporary home folder), presses Esc through the application's event path and A, S and D through the window's, checks what shows where the keys go, and
opens every machine's editor, and shows and edits the pattern BANK and NUMBER name, and the next one at the end, and picks, copies and pastes patterns in the grid by the mouse and the keys, the grid staying open, and sets CHANGE there. It places a step's trigs with the last note, a NOTE OFF with Shift, a held step's note and chord from MIDI, moves notes with the arrows, sets each lane on its own on two pages, and checks the LEDs' colours, the lanes and the note under the key. It also takes the fonts away and checks that a skipped text is drawn again, and drags each LFO's pin onto every knob, takes it by right-click and ctrl-click, checks that a right-click asks for the window's focus, copies every page onto every other, records with every control that can, checks that a scroll records as a drag does and turns the same way with natural scrolling on and off, drags and scrolls on every knob's name and value line and just above and below its dial and requires no change, and turns each by its dial's top and bottom rows,
and reads and types the LFO cycles, DTIM's echo and the values in real units, of which every line must fit, and hides them all, with the settings file as it is, changed by someone else, unreadable and unwritable. `clap_test` checks
those texts against the tables above, typed ones, refused ones, and what the host hears. `test_core` also checks the rules they rest on: at every SPD and
MULT, at six tempos, the LFO's phase moves by SPD × MULT / 512 cycles a beat; and at every half of DTIM, at 60, 120 and
300 BPM, a step's echo comes (DTIM + 1) / 256 of a whole note after it, within 5 samples and 0.12%. And it measures the FX machines' values on the machines: levels, LFO rates, echoes, sweeps, feedback,
the threshold and ratio, ATK as heard, the gate's hold, the filters' −3 dB points and the notch, all from their sound or their LFOs; DYNAMIX's REL and REVERB's DEC from their coefficients. So it does AMP's and FILT's: the envelopes' times, HOLD and PORT block by block, VOL, LEVEL and
DIST as levels, and the filters' places by their peaks, with the key tracking on several notes. And EFX's and the synth machines': the bell's peak and level, SRR's images, the echoes' levels, sides and filters, the detuned
oscillators and the subs in the spectrum, the pulses' width, each machine's pitch, the FM operators' steps, levels and envelopes and TONE behind them, how far an LFO of each wave, and ADD, moves the pitch, MIX as a crossfade on six machines, ST's width, UNIX's level, CHRL's chorus, INTL's cycle at five tempos, the notch PHASER's DEP sweeps, the blends of RED, both WAVEs and EXT as lines between their sounds, SUBX's octave down, CHRW's crossfeed, the FM+ feedbacks' phase, and where 1FEN and 1VEN start. All three also pass
under AddressSanitizer and UBSan and as an Intel build under Rosetta, and the
bundle passes `clap-trap` at 44.1, 48 and 96 kHz.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
