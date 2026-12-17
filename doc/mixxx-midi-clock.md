# Follow the Mixxx MIDI clock

## Numbered beat sync

Route the updated Mixxx **Deck MIDI Clock** to Furnace's MIDI input and start
the clock in **MIDI** or **AUTO** mode. In Furnace's **Play Controls**, click
**Sync**. It shows **Waiting** until it can join on a predicted beat, then
**Locked**. This works mid-track and does not require MIDI Start. It uses
Mixxx beat markers for position and filters MIDI pulse timing on the audio
sample clock. A short gap is tolerated; losing sync arms the next join.

At four rows per beat, Mixxx beat 6 corresponds to row 20 (zero-based).
With **Repeat pattern** on, the row is relative to the selected pattern;
otherwise it is relative to the start of the arrangement. While locked,
Furnace plays through the arrangement normally rather than restarting at
each Mixxx cycle. Click Sync again (or Stop while numbered sync is on) to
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
   The toolbar shows **Sync: MIDI** for this mode. Click it to disconnect;
   the next click on **Sync: Off** arms numbered beat sync.
3. Load a song in Furnace. Start the Mixxx clock or switch the Mixxx clock
   control to **MIDI** to set a new downbeat. Furnace starts at order 0, row 0
   on the first pulse after MIDI Start. It follows tempo changes and stops
   on MIDI Stop or if the pulses disappear.

**Play from the beginning of this pattern** queues the selected pattern to
row 0 on the next four-beat downbeat. The clock keeps counting while Furnace
is locally stopped; you don't need to restart Mixxx to rejoin the beat.

Furnace uses the song's primary row highlight for rows per beat (four
if unset), with the existing groove and virtual tempo. It does not change
the song's saved tempo. MIDI Continue and Song Position Pointer are not
implemented in this mode. Audio buffering adds latency; check audible
alignment with your Mixxx and Furnace buffer settings.
