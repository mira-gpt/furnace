// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <nlohmann/json.hpp>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>

namespace Miraw {
constexpr size_t rate=48000;
// Mono PCM16 must fit a single ES5506 bank, including its guard samples.
constexpr size_t maxSeconds=40;
using PCM=std::vector<short>;
struct Source {
  std::string serial, label;
  std::string app, binary;
  bool running=false;
  std::string media;
};

inline Source resolveApp(const Source& wanted,const std::vector<Source>& list) {
  Source idle, active;
  int running=0, matches=0;
  for (const auto& s:list) {
    if (wanted.app.empty() || s.app!=wanted.app || s.binary!=wanted.binary) continue;
    if (!wanted.media.empty() && s.media!=wanted.media) continue;
    ++matches;
    if (s.serial==wanted.serial) {
      if (s.running) return s;
      idle=s;
    } else if (idle.serial.empty()) idle=s;
    if (s.running) { active=s; ++running; }
  }
  if (running==1) return active;
  if (matches==1 || idle.serial==wanted.serial) return idle;
  return {};
}

inline std::vector<Source> parseSources(const std::string& raw) {
  std::vector<Source> list;
  // pw-dump may append incremental arrays after the initial snapshot.
  auto end=raw.find("\n]");
  auto nodes=nlohmann::json::parse(raw.begin(),end==std::string::npos?raw.end():raw.begin()+end+2,nullptr,false);
  if (!nodes.is_array()) return list;
  for (const auto& node: nodes) {
    try {
      if (node.at("type")!="PipeWire:Interface:Node") continue;
      const auto& p=node.at("info").at("props");
      std::string kind=p.at("media.class");
      std::string prefix;
      if (kind=="Stream/Output/Audio") prefix="App";
      else if (kind=="Audio/Sink") prefix="Output";
      else if (kind=="Audio/Source" || kind=="Audio/Source/Virtual") prefix="Input";
      else if ((kind.compare(0,6,"Audio/")==0 || kind=="Stream/Input/Audio" ||
                p.value("media.type","")=="Audio") && node.at("info").value("n-output-ports",0)>0)
        prefix=kind=="Stream/Input/Audio"?"Monitor":"Audio";
      else continue;
      auto serial=std::to_string(p.at("object.serial").get<unsigned long long>());
      // pw-dump can emit numeric or boolean values even for display labels.
      auto label=[&p](const char* key)->std::string {
        auto it=p.find(key);
        if (it==p.end() || it->is_null()) return {};
        if (it->is_string()) return it->get<std::string>();
        return it->is_primitive()?it->dump():"";
      };
      auto name=label("application.name");
      if (name.empty()) name=label("node.description");
      if (name.empty()) name=label("node.name");
      if (name.empty()) name="Audio";
      auto media=label("media.name");
      Source source{serial,prefix+": "+name+(media.empty()?"":" / "+media)+" ["+serial+"]",{},{},false,{}};
      if (kind=="Stream/Output/Audio") {
        source.app=label("application.name");
        if (source.app.empty()) source.app=label("node.name");
        source.binary=label("application.process.binary");
        source.media=media;
        source.running=node.at("info").value("state","")=="running";
      }
      list.push_back(source);
    } catch (const nlohmann::json::exception&) { continue; }
  }
  return list;
}

inline std::vector<Source> sources() {
  FILE* dump=popen("timeout 4 pw-dump -N","re");
  if (!dump) return {};
  std::string raw;
  char buf[8192];
  while (size_t n=fread(buf,1,sizeof(buf),dump)) raw.append(buf,n);
  if (pclose(dump)!=0) return {};
  return parseSources(raw);
}

inline bool cut(PCM& pcm, bool trim, bool normalize) {
  size_t first=pcm.size(),end=0;
  int peak=0;
  for (size_t i=0;i<pcm.size();i++) {
    int a=std::abs(int(pcm[i]));
    peak=std::max(peak,a);
    if (a>=64) {
      first=std::min(first,i);
      end=i+1;
    }
  }
  if (!peak || (trim && !end)) return false;
  if (trim) {
    constexpr size_t pad=rate/100;
    pcm.resize(std::min(pcm.size(),end+pad));
    pcm.erase(pcm.begin(),pcm.begin()+(first>pad?first-pad:0));
  }
  double gain=normalize?30000.0/peak:1.0;
  size_t fade=std::min(rate/500,pcm.size()/4);
  for (size_t i=0;i<pcm.size();i++) {
    double level=gain;
    if (fade) level*=double(std::min({fade,i,pcm.size()-1-i}))/fade;
    pcm[i]=short(std::lround(pcm[i]*level));
  }
  return true;
}

struct Take {
  PCM pcm;
  std::string error;
};

struct Recorder {
  std::atomic<bool> stop{false};
  std::atomic<size_t> frames{0};
  std::future<Take> job;
  ~Recorder() {
    stop=true;
    if (job.valid()) job.wait();
  }

