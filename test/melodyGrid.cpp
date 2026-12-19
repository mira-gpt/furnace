#include "../src/gui/melodyGrid.h"
#include <cassert>

int main() {
  const int left[]={72,48,-1,0,-1,60};
  const int right[]={48,72,60,48,-1,60};
  const int expected[]={48,48,60,0,-1,60};
  for (int i=0; i<6; ++i) {
    assert(MelodyGrid::lowerPitch(left[i],right[i])==expected[i]);
    assert(MelodyGrid::lowerPitch(right[i],left[i])==expected[i]);
  }
  for (int length: {64,128}) {
    for (bool lead: {false,true}) {
      for (bool dbl: {false,true}) {
        MelodyGrid grid(length,16,4,true,dbl,lead);
        MelodyGrid phrase(length,32,4,true,dbl,lead);
        const int stride=length/64*(dbl && !lead ? 2 : 1);
        for (int step=0; step<128; ++step) {
          assert(grid.noteForStep(step,[](int row) { return row; })==step*stride%length);
          if (!lead) assert(phrase.noteForStep(step,[](int row) { return row; })==step*stride%length);
          const int last=(step+1)*stride%length;
          const int tail=last==0 ? length-1 : last-1;
          assert(grid.noteForStep(step,[tail](int row) { return row==tail ? 60 : 180; })==60);
        }
      }
    }
  }
  MelodyGrid shortGrid(32,16,4,true,false,false);
  MelodyGrid odd(60,16,4,true,false,false);
  MelodyGrid fixed(128,16,4,false,true,false);
  MelodyGrid eight(128,8,4,true,false,false);
  int attacks=0;
  for (int i=0; i<64; ++i) {
    auto note=[](int row) { return row; };
    assert(shortGrid.noteForStep(i,note)==(i%2 ? -1 : i/2));
    const int n=odd.noteForStep(i,note);
    if (n>=0) assert(n==attacks++);
    assert(fixed.noteForStep(i,note)==2*i);
    assert(eight.noteForStep(i,note)==4*i%128);
  }
  assert(attacks==60);
  MelodyGrid longGrid(128,16,4,false,false,false);
  assert(longGrid.noteForStep(64,[](int row) { return row; })==64);
  assert(longGrid.noteForStep(127,[](int row) { return row; })==127);
  assert(MelodyGrid(0,16,4,true,true,false).noteForStep(0,[](int) { return 64; })==-1);
}
