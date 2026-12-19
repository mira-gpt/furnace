#include "../src/gui/songFormats.h"
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  using FurnaceSongFormats::accepts;
  for (const char* name: {"MOD.Amiga Song","music.Mod","a.S3M","b.Xm","c.IT","d.fur","e.dmf","f.fc14"})
    assert(accepts(name));
  for (const char* name: {"MOD.","song.mod.zip","file.x","tool.exe","notes.txt","song.xm.bak","cover"})
    assert(!accepts(name));
#ifdef HAVE_SID_IMPORT
  assert(accepts("song.SID"));
#else
  assert(!accepts("song.SID"));
#endif
  if (argc!=2 || std::string(argv[1])!="--filter") return 0;
  std::string path;
  while (std::getline(std::cin,path))
    if (accepts(path.substr(path.find_last_of('/')+1))) std::cout << path << '\n';
}
