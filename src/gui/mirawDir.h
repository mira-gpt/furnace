#pragma once
#include "util.h"

inline String mirawFolder(String dir) {
  if (dir.empty() || dir=="~") dir=getHomeDir();
  else if (dir.compare(0,2,"~/")==0) dir=getHomeDir()+dir.substr(2);
  if (!dir.empty() && dir.back()!=DIR_SEPARATOR) dir+=DIR_SEPARATOR_STR;
  return dir;
}
