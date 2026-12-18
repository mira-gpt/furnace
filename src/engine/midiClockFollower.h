#ifndef FURNACE_MIDI_CLOCK_FOLLOWER_H
#define FURNACE_MIDI_CLOCK_FOLLOWER_H

#include <algorithm>
#include <cmath>

// MIDI real time messages are consumed in the audio thread. RtMidi's deltas
// measure the input interval; the audio frame clock estimates phase. Receipt
// is quantized to an audio callback, so correct phase gently instead of seeking.
class DivMidiClockFollower {
  double messageTime=0.0, lastPulseTime=-1.0, lastPulseFrame=-1.0;
  double pulseSeconds=0.0, trackerPulse=0.0, phaseCorrection=0.0;
  unsigned long long pulses=0;
  bool armed=false, running=false;
  int idlePhase=-1;

public:
  bool active() const { return running; }
  double bpm() const { return running && pulseSeconds>0.0 ? 60.0/(24.0*pulseSeconds) : 0.0; }
  // Mixxx's manual downbeat and global grid use four beats per bar.
  bool atDownbeat() const { return running && pulses%96==0; }

  // Mixxx may already be running when the input opens. Track its M1
  // markers while idle without starting playback until the user asks.
  void marker(int beat) {
    if (!armed && !running) idlePhase=((beat-1)%4)*24;
  }

  void reanchorTracker() {
    trackerPulse=static_cast<double>(pulses);
    phaseCorrection=0.0;
  }

  void advance(double delta) {
    if (std::isfinite(delta) && delta>0.0) messageTime+=delta;
  }

  void start(double frame, double rate) {
    idlePhase=-1;
    if (late(frame,rate)) pulseSeconds=0.0;
    armed=true;
    running=false;
    trackerPulse=0.0;
    phaseCorrection=0.0;
    pulses=0;
    lastPulseFrame=frame;
    lastPulseTime=-1.0;
  }

  bool pulse(double frame, bool localPlay=false) {
    if (!armed && !running) {
      if (idlePhase>=0 && (!localPlay || idlePhase!=0)) {
        lastPulseFrame=frame;
        idlePhase=(idlePhase+1)%96;
        return false;
      }
      if (!localPlay) return false;
      // Plain clock without markers: this pulse is our local origin.
      armed=true;
      idlePhase=-1;
      pulses=0;
      pulseSeconds=0.0;
      lastPulseTime=-1.0;
    }
    if (lastPulseTime>=0.0) {
      const double interval=messageTime-lastPulseTime;
      if (interval>=0.005 && interval<=0.25) {
        pulseSeconds=pulseSeconds>0.0 ? pulseSeconds+0.20*(interval-pulseSeconds) : interval;
      }
    }
    lastPulseTime=messageTime;
    lastPulseFrame=frame;
    if (armed) {
      armed=false;
      running=true;
      return true;
    }
    ++pulses;
    return false;
  }

  bool stop() {
    idlePhase=-1;
    lastPulseFrame=-1.0;
    pulseSeconds=0.0;
    const bool wasRunning=running;
    running=false;
    armed=false;
    return wasRunning;
  }

  bool late(double frame, double rate) const {
    return rate>0.0 && lastPulseFrame>=0.0 &&
      frame-lastPulseFrame>rate*std::max(0.75,8.0*pulseSeconds);
  }

  double tickRate(double frame, double sampleRate, double pulsesPerTick, double nominalRate) {
    if (!running || pulsesPerTick<=0.0) return nominalRate;
    double rate=nominalRate;
    if (pulseSeconds>0.0) {
      const double masterPulse=pulses+(frame-lastPulseFrame)/(sampleRate*pulseSeconds);
      const double phaseError=masterPulse-trackerPulse;
      const double correction=std::max(-0.06,std::min(0.06,phaseError*0.025));
      phaseCorrection+=0.12*(correction-phaseCorrection);
      rate=(1.0+phaseCorrection)/(pulseSeconds*pulsesPerTick);
    }
    trackerPulse+=pulsesPerTick;
    return std::max(1.0,rate);
  }
};

#endif
