#ifndef FURNACE_MIDI_NUMBERED_CLOCK_H
#define FURNACE_MIDI_NUMBERED_CLOCK_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Mixxx provides position in its M1 markers and speed in its 24-PPQN clock.
// MIDI deltas estimate tempo; a bounded PLL maps that clock to audio frames.
class DivMidiNumberedClock {
  static constexpr int pulsesPerBeat=24;
  std::int64_t pulseIndex=0, markerPulse=-1, nextBeatPulse=-1;
  int markerBeat=0, cycle=0, nextBeat=0, pendingBeat=0, pendingCycle=0;
  double markerTime=-1.0, lastTime=-1.0, lastSeenFrame=-1.0;
  double phaseFrame=0.0, pulseSeconds=0.0, trackerPulse=0.0;
  double scheduledJoinFrame=-1.0;
  bool startPending=false;
  unsigned displayBeat=0;
  double elapsedSum=0.0;
  long pulseSum=0;
  std::array<double,12> intervals{};
  std::array<long,12> intervalsPulses{};
  std::size_t nextInterval=0;

public:
  struct Join { int beat=0; double frame=0.0; };

  static bool decode(const unsigned char* data, std::size_t size, int& beat, int& length) {
    if (size!=7 || data==nullptr || data[0]!=0xf0 || data[1]!=0x7d ||
        data[2]!=0x4d || data[3]!=0x31 || data[6]!=0xf7 ||
        data[4]<1 || data[4]>data[5] || data[5]>127) return false;
    beat=data[4];
    length=data[5];
    return true;
  }

  void reset() { *this=DivMidiNumberedClock(); }
  unsigned beatSnapshot() const { return displayBeat; }
  int cycleLength() const { return cycle>0 ? cycle : 16; }
  static double rowWidth(int rows, int beats, int highlight, bool stretch) {
    // Mixxx's 32-beat phrase spans two patterns at the 16-beat row rate.
    if (stretch && rows>0 && beats>0) return static_cast<double>(rows)/(beats==32 ? 16 : beats);
    return highlight>0 ? highlight : 4;
  }
  void start() { reset(); startPending=true; }
  double bpm() const { return pulseSeconds>0.0 ? 60.0/(pulsesPerBeat*pulseSeconds) : 0.0; }

  void marker(int beat, int length, double time) {
    pendingBeat=beat;
    pendingCycle=length;
    markerTime=time;
  }

  // Returns true for an initial marker or a discontinuity that needs a rejoin.
  bool pulse(double time, double frame, double seenFrame, double rate, bool waitForOne=false) {
    constexpr double minPeriod=60.0/(400.0*pulsesPerBeat);
    constexpr double maxPeriod=60.0/(20.0*pulsesPerBeat);
    if (lastTime<0.0) {
      phaseFrame=frame;
    } else {
      const double delta=time-lastTime;
      if (delta<minPeriod*0.5 || (pulseSeconds>0.0 && delta<pulseSeconds*0.45)) return false;
      if (pulseSeconds<=0.0) {
        pulseSeconds=std::max(minPeriod,std::min(maxPeriod,delta));
        phaseFrame=frame;
        ++pulseIndex;
      } else {
        const long steps=std::max(1L,std::min(4L,std::lround(delta/pulseSeconds)));
        const double period=pulseSeconds*rate;
        const double expected=phaseFrame+static_cast<double>(steps)*period;
        const double error=std::max(-0.3*period,std::min(0.3*period,frame-expected));
        // Do not let a single short initial interval pull the start early.
        // Establish phase directly while the moving interval window fills.
        phaseFrame=pulseIndex<6 ? frame : expected+0.16*error;
        elapsedSum+=delta-intervals[nextInterval];
        pulseSum+=steps-intervalsPulses[nextInterval];
        intervals[nextInterval]=delta;
        intervalsPulses[nextInterval]=steps;
        nextInterval=(nextInterval+1)%intervals.size();
        if (pulseSum>=3) {
          pulseSeconds+=0.15*(elapsedSum/static_cast<double>(pulseSum)-pulseSeconds);
          pulseSeconds=std::max(minPeriod,std::min(maxPeriod,pulseSeconds));
        }
        pulseIndex+=steps;
      }
    }
    lastTime=time;
    lastSeenFrame=seenFrame;
    const bool transportStart=startPending;
    startPending=false;
    if (markerTime<0.0 || time-markerTime>0.02 ||
        (pulseSeconds>0.0 && time-markerTime>0.625*pulseSeconds)) return false;
    markerTime=-1.0;
    displayBeat=(pendingCycle<<8)|pendingBeat;
    const auto distance=pulseIndex-markerPulse;
    const bool matches=markerPulse>=0 && cycle==pendingCycle && distance%pulsesPerBeat==0 &&
      (markerBeat-1+distance/pulsesPerBeat)%cycle+1==pendingBeat;
    // A live beat correction changes the marker origin, not song transport.
    // A real Start or clock loss resets markerPulse before the next join.
    const bool locked=markerPulse>=0 && nextBeatPulse<0 && cycle==pendingCycle;
    const bool rejoin=!matches && !locked;
    if (waitForOne && pendingBeat!=1) return false;
    if ((waitForOne || transportStart) && pendingBeat==1) {
      nextBeatPulse=0;
      nextBeat=1;
      cycle=pendingCycle;
    } else if (rejoin) {
      nextBeatPulse=pulseIndex+pulsesPerBeat;
      nextBeat=pendingBeat%pendingCycle+1;
      scheduledJoinFrame=-1.0;
      cycle=pendingCycle;
    }
    markerPulse=pulseIndex;
    markerBeat=pendingBeat;
    return rejoin;
  }

