import sys
s=open('firmware/src/main.cpp').read()
a=s.index('// Copy the log to LOG_TMP'); b=s.index("// Undo the current roll's most recent shot")
open(sys.argv[1]+'/host.cpp','w').write(r'''
#include <string>
#include <map>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cassert>
#include <algorithm>
using std::min;
struct String{std::string s;String(const char*c=""):s(c){}String(std::string x):s(x){}
 size_t length()const{return s.size();}bool startsWith(const char*p)const{return s.rfind(p,0)==0;}
 int indexOf(char c,int f=0)const{auto r=s.find(c,f);return r==std::string::npos?-1:(int)r;}
 String substring(int a)const{return s.substr(a);}String&operator+=(const char*c){s+=c;return *this;}};
String operator+(String a,const char*b){return a.s+b;}String operator+(String a,const String&b){return a.s+b.s;}
std::map<std::string,std::string> fs;int writeBudget=1<<30;int failRename=0,renames=0;
struct File{std::string n;size_t p=0;bool ok=false;operator bool(){return ok;}size_t size(){return fs[n].size();}size_t position(){return p;}
 int available(){return size()-p;}bool seek(size_t x){if(x>size())return false;p=x;return true;}void close(){}
 size_t read(uint8_t*b,size_t k){k=min(k,size()-p);memcpy(b,fs[n].data()+p,k);p+=k;return k;}
 size_t write(const uint8_t*b,size_t k){k=min(k,(size_t)writeBudget);writeBudget-=k;fs[n].append((const char*)b,k);return k;}
 size_t print(const String&x){return write((const uint8_t*)x.s.data(),x.length());}
 String readStringUntil(char c){std::string o;while(p<size()){char d=fs[n][p++];if(d==c)break;o+=d;}return o;}};
enum{FILE_READ,FILE_WRITE};
struct{File open(const char*n,int m){File f;f.n=n;if(m==FILE_WRITE)fs[n]="";f.ok=fs.count(n);return f;}bool exists(const char*n){return fs.count(n);}
 bool remove(const char*n){return fs.erase(n);}bool rename(const char*a,const char*b){if(++renames==failRename)return false;if(!fs.count(a)||fs.count(b))return false;fs[b]=fs[a];fs.erase(a);return true;}}SD;
const char*LOG_FILE="/l",*LOG_TMP="/t",*LOG_BAK="/b";bool sdReady=true;
'''+s[a:b]+r'''
int main(){std::string pre="roll,frame,shutter,aperture,iso,uptime_ms\n",post;for(int i=1;i<200;i++)pre+="R02,"+std::to_string(i)+",1/60,f/8,100,5\n";
 for(int i=10;i<99;i++)post+="R01,"+std::to_string(i)+",1/60,f/8,100,5\n";
 std::string row="R01,1,1/125,f/5.6,400,99\n",orig=pre+row+post;
 auto reset=[&](std::string x){fs.clear();fs["/l"]=x;writeBudget=1<<30;renames=failRename=0;};
 reset(orig);assert(rewriteLoggedFrame("R01",1,"1/8000","f/1"));assert(fs["/l"]==pre+"R01,1,1/8000,f/1,400,99\n"+post&&fs.size()==1);
 reset(orig);assert(rewriteLoggedFrame("R01",1,nullptr,nullptr));assert(fs["/l"]==pre+post);
 reset(pre+row);assert(rewriteLoggedFrame("R01",1,"1s","f/32"));assert(fs["/l"]==pre+"R01,1,1s,f/32,400,99\n");
 reset(pre+row);assert(rewriteLoggedFrame("R01",1,nullptr,nullptr));assert(fs["/l"]==pre);
 reset(orig);assert(!rewriteLoggedFrame("R01",5,"1s","f/1"));assert(rewriteLoggedFrame("R01",5,nullptr,nullptr));assert(fs["/l"]==orig);
 for(int w:{0,100,(int)pre.size()+3,(int)orig.size()-5}){reset(orig);writeBudget=w;assert(!rewriteLoggedFrame("R01",1,"1/8000","f/1"));assert(fs["/l"]==orig);}
 for(int r:{1,2}){reset(orig);failRename=r;assert(!rewriteLoggedFrame("R01",1,"1s","f/1"));assert(fs["/l"]==orig);}
 puts("log rewrite ok");}''')
