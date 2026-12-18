#pragma once

#include "../audio/taAudio.h"

// Called under the engine lock. RtMidi sends synchronously; the marker buffer
// is allocated once, never on a beat boundary.
class DivMidiClockLead {
  TAMidiMessage marker;
  int pulseIndex=0;
  int nextRow=-1;
  int rowsPerBeat=0;
  int remaining=-1;
  bool started=false;

public:
  DivMidiClockLead() {
    marker.type=TA_MIDI_SYSEX;
    marker.sysExLen=7;
    marker.sysExData.reset(new unsigned char[7]{0xf0,0x7d,0x4d,0x31,1,16,0xf7},
                           std::default_delete<unsigned char[]>());
  }

  // Anchor each beat to the tracker, including starts and jumps into a beat.
  // Return true when the engine must restart its pulse timer.
  bool beginRow(int row, int highlight, int stretchRows=0) {
    if (stretchRows>0) {
      const bool anchor=row!=nextRow || rowsPerBeat!=-stretchRows || (row*16)%stretchRows==0;
      nextRow=row+1;
      rowsPerBeat=-stretchRows;
      if (!anchor) return false;
      pulseIndex=(row*384+stretchRows-1)/stretchRows;
      int boundary=row+1;
      while (boundary<stretchRows && (boundary*16)%stretchRows!=0) ++boundary;
      remaining=boundary*384/stretchRows-pulseIndex;
      return true;
    }
    const int width=highlight>0 ? highlight : 4;
    const bool anchor=row!=nextRow || width!=rowsPerBeat || row%width==0;
    nextRow=row+1;
    rowsPerBeat=width;
    if (!anchor) return false;
    const int offset=((row%width)*24+width-1)/width;
    pulseIndex=((row/width)%16)*24+offset;
    remaining=24-offset;
    return true;
  }

  template<class Output>
  void pulse(Output& out) {
    // Rounding can put the next beat's pulse in the previous audio block.
    if (remaining==0) return;
    if (!started) {
      if (!out.send(TAMidiMessage(TA_MIDI_MACHINE_PLAY,0,0))) return;
      started=true;
    }
    if (pulseIndex%24==0) {
      marker.sysExData.get()[4]=1+pulseIndex/24;
      out.send(marker);
    }
    out.send(TAMidiMessage(TA_MIDI_CLOCK,0,0));
    if (remaining>0) --remaining;
    pulseIndex=(pulseIndex+1)%(16*24);
  }

  template<class Output>
  void stop(Output* out) {
    if (started && out) out->send(TAMidiMessage(TA_MIDI_MACHINE_STOP,0,0));
    started=false;
    pulseIndex=0;
    nextRow=-1;
    remaining=-1;
  }
};
