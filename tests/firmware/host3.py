import sys
s=open('firmware/src/main.cpp').read()
def cut(a,b): i=s.index(a); return s[i:s.index(b,i)]
loop=s[s.index('void loop() {'):]
open(sys.argv[1]+'/host3.cpp','w').write(r'''
#include <cstdio>
#include <cassert>
#include <functional>
#define HIGH true
#define LOW false
enum{BUTTON_1,BUTTON_2,BUTTON_3,BUTTON_4,BUTTON_5,BUTTON_6};
unsigned long T=0;int count[6],cost=0;std::function<bool(int,unsigned long)> pin;
unsigned long millis(){return T;}void delay(int d){T+=d;}bool digitalRead(int p){return pin(p,T);}
void onButton(int);void updateSnake(unsigned long){}void handleButton(int i){count[i]++;T+=cost;onButton(i);}void drawDisplay(){T+=25;}
bool isRepeatable(int i){return i==2||i==3;}
struct{int contrast=0x6F,off=0;void setContrast(int c){contrast=c;}void setPowerSave(int o){off=o;}}display;
'''+cut('// Screen sleep, counted','// Debounce: a button')+cut('// Debounce: a button','// Rolls\n')+cut('void setScreen(','// ---------- Arduino')+cut('#define REPEAT_DELAY_MS','// Only buttons 3')+cut('// Debounced state of button','// ---------- Screen sleep')+'enum Mode{MODE_MENU,MODE_FORMAT,MODE_MAIN};Mode mode=MODE_MAIN;int formats=0;void runFormat(){formats++;mode=MODE_MAIN;}\n'+cut('#define FORMAT_HOLD_MS','bool undoFailed')+cut('void handleFormat(','void runFormat')+cut('void updateFormatHold(','void handleSaveFailed')+loop+r'''
void onButton(int i){if(mode==MODE_FORMAT)handleFormat(i);}
void run(unsigned long ms){auto e=T+ms;while((long)(e-T)>0)loop();}
int main(){
 auto reset=[&](unsigned long t){T=t;lastActivity=t;setScreen(SCREEN_ON);for(int i=0;i<6;i++){count[i]=0;lastStates[i]=rawStates[i]=HIGH;rawChangedAt[i]=t-1000;}};
 unsigned seed=1;auto rnd=[&]{seed=seed*1103515245+12345;return (seed>>16)&1;};
 for(unsigned long t0:{5000ul,(unsigned long)-200})for(int c:{0,150})for(int k=0;k<500;k++){ // noisy press + release = exactly one shot
  reset(t0);cost=c;pin=[&](int p,unsigned long t){unsigned long d=t-t0;if(p!=5)return true;if(d<50)return true;if(d<75)return (bool)rnd();if(d<300)return false;if(d<325)return (bool)rnd();return true;};
  run(700);if(count[5]!=1){printf("t0=%lu cost=%d k=%d count=%d\n",t0,c,k,count[5]);return 1;}}
 reset(5000);cost=0;pin=[&](int p,unsigned long t){return !(p==5&&t-5000>=100&&t-5000<120);};run(500);assert(count[5]==0); // 20ms glitch ignored
 reset(5000);pin=[&](int p,unsigned long t){unsigned long d=t-5000;return !(p==5&&d%200>=100);};run(1000);assert(count[5]==5); // fast deliberate presses
 reset(5000);pin=[&](int p,unsigned long t){return !(p==2&&t-5000<1500);};run(2000);printf("hold 1.5s -> %d steps\n",count[2]);assert(count[2]>5);
 reset(5000);pin=[&](int p,unsigned long t){return p!=5;};run(3000);assert(count[5]==1); // holding SHOT never repeats
 auto hold=[&](unsigned long from,unsigned long len,unsigned long t0){reset(t0);formats=0;formatHolding=false;mode=MODE_FORMAT;pin=[=](int p,unsigned long t){unsigned long d=t-t0;return !(p==5&&d>=from&&d<from+len);};run(6000);return formats;};
 for(unsigned long t0:{5000ul,(unsigned long)-1000}){assert(hold(100,2800,t0)==0&&!formatHolding);assert(hold(100,3300,t0)==1);assert(hold(100,5500,t0)==1);}
 reset(5000);formats=0;formatHolding=false;mode=MODE_FORMAT;lastStates[5]=rawStates[5]=LOW;pin=[&](int p,unsigned long){return p!=5;};run(6000);assert(formats==0); // OK still down from opening the screen
 for(unsigned long t0:{5000ul,(unsigned long)-60000}){reset(t0);mode=MODE_MAIN;unsigned long a=0,b=0;pin=[&](int p,unsigned long t){unsigned long d=t-t0;return !(p==5&&d>=a&&d<b);};
  run(29000);assert(screenState==SCREEN_ON&&display.contrast==0x6F);run(2000);assert(screenState==SCREEN_DIM&&display.contrast==1&&!display.off);
  a=T-t0;b=a+100;run(300);assert(count[5]==1&&screenState==SCREEN_ON&&display.contrast==0x6F);          // dim: the press counts
  run(121000);assert(screenState==SCREEN_OFF&&display.off);a=T-t0;b=a+100;run(300);assert(count[5]==1&&screenState==SCREEN_ON&&!display.off&&display.contrast==0x6F); // off: only wakes
  a=T-t0;b=a+100;run(300);assert(count[5]==2);}
 reset(5000);{unsigned long a=0,b=0;pin=[&](int p,unsigned long t){unsigned long d=t-5000;return !(p==2&&d>=a&&d<b);};run(121000);a=T-5000;b=a+3000;run(3500);assert(count[2]==0);   // holding the waking button does not repeat
  a=T-5000;b=a+40000;run(39000);assert(count[2]>100&&screenState==SCREEN_ON);}
 puts("debounce + format hold + sleep ok");}''')
