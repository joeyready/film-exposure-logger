import sys
s=open('firmware/src/main.cpp').read()
def cut(a,b): i=s.index(a); return s[i:s.index(b,i)]
open(sys.argv[1]+'/host5.cpp','w').write(r'''
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <cstring>
#include <cassert>
#include <algorithm>
using std::max;
#define HIGH true
#define LOW false
bool lastStates[6]={HIGH,HIGH,HIGH,HIGH,HIGH,HIGH};
enum Mode{MODE_MENU,MODE_SNAKE};Mode mode=MODE_MENU;
unsigned long T=0;unsigned long millis(){return T;}long random(long n){return rand()%n;}
int u8g2_font_6x13B_tf,u8g2_font_6x10_tf;
struct{void in(int x,int y,int w,int h){assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=128&&y+h<=64);}   // everything stays on the screen
void setDrawColor(int){}void setFont(int){}void drawBox(int x,int y,int w,int h){in(x,y,w,h);}void drawFrame(int x,int y,int w,int h){in(x,y,w,h);}
void drawPixel(int x,int y){in(x,y,1,1);}void drawVLine(int x,int y,int h){in(x,y,1,h);}void drawHLine(int x,int y,int w){in(x,y,w,1);}
void drawStr(int x,int y,const char*t){in(x,y-7,6*strlen(t),8);}}display;
void drawHeader(const char*){}void drawControls(const char*,const char*b,bool){assert(strlen(b)==4);}
'''+cut('// ---------- Film Snake','void drawDisplay() {\n')+r'''
void drawDisplay(){drawSnake();}
void step(){T+=SNAKE_SLOW_MS;updateSnake(T);}
bool at(int x,int y){return snake[0].x==x&&snake[0].y==y;}
void open(){openFilmSnake();snakeFilm={0,0};drawDisplay();}
int next(Cell c){if(c.y==0)return c.x?0:2;if(c.x%2==0)return c.y<8?2:1;return c.y>1||c.x==25?3:1;}
int main(){
 for(unsigned long t0:{5000ul,(unsigned long)-300}){T=t0;      // also across the clock rolling over
  open();step();assert(at(8,4)&&snakeState==SNAKE_READY);
  handleSnake(0);step();assert(at(9,4));T+=SNAKE_SLOW_MS-1;updateSnake(T);assert(at(9,4));
  handleSnake(3);handleSnake(0);step();step();assert(at(8,3));
  handleSnake(5);step();assert(at(8,3)&&snakeState==SNAKE_PAUSED);
  handleSnake(5);for(int i=0;i<8;i++)step();assert(at(0,3)&&snakeState==SNAKE_PLAYING);step();assert(snakeState==SNAKE_LOST);
  handleSnake(3);assert(snakeState==SNAKE_LOST);handleSnake(5);assert(snakeState==SNAKE_PLAYING&&snakeScore()==0);}
 open();snakeFilm={9,4};handleSnake(5);step();assert(snakeLength==4);snakeFilm={0,0};
 handleSnake(2);handleSnake(0);step();step();handleSnake(3);step();assert(snakeState==SNAKE_PLAYING);   // where the tail just was
 open();handleSnake(5);snakeFilm={9,4};step();snakeFilm={10,4};step();snakeFilm={0,0};
 handleSnake(2);handleSnake(0);step();step();handleSnake(3);step();assert(snakeState==SNAKE_LOST);      // its own body
 auto moved=[&](int ms){int x=snake[0].x;for(int i=0;i<ms;i+=10){T+=10;updateSnake(T);}return snake[0].x-x;};
 open();handleSnake(5);assert(moved(520)==2);lastStates[1]=LOW;handleSnake(1);assert(moved(190)==0);assert(moved(400)>=6);lastStates[1]=HIGH;assert(moved(520)<=2);  // hold to boost
 open();handleSnake(5);lastStates[0]=LOW;handleSnake(0);assert(moved(780)==3);lastStates[0]=HIGH;      // not with another arrow
 for(int g=0;g<20;g++){openFilmSnake();handleSnake(5);
  for(int i=0;i<99999&&snakeState==SNAKE_PLAYING;i++){int d=next(snake[0]);if(d!=snakeDir)handleSnake(d);int n=snakeScore()/10;assert(snakeStepMs()==(n<6?260-30*n:80));step();}
  assert(snakeState==SNAKE_WON&&snakeScore()==231);}
 handleSnake(4);assert(mode==MODE_MENU);puts("film snake ok");}''')
