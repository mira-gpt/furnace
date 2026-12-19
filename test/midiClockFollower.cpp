#include "../src/engine/midiClockFollower.h"
#include <cassert>
#include <cmath>

int main() {
  constexpr double sampleRate=48000.0;
  DivMidiClockFollower clock;
  assert(clock.bpm()==0.0);
  assert(!clock.pulse(0));
  assert(clock.tickRate(0,sampleRate,1.0,50.0)==50.0);
  clock.start(0,sampleRate);
  assert(!clock.active());
  assert(clock.pulse(0));
  assert(clock.active());
  assert(clock.beatSnapshot()==((4u<<8)|1));
  assert(clock.atDownbeat());
  assert(clock.tickRate(0,sampleRate,1.0,50.0)==50.0);

  // 120 BPM with four rows per beat and six tracker ticks per row.
  // An unrelated MIDI message arrives between the two clock messages.
  clock.advance(0.005);
  clock.advance(1.0/48.0-0.005);
  assert(!clock.pulse(1000));
  assert(std::abs(clock.bpm()-120.0)<0.001);
  assert(std::abs(clock.tickRate(1000,sampleRate,1.0,50.0)-48.0)<0.001);
  assert(std::abs(clock.tickRate(2000,sampleRate,0.5,50.0)-96.0)<3.0);

  // 150 BPM settles at 60 pulses per second without another Start.
  for (int i=1; i<=48; ++i) {
    clock.advance(1.0/60.0);
    assert(!clock.pulse(1000+i*800));
    assert(clock.beatSnapshot()==((4u<<8)|(1+(i+1)/24)));
    clock.tickRate(1000+i*800,sampleRate,1.0,50.0);
  }
  const double rate=clock.tickRate(40200,sampleRate,1.0,50.0);
  assert(rate>56.0 && rate<64.0);
  assert(std::abs(clock.bpm()-150.0)<0.01);
  assert(!clock.late(42000,sampleRate));
  assert(clock.late(79000,sampleRate));
  assert(clock.stop());
  assert(clock.beatSnapshot()==0);
  assert(clock.bpm()==0.0);
  assert(!clock.stop());
  assert(!clock.pulse(80000));
  assert(clock.tickRate(81000,sampleRate,1.0,50.0)==50.0);

  // A new Start after clock loss re-arms transport and clears stale tempo.
  clock.start(82000,sampleRate);
  assert(clock.pulse(82000));
  assert(clock.tickRate(82000,sampleRate,1.0,50.0)==50.0);
  assert(clock.stop());
  clock.start(83000,sampleRate);
  assert(!clock.stop()); // Stop cancels a Start before its first pulse.
  assert(!clock.pulse(83000));

  // Open the MIDI input mid-song, after the sender's Start message.
  DivMidiClockFollower idle;
  for (int i=0; i<15*24; ++i) {
    if (i%24==0) idle.marker(2+i/24,16);
    idle.advance(1.0/48.0);
    assert(!idle.pulse(i*1000,i>=12));
    assert(!idle.active());
  }
  idle.marker(1,16);
  assert(idle.pulse(360000,true));
  assert(idle.beatSnapshot()==((16u<<8)|1));
  assert(idle.atDownbeat());
  idle.advance(1.0/48.0);
  assert(!idle.pulse(361000));
  assert(std::abs(idle.bpm()-120.0)<0.001);
  assert(idle.stop());
  assert(!idle.pulse(362000));
  // With no markers, a local request can use the next plain clock pulse.
  assert(idle.pulse(363000,true));
  assert(idle.atDownbeat());

  DivMidiClockFollower numbered;
  numbered.start(0,sampleRate);
  int frame=0;
  for (int length: {16,32}) {
    for (int tick=0; tick<=length*24; ++tick) {
      const int beat=1+(tick/24)%length;
      if (tick%24==0 && beat!=5) numbered.marker(beat,length);
      numbered.advance(1.0/48.0);
      numbered.pulse(frame);
      frame+=1000;
      assert(numbered.beatSnapshot()==static_cast<unsigned>((length<<8)|beat));
      assert(numbered.atDownbeat()==(beat==1 && tick%24==0));
    }
  }
  numbered.stop();
  assert(numbered.beatSnapshot()==0);

  for (int length: {16,32}) {
    DivMidiClockFollower waiting;
    waiting.start(0,sampleRate);
    waiting.marker(length,length);
    for (int i=0; i<48; ++i) {
      assert(!waiting.pulse(i*1000,true));
      assert(!waiting.atDownbeat());
    }
    waiting.marker(1,length);
    assert(waiting.pulse(48000,true));
    assert(waiting.atDownbeat());
    for (int i=1; i<=length*24; ++i) {
      assert(!waiting.pulse(48000+i*1000,true));
      assert(!waiting.atDownbeat());
    }
  }

  // A local pattern restart can bind to the next bar without resetting
  // the MIDI phase or waiting for the sender to issue another Start.
  DivMidiClockFollower restart;
  restart.start(0,sampleRate);
  assert(restart.pulse(0));
  for (int i=1; i<=192; ++i) {
    restart.advance(1.0/48.0);
    assert(!restart.pulse(i*1000));
    assert(restart.atDownbeat()==(i%96==0));
    if (restart.atDownbeat()) {
      restart.reanchorTracker();
      assert(std::abs(restart.tickRate(i*1000,sampleRate,1.0,50.0)-48.0)<0.001);
    }
  }
}
