import sys
s=open('firmware/src/main.cpp').read()
def cut(a,b): i=s.index(a); return s[i:s.index(b,i)]
open(sys.argv[1]+'/host6.cpp','w').write(r'''
#include <cstdio>
#include <cstring>
#include <cassert>
#define DEFAULT_ISO 400
struct{void println(const char*){}}Serial;int isoValues[]={400},isoIndex=0;bool cardLoaded=true,sdReady=true;
enum Mode{MODE_MENU,MODE_NEW_ROLL,MODE_CONFIRM_END,MODE_ROLLS_FULL};Mode mode=MODE_MENU;bool editingNick;void initNickEntry(){}
'''+cut('#define MAX_ROLLS','// UI modes')+cut('int findRoll(','// iso > 0 is written')+'bool appendRollEvent(const char*,const char*,int=0,const char*n=""){return true;}\n'+cut('bool createRoll(','// Change the current')+cut('void endCurrentRoll()','// ---------- SD')+cut('void ensureRoll()','// Mount the card again')+cut('void openNewRoll() {','void openEditName')+cut('void openEndRoll() {','void openReviewRoll()')+r'''
int main(){
 ensureRoll();assert(rollCount==1&&currentRoll==0);rolls[0].nextFrame=4;
 while(rollCount<99){openNewRoll();assert(mode==MODE_NEW_ROLL);assert(createRoll(400,"ABCDEFGHIJKL"));}
 assert(!strcmp(rolls[98].id,"R99")&&!createRoll(400));rolls[98].nextFrame=100;assert(totalShots()==102);
 openNewRoll();assert(mode==MODE_ROLLS_FULL);
 for(int i=0;i<98;i++){openEndRoll();assert(mode==MODE_CONFIRM_END);endCurrentRoll();assert(currentRoll>=0);}
 openEndRoll();assert(mode==MODE_ROLLS_FULL&&activeCount()==1&&pastCount()==98);
 rolls[currentRoll].active=false;currentRoll=-1;ensureRoll();assert(currentRoll==98&&rolls[98].active);   // a card with every roll ended still starts
 puts("roll limit ok");}''')
