#include "fileOpsCommon.h"
#include <sidplayfp/SidConfig.h>
#include <sidplayfp/SidDatabase.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <sidplayfp/builders/resid.h>
#include <sidplayfp/sidplayfp.h>
#include <cmath>
#include <map>

namespace {
int songLength(SidTune& tune, const char* path) {
  String dir=path?path:"";
  for (int i=0; i<10; i++) {
    size_t slash=dir.rfind('/');
    if (slash==String::npos) break;
    dir.resize(slash);
    SidDatabase db;
    if (db.open((dir+"/DOCUMENTS/Songlengths.md5").c_str())) return db.lengthMs(tune);
  }
  return -1;
}

struct Voice {
  int note=-1, wave=-1, duty=-1, pitch=128, ad=-1, sr=-1;
};

int instrument(DivSong& ds, std::map<int,int>& ids, const unsigned char* v, int duty, bool filter) {
  int key=((v[4]&0xf6)<<16)|(v[5]<<8)|v[6]|(filter?0x1000000:0);
  auto found=ids.find(key);
  if (found!=ids.end()) return found->second;
  if (ids.size()>=256) return -1;
  DivInstrument* ins=new DivInstrument;
  ins->type=DIV_INS_C64;
  ins->name=fmt::sprintf("SIDuck W%X AD%02X SR%02X",v[4]>>4,v[5],v[6]);
  auto& c=ins->c64;
  c.triOn=v[4]&16;
  c.sawOn=v[4]&32;
  c.pulseOn=v[4]&64;
  c.noiseOn=v[4]&128;
  c.ringMod=(v[4]>>2)&1;
  c.oscSync=(v[4]>>1)&1;
  c.a=v[5]>>4;
  c.d=v[5]&15;
  c.s=v[6]>>4;
  c.r=v[6]&15;
  c.duty=duty;
  c.toFilter=filter;
  int idx=ds.ins.size();
  ds.ins.push_back(ins);
  ids[key]=idx;
  return idx;
}
}

