#include "../src/engine/midiNumberedClock.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

int main() {
  constexpr double rate=48000.0;
  constexpr int block=256;
  DivMidiNumberedClock clock;
  for (int cycle: {16,32}) {
    clock.reset();
    assert(clock.beatSnapshot()==0);
    for (int pulse=0; pulse<=24*cycle; ++pulse) {
      const int beat=1+(pulse/24)%cycle;
      const double time=pulse/48.0;
      if (pulse%24==0) clock.marker(beat,cycle,time);
      clock.pulse(time,pulse*1000,pulse*1000,rate,true);
      assert(clock.beatSnapshot()==unsigned((cycle<<8)|beat));
    }
  }
  clock.reset();
  assert(clock.cycleLength()==16);
  clock.marker(2,8,0);
  assert(clock.pulse(0,0,0,rate));
  assert(clock.cycleLength()==8);
  for (int length: {32,64,128,256}) {
    for (int cycle: {8,16,32}) {
      const auto width=clock.rowWidth(length,cycle,4,true);
      for (int b=1; b<=cycle; ++b) {
        const int span=cycle==32 ? 16 : cycle;
        assert(clock.rowForBeat(b,width,length)==(b-1)%span*length/span);
      }
    }
  }
  assert(clock.rowWidth(128,32,4,true)==8);
  assert(clock.rowWidth(128,32,3,false)==3);
  assert(clock.rowWidth(128,16,3,false)==3);
  assert(clock.rowWidth(128,16,0,false)==4);
  assert(clock.rowWidth(60,16,4,true)==3.75);
  // Double speed keeps the incoming BPM, but advances two patterns per cycle.
  for (int rows: {64,128}) {
    const double width=2*clock.rowWidth(rows,16,4,true);
    assert(clock.rowForBeat(1,width,rows)==0);
    assert(clock.rowForBeat(9,width,rows)==0);
    assert(clock.rowForBeat(16,width,rows)==rows-rows/8);
  }
  for (int click=0; click<2; ++click) {
    clock.start();
    clock.marker(1,16,0);
    assert(clock.pulse(0,0,0,rate));
    const auto first=clock.takeJoin(0,block,rate);
    assert(first.beat==1 && first.frame==0);
    assert(!clock.takeJoin(block,2*block,rate).beat);
  }
  clock.reset();
  // Manual Play mid-cycle: don't predict a join, even if beat 1 is missing.
  constexpr int downbeat=15*24;
  bool armed=true;
  for (int i=0; i<=downbeat+16*24; ++i) {
    const double frame=i*1000.0;
    if (i%24==0) clock.marker((1+i/24)%16+1,16,frame/rate);
    clock.pulse(frame/rate,frame,frame,rate,armed);
    assert((clock.beatSnapshot()&255)==unsigned((1+i/24)%16+1));
    const auto join=clock.takeJoin(frame,frame+block,rate);
    if (i==downbeat) {
      assert(join.beat==1 && join.frame==frame);
      assert(std::abs(clock.tickRate(frame,rate,1.0)-48.0)<0.001);
      armed=false;
    } else assert(!join.beat);
  }
  clock.reset();
  clock.marker(16,16,0);
  for (int i=0; i<=24; ++i) {
    const double frame=i*1000.0;
    clock.pulse(frame/rate,frame,frame,rate,true);
    assert(!clock.takeJoin(frame,frame+block,rate).beat);
  }
  clock.reset();
  int beat=0, length=0;
  const unsigned char marker[]={0xf0,0x7d,0x4d,0x31,5,16,0xf7};
  assert(DivMidiNumberedClock::decode(marker,sizeof(marker),beat,length));
  assert(beat==5 && length==16);
  assert(!DivMidiNumberedClock::decode(marker,sizeof(marker)-1,beat,length));
  assert(!DivMidiNumberedClock::decode(nullptr,sizeof(marker),beat,length));
  const unsigned char invalid[]={0xf0,0x7d,0x4d,0x31,17,16,0xf7};
  assert(!DivMidiNumberedClock::decode(invalid,sizeof(invalid),beat,length));
  assert(DivMidiNumberedClock::rowForBeat(6,4,64)==20);
  assert(DivMidiNumberedClock::rowForBeat(6,4,16)==4);

  struct Pulse { int frame, beat; };
  std::vector<Pulse> trace;
  constexpr int start=610;
  for (int i=0; i<384; ++i) {
    if (i==58) continue; // one dropped F8
    const int jitter=i%24==0 ? 160 : (i%7-3)*25;
    trace.push_back({start+i*1000+jitter,i%24==0 ? (4+i/24)%16+1 : 0});
  }
  // Batch clock pulses like RtMidi. Their logical timestamps retain the
  // interval even when the audio callback receives several together.
  std::size_t next=0;
  int rejoins=0, joins=0;
  for (int begin=0; begin<385000; begin+=block) {
    const std::size_t first=next;
    while (next<trace.size() && trace[next].frame<=begin) ++next;
    for (std::size_t i=first; i<next; ++i) {
      const auto pulse=trace[i];
      const auto stamp=pulse.frame/rate;
      if (pulse.beat) clock.marker(pulse.beat,16,stamp);
      if (clock.pulse(stamp,begin-block*0.5-(trace[next-1].frame-pulse.frame),begin,rate))
        ++rejoins;
    }
    const auto join=clock.takeJoin(begin,begin+block,rate);
    if (join.beat) {
      assert(join.beat==6);
      assert(join.frame>=begin && join.frame<begin+block);
      if (std::abs(join.frame-(start+24000))>=240)
        std::fprintf(stderr,"join frame %.0f, expected %d\n",join.frame,start+24000);
      assert(std::abs(join.frame-(start+24000))<240); // under 5 ms
      assert(std::abs(clock.tickRate(join.frame,rate,1.0)-48.0)<1.0);
      auto doubled=clock;
      assert(std::abs(doubled.tickRate(join.frame+1000,rate,0.5)-96.0)<2.0);
      assert(doubled.bpm()==clock.bpm());
      ++joins;
    }
  }
  assert(joins==1 && rejoins==1); // no restart at beat 1 or after dropped pulse
  assert(clock.expired(400000,rate,block));

  clock.reset();
  // Mixxx moves from 120 to 133.3 BPM while already locked.
  for (int i=0; i<=144; ++i) {
    const int frame=i<96 ? i*1000 : 95000+(i-95)*900;
    const int markerBeat=(i/24)%16+1;
    if (i%24==0) clock.marker(markerBeat,16,frame/rate);
    assert(clock.pulse(frame/rate,frame,frame,rate)==(i==0));
    clock.takeJoin(frame,frame+1,rate);
  }
  const double newRate=clock.tickRate(95000+49*900,rate,1.0);
  assert(newRate>50.0 && newRate<57.0);

  // Live re-anchors at arbitrary pulses must not stop or seek the tracker.
  for (int click: {7,24,77,188}) {
    clock.start();
    clock.marker(1,16,0);
    assert(clock.pulse(0,0,0,rate));
    assert(clock.takeJoin(0,block,rate).beat==1);
    for (int i=1; i<=click+72; ++i) {
      const int offset=i<click ? i : i-click;
      if (offset%24==0) clock.marker(offset/24+1,16,i/48.0);
      assert(!clock.pulse(i/48.0,i*1000,i*1000,rate));
      assert(!clock.takeJoin(i*1000,(i+1)*1000,rate).beat);
      assert(!clock.expired(i*1000,rate,block));
    }
    assert(std::abs(clock.bpm()-120)<0.001);
  }

  // A fresh anchor can rejoin mid-cycle, still with no MIDI Start.
  clock.reset();
  clock.marker(11,16,0.0);
  assert(clock.pulse(0.0,0.0,0.0,rate));
  for (int i=1; i<24; ++i) assert(!clock.pulse(i/48.0,i*1000,i*1000,rate));
  assert(clock.takeJoin(23900,24100,rate).beat==12);

  // The display reports the incoming tempo, independent of phase correction.
  clock.reset();
  assert(clock.bpm()==0.0);
  constexpr double target=142.37;
  for (int i=0; i<128; ++i) {
    const double timestamp=i*60.0/(target*24.0);
    clock.pulse(timestamp,timestamp*rate,timestamp*rate,rate);
    if (i==0) assert(clock.bpm()==0.0);
  }
  assert(std::abs(clock.bpm()-target)<0.001);
  clock.reset();
  assert(clock.bpm()==0.0);
}