  bool expired(double frame, double rate, double bufferSize) const {
    return (lastSeenFrame>=0.0 && frame-lastSeenFrame>bufferSize+
      rate*(pulseSeconds>0.0 ? 4.5*pulseSeconds : 0.25)) ||
      (markerPulse>=0 && pulseIndex-markerPulse>2*pulsesPerBeat);
  }

  Join takeJoin(double begin, double end, double rate) {
    if (nextBeatPulse==0) {
      nextBeatPulse=-1;
      trackerPulse=static_cast<double>(markerPulse);
      return {1,begin};
    }
    if (nextBeatPulse<0 || pulseSeconds<=0.0 || pulseIndex<6) return {};
    auto frameForBeat=[&]() {
      return std::round(phaseFrame+static_cast<double>(nextBeatPulse-pulseIndex)*pulseSeconds*rate);
    };
    double frame=scheduledJoinFrame>=begin ? scheduledJoinFrame : frameForBeat();
    if (frame<begin) {
      // Do not play a beat whose scheduled sample was already rendered.
      const auto beats=std::max(1LL,(long long)std::ceil((begin-frame)/(pulsesPerBeat*pulseSeconds*rate)));
      nextBeatPulse+=beats*pulsesPerBeat;
      nextBeat=(int)((nextBeat-1+beats)%cycle)+1;
      frame=frameForBeat();
    }
    // Keep an imminent boundary stable across adjacent callbacks.
    scheduledJoinFrame=frame<end+(end-begin) ? frame : -1.0;
    if (frame<begin || frame>=end) return {};
    const Join join{nextBeat,frame};
    trackerPulse=static_cast<double>(nextBeatPulse);
    nextBeatPulse=-1;
    return join;
  }

  double tickRate(double frame, double rate, double pulsesPerTick) {
    const double period=pulseSeconds*rate;
    const double masterPulse=static_cast<double>(pulseIndex)+(frame-phaseFrame)/period;
    const double error=masterPulse-trackerPulse;
    trackerPulse+=pulsesPerTick;
    const double correction=std::max(-0.06,std::min(0.06,error*0.025));
    return (1.0+correction)/(pulseSeconds*pulsesPerTick);
  }

  static int rowForBeat(int beat, double rowsPerBeat, int rowsInSpan) {
    return static_cast<int>(std::lround((beat-1)*rowsPerBeat))%rowsInSpan;
  }
};

#endif
