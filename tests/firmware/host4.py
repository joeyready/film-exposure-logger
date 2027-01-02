import sys,re
s=open('firmware/src/main.cpp').read()
def cut(a,b): i=s.index(a); return s[i:s.index(b,i)]
load=cut('int indexOfValue','void ensureRoll()')
open(sys.argv[1]+'/host4.cpp','w').write(r'''
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <map>
struct String{std::string s;String(const char*c=""):s(c){}String(std::string x):s(x){}const char*c_str()const{return s.c_str();}
int indexOf(char c,int f=0)const{auto r=s.find(c,f);return r==std::string::npos?-1:(int)r;}
String substring(int a,int b=-1)const{return b<0?s.substr(a):s.substr(a,b-a);}int toInt()const{return atoi(s.c_str());}
void trim(){while(!s.empty()&&isspace(s.back()))s.pop_back();}bool operator==(const char*c)const{return s==c;}};
std::map<std::string,std::string> fs;
struct File{std::string d;size_t p=0;bool ok=false;operator bool(){return ok;}int available(){return d.size()-p;}void close(){}
String readStringUntil(char c){std::string o;while(p<d.size()){char x=d[p++];if(x==c)break;o+=x;}return o;}};
enum{FILE_READ};struct{File open(const char*n,int){File f;f.ok=fs.count(n);if(f.ok)f.d=fs[n];return f;}}SD;
const char*LOG_FILE="/l",*ROLLS_FILE="/r";bool cardLoaded=false;int shutterIndex=12,apertureIndex=7;
'''+cut('const char* shutters[]','const int   isoValues')+'#define COUNT(a) (sizeof(a)/sizeof((a)[0]))\n#define DEFAULT_ISO 400\n'+cut('#define MAX_ROLLS','// UI modes')+cut('int findRoll(','bool rollFull')+load+r'''
int main(){std::string h="roll,frame,shutter,aperture,iso,uptime_ms\n";fs["/r"]="roll,event,iso, nickname\nR01,started,400,HP5\nR02,started,100\n";
auto go=[&](std::string log){fs["/l"]=log;rollCount=0;currentRoll=-1;lastLoggedShutter=lastLoggedAperture=-1;loadRolls();};
go(h);assert(lastLoggedShutter==-1&&lastLoggedAperture==-1);
go(h+"R01,1,1/60,f/8,400,1\nR02,1,1/1000,f/1.4,100,2\n");assert(!strcmp(shutters[lastLoggedShutter],"1/1000")&&!strcmp(apertures[lastLoggedAperture],"f/1.4")&&currentRoll==1);
go(h+"R01,1,30s,f/1,400,1\r\n");assert(lastLoggedShutter==1&&lastLoggedAperture==0);
go(h+"R01,1,1/60,f/8,400,1\nR01,2,1/5,f/3.5,400,1\n");assert(lastLoggedShutter==-1&&lastLoggedAperture==-1);
go(h+"R01,1,1/60,f/8,400,1\nR01,2,1/1");assert(lastLoggedShutter==-1&&rolls[0].nextFrame==3);
lastLoggedShutter=lastLoggedAperture=-1;useLastSettings();assert(shutterIndex==12&&apertureIndex==7);lastLoggedShutter=3;lastLoggedAperture=0;useLastSettings();assert(shutterIndex==3&&apertureIndex==0);puts("last settings ok");}''')
