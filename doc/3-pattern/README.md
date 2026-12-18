# pattern

the pattern view allows you to edit the song's patterns.

the **Master** slider above the channels adjusts the song's master volume while
playing. It shares the same value as **Master Volume** in the Mixer.
Next to it, drag **BPM** or enter a value and press Enter. This changes the
tick rate without changing the groove. Tempo effects in the pattern still
apply. With external MIDI sync, both controls are read-only and show the
incoming tempo to two decimal places (or a dash while waiting for a clock).

**DblSpeed** toggles live playback between normal and double speed without
editing the song or changing sample pitch. It starts off and does not affect
exports. In MIDI Lead, the displayed tempo and outgoing clock double. In
Follow, the display keeps showing the incoming BPM, but the tracker plays
twice as many rows per beat. With 64 rows stretched over 16 beats, that's
8 rows per beat instead of 4.

![pattern view](pattern.png)

a pattern consists of columns ("channels") and numbered rows.
each column has several subcolumns in this order:

1. note
2. instrument
3. volume
4. effects, split into effect type and effect value

all columns are represented in hexadecimal, except for the note column.

row highlights show beats and measures, and are configured in the [the Speed window](../2-interface/song-info.md).



## cursor and selection

you may change the cursor position by clicking anywhere on the pattern.

to select an area, press and hold the left mouse button. then drag the mouse and release the button to finish selection.

you can select multiple entire rows at once by clicking and dragging on row numbers.

Right-click **Master**, a live channel fader or the keyboard **Vol** slider
to reset just that control to 100%. Elsewhere in the pattern, right-clicking
opens a pop-up menu with most options from the [edit menu](../2-interface/menu-bar.md).

**Clear Channel Pattern...** also appears when you right-click the pattern number
in a channel header (between `<` and `>`). It clears that channel's pattern slot
without changing the order, live channel volume, or other channels. Orders
that reuse the slot on that channel also see the cleared pattern. Use **Undo**
to restore the notes and effects.

On Amiga and ES5506 channels, the percentage slider under the pattern number
is a live channel fader. It stays put across pattern changes and loops, starts
at 100% when Furnace launches, and is not saved with the song. The separate
keyboard volume control still adjusts preview notes.

the trash button next to `++` opens **Delete Pattern**. It clears the current order's pattern data on all channels, including hidden channels, without removing the order. Other orders that reuse those patterns will be affected too. Use **Undo** to restore the data. The Delete key still edits the current cell or selection.
During playback, deleting a note on the sounding row cuts it if it is still active; playback continues, and Delete does not preview the note.

With Edit mode and **Follow pattern** enabled during playback, playing notes on
the computer keyboard records them to the nearest row. To also record a note
cut on key release, enable **Record note off when releasing a key during live
recording** in **Settings → Interface → Cursor behavior**. The cut is
written on the same channel, no earlier than the row after the note, and never
replaces an existing note. This setting is off by default.


## channel bar

using the channel bar, you may adjust several aspects of the channel display.

The per-channel **Vol** slider scales computer-keyboard audition relative to
the current channel level (100% leaves it unchanged). Amiga and ES5506 voices
can audition at up to 250%; other chips with per-channel volume go up to 100%.
In Edit mode the scaled value is written into the note's volume column, capped
at the chip's maximum. An explicit volume latch still takes precedence.
The slider is a session control; it does not change the pattern or master volume.
The **Gate** slider cuts held keyboard notes after a number of ticks (0
disables the limit). In Edit mode it also writes an `ECxx` delayed cut into
an empty effect column, leaving explicit effects and cuts intact. Imported
songs with strict cut timing cap the gate below the row's tick count.

![channel bar](channelbar.png)

Click a channel name to arm it for the computer keyboard. The outlined header
is the only armed channel. Click another name to switch, or click the armed
name again to disarm. With **Edit** off, the keyboard auditions notes on that
channel; with **Edit** on, it also enters notes there, even if the cursor is on
another channel. While the song plays, disarming blocks keyboard note entry
and audition in the pattern editor. When stopped, unarmed input follows the
cursor as usual.

Turning **Edit** on focuses the pattern grid. Double-clicking a channel name
arms it and enters **Edit** directly. Starting playback with a channel armed
in **Edit** keeps the grid ready for keyboard recording.

The instrument selector below **Vol** assigns a song instrument to that
channel. Arming the channel selects its instrument for both audition and
note entry. **Current** uses the regular instrument selection and edit latch
instead. Assignments are for the current session, not saved in the song.

Shift-click the header (or click the speaker icon in split style) to mute it.
Right-click still solos when enabled in settings; Shift-double-click retains
the double-click solo gesture.

each channel header has a pattern history control: **<** and **>** browse the
channel's patterns in number order. Enter an existing hexadecimal pattern number
in the middle field and press Enter to jump directly to it. Pressing **>** at
the end copies the current pattern into a new slot if a higher slot is available.
**+** creates a blank pattern in a free slot, even when viewing an older one. These controls
change only this channel's reference in the current order; other channels and
order entries are unchanged. Using the control enables **Save unused patterns**
so switching away from a pattern does not discard it on save.
For a live single-block loop, use **Repeat pattern** in the play controls.
With playback following the pattern, switching slots takes effect on the next
row read by the player without restarting transport.