bool importSID(DivSong& ds, const unsigned char* file, size_t len, const char* path, String& error) {
  if (len>65536+124) {
    error="SIDuck: file exceeds C64 memory plus header";
    return false;
  }
  SidTune tune(file,(uint32_t)len);
  if (!tune.getStatus() || !tune.selectSong(0)) {
    error=String("SIDuck: ")+tune.statusString();
    return false;
  }
  const SidTuneInfo* info=tune.getInfo();
  if (info->sidChips()!=1 || info->compatibility()==SidTuneInfo::COMPATIBILITY_BASIC) {
    error="SIDuck requires a single SID and a non-BASIC tune";
    return false;
  }
  ReSIDBuilder builder("SIDuck");
  sidplayfp player;
  SidConfig config=player.config();
  config.frequency=8000;
  config.samplingMethod=SidConfig::INTERPOLATE;
  config.fastSampling=true;
  config.powerOnDelay=0;
  config.sidEmulation=&builder;
  if (!builder.create(1) || !player.config(config) || !player.load(&tune)) {
    error=String("SIDuck: ")+player.error();
    return false;
  }
  const bool ntsc=info->clockSpeed()==SidTuneInfo::CLOCK_NTSC;
  const int hz=ntsc?60:50;
  const double clock=ntsc?1022727.0:985248.0;
  const int length=songLength(tune,path);
  // A working DJ grid, not a tempo estimate. Keep SID playback in source time.
  constexpr int bpm=128;
  constexpr int rowsPerBeat=32;
  constexpr int rowsPerPattern=4*rowsPerBeat;
  constexpr int rowsPerMinute=bpm*rowsPerBeat;
  const long long durationMs=length>0?length:180000;
  const int rows=(int)std::min<long long>(DIV_MAX_PATTERNS*rowsPerPattern,
      (durationMs*rowsPerMinute+59999)/60000);
  ds.version=0xff09;
  if (info->numberOfInfoStrings()>0) ds.name=info->infoString(0);
  if (info->numberOfInfoStrings()>1) ds.author=info->infoString(1);
  if (info->numberOfInfoStrings()>2) ds.copyright=info->infoString(2);
  ds.systemName="Commodore 64";
  ds.systemLen=1;
  ds.system[0]=info->sidModel(0)==SidTuneInfo::SIDMODEL_8580?DIV_SYSTEM_C64_8580:DIV_SYSTEM_C64_6581;
  ds.systemVol[0]=1.0f;
  ds.systemFlags[0].set("clockSel",ntsc?0:1);
  ds.initDefaultSystemChans();
  ds.recalcChans();
  DivSubSong* sub=ds.subsong[0];
  sub->name=fmt::sprintf("SIDuck %d/%d",info->currentSong(),info->songs());
  for (int ch=0; ch<3; ch++) {
    sub->chanName[ch]=fmt::sprintf("SIDuck Voice %d",ch+1);
    sub->chanShortName[ch]=fmt::sprintf("V%d",ch+1);
  }
  ds.notes=fmt::sprintf("SIDuck: approximate register transcription, subtune %d/%d. %d rows on a %d BPM grid, %d Hz source (%s).\n"
      "10xx wave mask (1 triangle, 2 saw, 4 pulse, 8 noise); 3xxx pulse width; E5xx pitch (80 center); "
      "20xx attack/decay; 21xx sustain/release; 4xxx cutoff; 13xx resonance; 14xx filter mode.",
      info->currentSong(),info->songs(),rows,bpm,hz,length>0?"HVSC, limited to 256 patterns":"180 s fallback");
  sub->hilightA=rowsPerBeat;
  sub->hilightB=rowsPerPattern;
  sub->hz=rowsPerMinute/60.0f;
  sub->speeds.len=1;
  sub->speeds.val[0]=1;
  sub->patLen=rowsPerPattern;
  sub->ordersLen=(rows+rowsPerPattern-1)/rowsPerPattern;
  for (int order=0; order<sub->ordersLen; order++) {
    for (int ch=0; ch<3; ch++) sub->orders.ord[ch][order]=order;
  }
  Voice voices[3];
  std::map<int,int> ids;
  int cutoff=-1, resonance=-1, mode=-1;
  int samples=0;
  short audio[160];
  unsigned char regs[32]={};
  int stopCol=0;
  for (int frame=0; frame*1000LL<durationMs*hz; frame++) {
    // Round absolute frame positions, never accumulate fractional row errors.
    const int tick=(frame*rowsPerMinute+30*hz)/(60*hz);
    if (tick>=rows) break;
    int next=(frame+1)*8000/hz;
    unsigned count=next-samples;
    samples=next;
    if (player.play(audio,count)!=count || !player.getSidStatus(0,regs)) {
      error="SIDuck: emulation stopped before the end of the tune";
      return false;
    }
    int order=tick/rowsPerPattern;
    for (int ch=0; ch<3; ch++) {
      auto& pat=sub->pat[ch];
      short* cell=pat.getPattern(order,true)->newData[tick%rowsPerPattern];
      int col=0;
      auto fx=[&](int code,int val) {
        cell[DIV_PAT_FX(col)]=code;
        cell[DIV_PAT_FXVAL(col)]=val;
        col++;
        if (col>pat.effectCols) pat.effectCols=col;
      };
      auto& prev=voices[ch];
      const auto* v=regs+ch*7;
      int freq=v[0]+256*v[1];
      int duty=v[2]+256*(v[3]&15);
      int wave=v[4]>>4;
      if ((v[4]&9)==1 && freq>0) {
        double tone=117+12*std::log2(freq*clock/(16777216.0*440));
        int note=std::max(0,std::min(179,(int)std::lround(tone)));
        bool trigger=prev.note<0 || std::abs(tone-prev.note)>=1.0;
        if (trigger) {
          cell[DIV_PAT_NOTE]=prev.note=note;
          cell[DIV_PAT_INS]=instrument(ds,ids,v,duty,regs[23]&(1<<ch));
        }
        int pitch=128+(int)std::lround((tone-prev.note)*128);
        pitch=std::max(0,std::min(255,pitch));
        if (prev.pitch!=pitch) fx(0xe5,pitch);
        if (!trigger && prev.wave!=wave) fx(0x10,wave);
        if ((wave&4) && (trigger || duty!=prev.duty || !(prev.wave&4))) fx(0x30+(duty>>8),duty&255);
        if (!trigger && v[5]!=prev.ad) fx(0x20,v[5]);
        if (!trigger && v[6]!=prev.sr) fx(0x21,v[6]);
        prev={prev.note,wave,duty,pitch,v[5],v[6]};
      } else if (prev.note>=0) {
        cell[DIV_PAT_NOTE]=DIV_NOTE_OFF;
        prev.note=-1;
      }
      if (ch==0) {
        int cut=(regs[21]&7)+(regs[22]<<3);
        if (cutoff!=cut) fx(0x40+(cut>>8),cut&255);
        cutoff=cut;
        if (resonance!=(regs[23]>>4)) fx(0x13,regs[23]>>4);
        resonance=regs[23]>>4;
        if (mode!=(regs[24]>>4)) fx(0x14,regs[24]>>4);
        mode=regs[24]>>4;
      }
      if (ch==2 && tick==rows-1) stopCol=col;
    }
  }
  // Rounding can leave the final grid row between two source frames.
  auto& last=sub->pat[2];
  short* stop=last.getPattern(sub->ordersLen-1,true)->newData[(rows-1)%rowsPerPattern];
  stop[DIV_PAT_FX(stopCol)]=0xff;
  stop[DIV_PAT_FXVAL(stopCol)]=0;
  if (stopCol>=last.effectCols) last.effectCols=stopCol+1;
  ds.insLen=ds.ins.size();
  if (ds.ins.empty()) {
    error="SIDuck: no playable gated notes found";
    return false;
  }
  return true;
}
