#pragma once

#include "../engine/midiNumberedClock.h"

// The 303 plays four steps per MIDI beat. In Lead the outgoing clock
// already includes DblSpeed, so its rows per beat must not change.
class MelodyGrid {
  int rows;
  int rowsPerCycle;
  int stepsPerCycle;

public:
  static int lowerPitch(int current, int candidate) {
    return candidate>=0 && (current<0 || candidate<current) ? candidate : current;
  }

  MelodyGrid(int length, int beats, int highlight, bool stretch, bool doubleSpeed, bool lead):
    rows(length),
    rowsPerCycle((int)std::lround(DivMidiNumberedClock::rowWidth(length,beats,highlight,stretch)*beats)*
      (doubleSpeed && !lead ? 2 : 1)),
    stepsPerCycle(4*beats) {}

  template<class NoteAt>
  int noteForStep(int step, NoteAt noteAt) const {
    if (rows<=0 || stepsPerCycle<=0) return -1;
    // Include each attack in exactly one step, even for fractional row widths.
    const int first=(step*rowsPerCycle+stepsPerCycle-1)/stepsPerCycle;
    const int end=((step+1)*rowsPerCycle+stepsPerCycle-1)/stepsPerCycle;
    for (int row=first; row<end; ++row) {
      const int note=noteAt(row%rows);
      if (note>=0 && note<180) return note;
    }
    return -1;
  }
};