On Amiga and ES5506 channels (including imported MOD and PC tracker songs),
the percentage slider below the pattern number adjusts that slot's volume
without changing notes, volume cells, or effects. The same slot uses the same
level wherever it appears. Save as `.fur` to keep these levels; tracker export
formats such as `.mod` do not store them.

clicking the `++` at the top left corner of the pattern view pops up a small menu to set view modes:
- **Effect columns/collapse**: displays extra options for collapsing channels and adding/removing effect columns:
  - **-**: collapse visible columns. changes to **+** when columns are hidden; click to expand them.
  - **<**: disables the last effect column and hides it. effects are not deleted...
  - **>**: adds an effect column. if one previously existed, its contents will be preserved.
- **Pattern names**: displays pattern names (per channel). pattern names are also visible when hovering over a pattern in the order list.
- **Channel group hints**: display indicators when channels are paired in some way (e.g. OPL3 4-op mode).
- **Visualizer**: during playback, show visual effects in the pattern view.
  - also can be toggled by right-clicking on the `++` button.
- **Channel status**: displays icons that indicate activity in the channel. see the "channel status" section below.

to rename and/or hide channels, open [the Channels window](../8-advanced/channels.md) via the window menu.

### channel status

- note status:
  - ![note off](status-note-off.png) note off
  - ![note on](status-note-on.png) note on
  - ![macro released](status-note-on-rel.png) note on but macro released (`REL`)
  - ![note released](status-note-off-rel.png) note released (`===`)
- pitch alteration:
  - ![no effect](status-pitch-none.png) nothing
  - ![pitch up](status-pitch-up.png) pitch slide up
  - ![pitch down](status-pitch-down.png) pitch slide down
  - ![portamento](status-pitch-porta.png) portamento
  - ![arpeggio](status-pitch-arpeg.png) arpeggio
- volume alteration:
  - ![no effect](status-volume-none.png) nothing
  - ![volume up](status-volume-up.png) volume slide up
  - ![volume down](status-volume-down.png) volume slide down
  - ![tremolo](status-volume-tremolo.png) tremolo
- other icons may be present depending on the used chips.


## input

### note input

![keyboard](keyboard.png)

- pressing any of the respective keys will insert a note at the cursor's location, then advance to the next row (or otherwise according to the Edit Step.)
- **note off** (`OFF`) turns off the last played note in that channel (key off for FM/hardware envelope; note cut otherwise).
- **note release** (`===`) triggers macro release (and in FM/hardware envelope channels it also triggers key off).
- **macro release** (`REL`) does the same as above, but does not trigger key off in FM/hardware envelope channels.
- **toggle edit** enables and disables editing. when editing is enabled, the cursor's row will be shaded red.
- **toggle raw note** switches between raw frequency/period mode and normal mode for the currently selected note.
  - in raw frequency/period mode, notes are entered as hexadecimal values. these are sent directly to the chip's frequency register. read the [raw note section](../8-advanced/raw-notes.md) for more information.

### instrument/volume input

type any hexadecimal number (0-9 and A-F). the cursor will move by the Edit Step when a suitable value is entered.

### effect input

works like the instrument/volume input.

each effect column has two subcolumns: effect and effect value.
if the effect value is not present, it is treated as `00`.

most effects run until canceled using an effect of the same type with effect value `00`, with some exceptions.

here's [a list of effect types](effects.md).



## keyboard shortcuts

these are the default key functions. all keys are configurable in the Keyboard tab of the Settings window.

key         | action
------------|-----------------------------------------------------------------
Up/Down     | move cursor up/down by one row or the Edit Step (configurable)
Left/Right  | move cursor left/right
PageUp      | move cursor up by 16 rows
PageDown    | move cursor down by 16 rows
Home        | move cursor to beginning of pattern
End         | move cursor to end of pattern
Shift-Home  | move cursor up by exactly one row, overriding Edit Step
Shift-End   | move cursor down by exactly one row, overriding Edit Step
Shift-Up    | expand selection upwards
Shift-Down  | expand selection downwards
Shift-Left  | expand selection to the left
Shift-Right | expand selection to the right
Alt-Up      | move selection up by one
Alt-Down    | move selection down by one
Alt-Left    | move selection to previous channel
Alt-Right   | move selection to next channel
Backspace   | delete note at cursor and/or pull pattern upwards (configurable)
Delete      | delete selection
Insert      | create blank row at cursor position and push pattern
Ctrl-A      | auto-expand selection (select all)
Ctrl-X      | cut selection
Ctrl-C      | copy selection
Ctrl-V      | paste selection
Ctrl-Z      | undo
Ctrl-Y      | redo
Ctrl-F1     | transpose selection (-1 semitone)
Ctrl-F2     | transpose selection (+1 semitone)
Ctrl-F3     | transpose selection (-1 octave)
Ctrl-F4     | transpose selection (+1 octave)
Space       | toggle note input (edit)
