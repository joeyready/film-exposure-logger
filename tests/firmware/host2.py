import sys,re
T=sys.argv[1]
exec(open(T+'/host.py').read().replace("sys.argv[1]+'/host.cpp'","'/dev/null'")) # sanity: markers still present
h=open(T+'/host.cpp').read(); shim=h[:h.index('// Copy the log to LOG_TMP')]
shim=shim.replace('size_t length()const','char operator[](size_t i)const{return s[i];}size_t length()const')
shim=shim.replace(' size_t read(uint8_t*b',' int read(){return p<size()?(uint8_t)fs[n][p++]:-1;}\n size_t read(uint8_t*b')
shim=shim.replace('enum{FILE_READ,FILE_WRITE};','enum{FILE_READ,FILE_WRITE,FILE_APPEND};bool dead=false;').replace('f.ok=fs.count(n);return f;','if(m==FILE_APPEND&&!fs.count(n))fs[n]="";f.ok=!dead&&fs.count(n);return f;')
shim+='''struct Roll{char id[8];int nextFrame;int iso;}rolls[2]={{"R01",5,400}};int currentRoll=0;const char*shutters[]={"1/125"};const char*apertures[]={"f/8"};int shutterIndex=0,apertureIndex=0;unsigned long shotTime=777;
'''
s=open('firmware/src/main.cpp').read();i=s.index('bool logEndsWith');j=s.index('// Copy the log to LOG_TMP')
open(T+'/host2.cpp','w').write(shim+s[i:j]+r'''
int main(){std::string o="roll,frame\nR01,4,1s,f/8,400,1\n",row="R01,5,1/125,f/8,400,777\n";
 fs["/l"]=o;assert(logFrame()&&fs["/l"]==o+row);assert(logFrame()&&fs["/l"]==o+row);
 for(int w=0;w<(int)row.size();w++){fs["/l"]=o;writeBudget=w;assert(!logFrame());writeBudget=1<<30;assert(logFrame());assert(fs["/l"]==o+(w?row.substr(0,w)+"\n":"")+row);}
 fs["/l"]=o;dead=true;assert(!logFrame());dead=false;assert(fs["/l"]==o);fs.clear();assert(!logFrame()&&fs.empty());puts("logFrame ok");}''')
