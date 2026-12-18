#include "../src/engine/midiClockLead.h"
#include "../src/engine/midiNumberedClock.h"
#include <cassert>

struct Capture {
  int starts=0, stops=0, pulses=0, markers=0;
  bool pending=false;
  bool send(const TAMidiMessage& msg) {
    switch (msg.type) {
      case TA_MIDI_MACHINE_PLAY:
        assert(starts==stops);
        ++starts;
        pulses=markers=0;
        break;
      case TA_MIDI_SYSEX: {
        int beat=0, cycle=0;
        assert(starts==stops+1 && !pending && pulses%24==0);
        assert(DivMidiNumberedClock::decode(msg.sysExData.get(),msg.sysExLen,beat,cycle));
        assert(beat==1+(pulses/24)%16 && cycle==16);
        ++markers;
        pending=true;
        break;
      }
      case TA_MIDI_CLOCK:
        assert(starts==stops+1 && pending==(pulses%24==0));
        pending=false;
        ++pulses;
        break;
      case TA_MIDI_MACHINE_STOP:
        assert(!pending && starts==stops+1);
        ++stops;
        break;
      default: assert(false);
    }
    return true;
  }
};

struct RowCapture {
  int starts=0, pulses=0, markers=0, beat=0;
  bool send(const TAMidiMessage& msg) {
    if (msg.type==TA_MIDI_MACHINE_PLAY) ++starts;
    if (msg.type==TA_MIDI_CLOCK) ++pulses;
    if (msg.type==TA_MIDI_SYSEX) {
      int cycle=0;
      assert(DivMidiNumberedClock::decode(msg.sysExData.get(),msg.sysExLen,beat,cycle));
      assert(cycle==16);
      ++markers;
    }
    return true;
  }
};

int main() {
  for (int length: {16,32,48,64,96,128,256,63,127}) {
    DivMidiClockLead stretched;
    Capture capture;
    for (int pass=0; pass<2; ++pass) {
      for (int row=0; row<length; ++row) {
        const bool boundary=stretched.beginRow(row,4,length);
        assert(boundary==((row*16)%length==0));
        const int start=(row*384+length-1)/length;
        const int end=((row+1)*384+length-1)/length;
        for (int i=start; i<end; ++i) stretched.pulse(capture);
        assert(capture.pulses==pass*384+end);
      }
    }
    assert(capture.starts==1 && capture.markers==32);
    stretched.stop(&capture);
  }
  DivMidiClockLead lead;
  Capture out;
  lead.stop(&out);
  for (int i=0; i<24*32+7; ++i) lead.pulse(out);
  assert(out.markers==33 && out.pulses==775);
  lead.stop(&out);
  lead.stop(&out);
  lead.pulse(out);
  assert(out.starts==2 && out.markers==1 && out.pulses==1);
  lead.stop(&out);
  assert(out.stops==2);

  RowCapture rows;
  // Start halfway through, loop a full pattern, then jump to a new order.
  for (int first: {32,0,16,0}) {
    const int end=first==16 ? 27 : 64;
    for (int row=first; row<end; ++row) {
      assert(lead.beginRow(row,4)==(row%4==0));
      const int before=rows.pulses, markers=rows.markers;
      for (int i=0; i<6; ++i) lead.pulse(rows);
      if (row%4==3) lead.pulse(rows); // early boundary must not double-fire
      assert(rows.pulses==before+6 && rows.markers==markers+(row%4==0));
      assert(rows.beat==row/4+1 && rows.starts==1);
    }
  }
  assert(lead.beginRow(7,0));
  const int markers=rows.markers;
  for (int i=0; i<6; ++i) lead.pulse(rows);
  assert(rows.markers==markers);
  assert(lead.beginRow(8,0));
  lead.pulse(rows);
  assert(rows.beat==3 && rows.markers==markers+1);
  assert(lead.beginRow(48,3));
  lead.pulse(rows);
  assert(rows.beat==1);
}
