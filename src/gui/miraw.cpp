#if defined(__linux__) && defined(WITH_JSON) && defined(HAVE_SNDFILE)
#include "gui.h"
#include "misc/cpp/imgui_stdlib.h"
#include "imgui_internal.h"
#include "util.h"
#include "mirawCapture.h"

void FurnaceGUI::drawMiraw() {
  using namespace Miraw;
  static Recorder rec;
  static std::future<std::vector<Source>> scan;
  static bool refreshPending=true;
  static std::vector<Source> list;
  static Source selected;
  static String filter, status, recordingSong;
  static bool trim=true, normalize=false, otto=false;
  const auto now=std::chrono::seconds(0);
  if (rec.job.valid() && rec.job.wait_for(now)==std::future_status::ready) {
    Take take=rec.job.get();
    status.clear();
    if (!take.error.empty()) {
      status=take.error;
    } else if (recordingSong!=curFileName) {
      showError("Song changed. Recording not imported or saved.");
    } else if (e->song.ins.size()>=256 || e->song.sample.size()>=32768) {
      showError("No free sample or instrument slot.");
    } else {
      auto sample=std::make_unique<DivSample>();
      sample->name="Miraw-"+std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
      sample->depth=DIV_SAMPLE_DEPTH_16BIT;
      sample->centerRate=rate;
      if (!sample->init(take.pcm.size())) {
        showError("Cannot create sample.");
      } else {
        std::copy(take.pcm.begin(),take.pcm.end(),sample->data16);
        auto ins=std::make_unique<DivInstrument>();
        ins->type=otto?DIV_INS_ES5506:DIV_INS_AMIGA;
        ins->amiga.useSample=otto;
        ins->name=sample->name;
        int index=e->addSamplePtr(sample.release());
        if (index>=0) {
          curSample=index;
          samplePos=0;
          updateSampleTex=notifySampleChange=true;
          ins->amiga.initSample=index;
          int count=e->addInstrumentPtr(ins.release());
          if (count>0) {
            setCurIns(count-1);
            wantScrollListIns=updateFMPreview=true;
          } else showError("Cannot create instrument.");
          e->notifyPitchTable();
          nextWindow=GUI_WINDOW_SAMPLE_EDIT;
          MARK_MODIFIED;
          status="Imported into song. Use Save Sample to keep a WAV.";
        } else showError("Cannot import sample.");
      }
    }
  }
  if (!mirawOpen) {
    refreshPending=true;
    if (!rec.job.valid()) return;
  }
  if (scan.valid() && scan.wait_for(now)==std::future_status::ready) {
    list=scan.get();
    status=list.empty()?"No PipeWire sources. Check pw-dump and refresh.":"";
  }
  if (refreshPending && !scan.valid() && !rec.job.valid()) {
    refreshPending=false;
    scan=std::async(std::launch::async,Miraw::sources);
  }
  ImGui::SetNextWindowSize(ImVec2(480*dpiScale,210*dpiScale),ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Miraw Sampler",rec.job.valid()?nullptr:&mirawOpen,globalWinFlags)) {
    ImGui::BeginDisabled(rec.job.valid() || scan.valid());
    if (ImGui::Button(scan.valid()?"Scanning...###MirawRefresh":"Refresh###MirawRefresh"))
      scan=std::async(std::launch::async,Miraw::sources);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-40*dpiScale);
    ImGui::InputTextWithHint("##MirawFilter","Filter apps and devices...",&filter);
    ImGui::SameLine();
    if (ImGui::Button("X##MirawFilter")) filter.clear();
    String label=selected.app.empty()?"Choose PipeWire source":"App: "+selected.app+" (waiting)";
    bool found=false;
    for (auto& s:list) if (s.serial==selected.serial) { label=s.label; found=true; }
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##MirawSource",label.c_str())) {
      for (auto& s:list) {
        if (!filter.empty() && !ImStristr(s.label.c_str(),nullptr,filter.c_str(),nullptr)) continue;
        if (ImGui::Selectable(s.label.c_str(),s.serial==selected.serial)) { selected=s; found=true; }
      }
      ImGui::EndCombo();
    }
    ImGui::Checkbox("Auto Cut",&trim);
    ImGui::SameLine();
    ImGui::Checkbox("Normalize",&normalize);
    ImGui::EndDisabled();
    if (rec.job.valid()) {
      const auto count=rec.frames.load();
      const bool waiting=!selected.app.empty() && !count;
      if (ImGui::Button(waiting?"Cancel":"Stop + Import")) rec.stop=true;
      ImGui::SameLine();
      if (waiting) ImGui::Text("Waiting for audio: %s",selected.app.c_str());
      else ImGui::Text("REC %.1f / %d s",double(count)/rate,int(maxSeconds));
    } else {
      ImGui::BeginDisabled((!found && selected.app.empty()) || scan.valid());
      if (ImGui::Button("REC")) {
        if (e->song.ins.size()>=256 || e->song.sample.size()>=32768) showError("No free sample or instrument slot.");
        else {
          recordingSong=curFileName;
          otto=cursor.xCoarse>=0 && cursor.xCoarse<e->song.chans &&
            e->getPreferInsType(cursor.xCoarse)==DIV_INS_ES5506;
          rec.stop=false;
          rec.frames=0;
          status.clear();
          rec.job=std::async(std::launch::async,&Recorder::record,&rec,selected,trim,normalize);
        }
      }
      ImGui::EndDisabled();
    }
    ImGui::TextWrapped("%s",status.c_str());
  }
  ImGui::End();
  if (!mirawOpen) refreshPending=true;
}
#endif
