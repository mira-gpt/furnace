// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/gui/mirawCapture.h"
#include <cassert>
#include <thread>

int main(int argc,char** argv) {
  using namespace Miraw;
  auto firefox=parseSources(R"([{"type":"PipeWire:Interface:Node","info":{"props":{
    "media.class":"Stream/Output/Audio","object.serial":42,"application.name":"Firefox",
    "media.name":123,"node.description":null}}}])");
  assert(firefox.size()==1 && firefox.front().label=="App: Firefox / 123 [42]");
  auto selected=firefox.front();
  Source replacement{"43","New tab","Firefox","",true,"123"};
  Source other{"44","Other","Firefox","other",true,"123"};
  Source whatsapp{"45","Chat","Firefox","",true,"WhatsApp"};
  assert(resolveApp(selected,{whatsapp}).serial.empty());
  assert(resolveApp(selected,{replacement,whatsapp}).serial=="43");
  assert(parseSources("[\n]\n[\n]").empty());
  assert(resolveApp(selected,{other}).serial.empty());
  assert(resolveApp(selected,{selected,replacement,other}).serial=="43");
  assert(resolveApp(selected,{replacement}).serial=="43");
  auto second=replacement;
  second.serial="45";
  assert(resolveApp(selected,{replacement,second}).serial.empty());
  selected.running=true;
  assert(resolveApp(selected,{replacement,selected}).serial=="42");
  auto monitors=parseSources(R"([{"type":"PipeWire:Interface:Node","info":{"n-output-ports":2,
    "props":{"media.class":"Stream/Input/Audio","object.serial":17,"node.name":"Test"}}},
    {"type":"PipeWire:Interface:Node","info":{"n-output-ports":2,
    "props":{"media.class":"Midi/Bridge","object.serial":18}}}])");
  assert(monitors.size()==1 && monitors.front().serial=="17");
  PCM clip(4800);
  assert(!cut(clip,true,true));
  std::fill(clip.begin()+1000,clip.begin()+2000,1000);
  assert(cut(clip,true,true));
  assert(clip.size()==1960 && clip[480]==30000 && clip[1479]==30000);
  assert(clip[479]==0 && clip[1480]==0);
  // Optional integration fixture: two simultaneous tones, select just 440 Hz.
  if (argc<2) return 0;
  if (std::string(argv[1])=="--check-firefox") {
    std::string raw;
    char buf[8192];
    while (size_t n=fread(buf,1,sizeof(buf),stdin)) raw.append(buf,n);
    auto choices=parseSources(raw);
    printf("%zu audio choices\n",choices.size());
    for (const auto& source:choices) {
      if (source.label.find("App: Firefox")==0) {
        printf("Firefox selectable: %s\n",source.serial.c_str());
        return 0;
      }
    }
    return 1;
  }
  for (const auto& source:sources()) {
    if (source.label.find(argv[1])==std::string::npos) continue;
    Recorder rec;
    rec.job=std::async(std::launch::async,&Recorder::record,&rec,source,true,false);
    std::this_thread::sleep_for(std::chrono::seconds(2));
    rec.stop=true;
    Take result=rec.job.get();
    assert(result.error.empty() && result.pcm.size()>rate);
    const PCM& wav=result.pcm;
    auto tone=[&](int hz) {
      double x=0,y=0;
      for (size_t i=0;i<wav.size();i++) {
        double angle=i*6.28318530718*hz/rate;
        x+=wav[i]*cos(angle);
        y+=wav[i]*sin(angle);
      }
      return hypot(x,y)/wav.size();
    };
    printf("Captured %zu frames: 440Hz %.2f, 880Hz %.2f\n",wav.size(),tone(440),tone(880));
    assert(tone(440)>100 && tone(880)<tone(440)/20);
    return 0;
  }
  return 1;
}