  Take record(Source source,bool trim,bool normalize) {
    if (source.app.empty()) return capture(source,trim,normalize);
    while (!stop) {
      auto target=resolveApp(source,sources());
      if (stop) break;
      if (!target.serial.empty()) {
        auto take=capture(target,trim,normalize);
        if (!take.pcm.empty() || !take.error.empty()) return take;
      }
      for (int i=0;i<10 && !stop;i++) usleep(30000);
    }
    return {{},"Recording cancelled before audio started."};
  }

  Take capture(const Source& source,bool trim,bool normalize) {
    bool waitAudio=!source.app.empty();
    Take take;
    take.error="Could not start pw-record.";
    int pipefd[2];
    if (pipe2(pipefd,O_CLOEXEC)<0) return take;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions,pipefd[1],STDOUT_FILENO);
    std::string target="--target="+source.serial;
    const char* args[]={"pw-record",target.c_str(),"--channels=1","--format=s16",
      "--rate=48000","--latency=30ms","-P","{ node.dont-fallback=true node.dont-reconnect=true }","-",nullptr};
    pid_t pid;
    int status=posix_spawnp(&pid,args[0],&actions,nullptr,const_cast<char**>(args),environ);
    posix_spawn_file_actions_destroy(&actions);
    close(pipefd[1]);
    if (status) {
      close(pipefd[0]);
      return take;
    }
    constexpr size_t limit=rate*maxSeconds;
    pollfd input{pipefd[0],POLLIN,0};
    using Clock=std::chrono::steady_clock;
    auto deadline=Clock::now()+std::chrono::seconds(maxSeconds);
    auto nextCheck=Clock::now()+std::chrono::milliseconds(500);
    std::future<std::vector<Source>> scan;
    while (!stop && take.pcm.size()<limit && (waitAudio || Clock::now()<deadline)) {
      if (waitAudio && Clock::now()>=nextCheck) {
        if (!scan.valid()) scan=std::async(std::launch::async,sources);
        if (scan.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
          if (resolveApp(source,scan.get()).serial!=source.serial) break;
          nextCheck=Clock::now()+std::chrono::milliseconds(500);
        }
      }
      int rc=poll(&input,1,25);
      if (rc==0 || (rc<0 && errno==EINTR)) continue;
      if (rc<0) break;
      short buf[4096];
      ssize_t n=read(input.fd,buf,sizeof(buf));
      if (n<0 && errno==EINTR) continue;
      if (n<=0) break;
      // Some pw-record versions write link errors to the raw PCM pipe.
      if (n>=12 && std::memcmp(buf,"stream node ",12)==0) {
        if (waitAudio) break;
        if (take.pcm.empty()) {
          take.error="PipeWire target disconnected. Refresh and reselect the source.";
        }
        break;
      }
      if (waitAudio) {
        auto first=std::find_if(buf,buf+n/2,[trim](short sample) {
          return std::abs(int(sample))>=(trim?64:1);
        });
        if (first==buf+n/2) continue;
        waitAudio=false;
        deadline=Clock::now()+std::chrono::seconds(maxSeconds);
      }
      take.pcm.insert(take.pcm.end(),buf,buf+std::min(size_t(n)/2,limit-take.pcm.size()));
      frames=take.pcm.size();
    }
    close(input.fd);
    kill(pid,SIGKILL);
    while (waitpid(pid,&status,0)<0 && errno==EINTR) {}
    if (waitAudio) {
      if (WIFEXITED(status) && WEXITSTATUS(status)==127) return take;
      return {};
    }
    if (take.pcm.empty() || !cut(take.pcm,trim,normalize)) {
      take.error="No audio captured. Check the PipeWire source and refresh.";
      take.pcm.clear();
      return take;
    }
    take.error.clear();
    return take;
  }
};
}
