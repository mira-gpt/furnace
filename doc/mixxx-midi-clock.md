# MIDI clock: follow Mixxx or lead JC303

The **|◀** button beside Play starts the song at order 0, row 0 and
disables pattern repeat. It uses the same sync timing as Play.

The existing **Sync** button cycles **Off → Follow (Waiting/Locked) → Lead →
Off**. Switching modes stops tracker playback. These choices are session-only.

**Auto Stretch** in Play/Edit Controls is on by default and saved as a
device preference. It fits one pattern to one MIDI cycle, except that a
32-beat Mixxx cycle spans two 16-beat patterns. Beats 1 and 17 both land
on row 0. DblSpeed doubles the row rate again. Lead and standard MIDI Follow
use 16 beats. For 128 rows that gives eight rows per beat: row 0 is beat 1,
row 64 is beat 9, and row 120 is beat 16. For fractional subdivisions,
joining selects the nearest row. Turn Auto Stretch off to use the song's
primary row highlight (four if unset). This option does not edit the song.
Changing it during numbered Follow re-arms the sync.

In Lead the tracker keeps its playback speed. The pattern toolbar displays
the outgoing MIDI tempo, so doubling the rows per beat halves the displayed
BPM at the same tracker speed.

## Lead JC303

1. Stop other clock senders on the same port, including Mixxx. Select the port
   under **Settings → MIDI → MIDI output** and enable it as a JC303 input.
   For clock only, set note output mode to **Off**. Leave **Send MIDI clock**
   unchecked: Lead sends its own clock regardless of that preference.
2. Enable numbered **Sync** in JC303. In Furnace, click through **Waiting**
   to **Lead**. **Lead: No Out** means no MIDI output device is selected.
3. Press Play in Furnace. It sends Start, then a seven-byte M1 marker
   (`F0 7D 4D 31 beat 10 F7`, hex) immediately before the first of each
   beat's 24 clock pulses. Row 0 is always beat 1, including loops and order
   jumps. With four rows per beat, rows 16, 32, 48 and 60 mark beats 5, 9,
   13 and 16. Starting between beats sends the next marker at the next
   beat row. Stop ends the clock but leaves Lead selected.
   Incoming MIDI clock and transport do not control playback in Lead.

## Numbered beat sync

Route the updated Mixxx **Deck MIDI Clock** to Furnace's MIDI input and start
the clock in **MIDI** or **AUTO** mode. In Furnace's **Play Controls**, click
**Sync**. It shows **Waiting** until it can join on a predicted beat, then
**Locked**. This works mid-track and does not require MIDI Start. It uses
Mixxx beat markers for position and filters MIDI pulse timing on the audio
sample clock. A short gap is tolerated; losing sync arms the next join.

Pressing **Play** in numbered Follow mode stops current playback and returns
to **Waiting**. Unlike enabling Sync, manual Play waits for an actual beat 1
marker and clock pulse, then starts the selected order at row 0. Later beat
1 markers do not restart playback.

With Auto Stretch off and four rows per beat, Mixxx beat 6 corresponds to row 20 (zero-based).
With **Repeat pattern** on, the row is relative to the selected pattern;
otherwise it is relative to the start of the arrangement. While locked,
Furnace plays through the arrangement normally rather than restarting at
each Mixxx cycle. While locked, marking a new beat one in Mixxx or adjusting
the beat number keeps the current order and row. A real MIDI Start still
restarts playback, and changing the cycle length or losing clock can cause
a new join. Press Stop while numbered sync is on to
disconnect MIDI and return to **Sync: Off**. Play then starts immediately
at the song's internal tempo, even if the MIDI input device is still
receiving clock. The toolbar changes the current session, not the saved
MIDI input settings.

## Standard MIDI Clock

1. In Mixxx, route **Deck MIDI Clock** to a MIDI port. On Linux, this can be
   **Midi Through Port-0**, also shared with a JC303 listener.
2. In Furnace, under **Settings → MIDI → MIDI input**, pick that port, check
   **Listen to MIDI clock**, and apply the settings. Keep MIDI clock output
   disabled on the same connection.
   The toolbar shows **Sync: MIDI** for this mode. Click once to select Lead,
   again for Off, and again for numbered beat sync.
3. Load a song in Furnace. Start the Mixxx clock or switch the Mixxx clock
   control to **MIDI** to set a new downbeat. Furnace starts at order 0, row 0
   on the first pulse after MIDI Start. It follows tempo changes and stops
   on MIDI Stop or if the pulses disappear.

**Play** queues the selected pattern at row 0 on the next four-beat downbeat.
If Furnace missed MIDI Start, it uses incoming Mixxx M1 markers for the
downbeat. Without markers or a previous Start, the next clock pulse becomes
the local origin. The clock keeps counting while Furnace is locally stopped.

Furnace preserves the existing groove and virtual tempo. It does not change
the song's saved tempo. MIDI Continue and Song Position Pointer are not
implemented in this mode. Audio buffering adds latency; check audible
alignment with your Mixxx and Furnace buffer settings.
