#pragma once

#include <string>

namespace FurnaceSongFormats {
static constexpr char patterns[]=
  "*.fur *.dmf *.mod *.s3m *.xm *.it *.fc13 *.fc14 *.smod *.fc *.ftm *.0cc *.dnm *.eft *.fub *.tfe *.mid *.midi *.kar *.smf"
#ifdef HAVE_SID_IMPORT
  " *.sid *.SID"
#endif
  ;

inline bool accepts(std::string name) {
  for (char& ch: name) {
    if (ch>='A' && ch<='Z') ch+='a'-'A';
  }
  if (name.size()>4 && name.compare(0,4,"mod.")==0) return true;
  const auto dot=name.rfind('.');
  if (dot==std::string::npos || dot==0 || name.find(' ',dot)!=std::string::npos) return false;
  static const std::string filter=std::string(patterns)+" ";
  return filter.find("*"+name.substr(dot)+" ")!=std::string::npos;
}
}
