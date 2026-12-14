/* Carmelita, standard edition. The path resolver, identity checks, and
   game data and save selection all refer to the same SafeHouse root. */
typedef __WCHAR_TYPE__ W; typedef unsigned int D; typedef int L; typedef __UINTPTR_TYPE__ U; typedef void *H;
#define IMP __declspec(dllimport)
#define N 1024
#define C 16384
#define EDITION_TAG L"Carmelita-SFW.edition"
#define BAD ((H)(long long)-1)
IMP D GetModuleFileNameW(H,W*,D); IMP D GetFileAttributesW(const W*);
IMP D GetPrivateProfileStringW(const W*,const W*,const W*,W*,D,const W*);
IMP int WritePrivateProfileStringW(const W*,const W*,const W*,const W*);
IMP D GetEnvironmentVariableW(const W*,W*,D);
IMP void ExitProcess(unsigned); IMP D GetLastError(void); IMP int CloseHandle(H);
IMP int MessageBoxW(H,const W*,const W*,unsigned); IMP short GetAsyncKeyState(int);
IMP L CoInitializeEx(H,D); IMP void CoUninitialize(void); IMP void CoTaskMemFree(H);
typedef struct {H owner;H root;W*display;const W*title;unsigned flags;H callback;U param;int image;} Browse;
IMP H SHBrowseForFolderW(Browse*); IMP int SHGetPathFromIDListW(const void*,W*);
typedef struct {D cb;W*reserved;W*desktop;W*title;D x,y,xs,ys,xc,yc,fill,flags;unsigned short show,res2;unsigned char*res3;H in,out,err;} Startup;
typedef struct {H process,thread;D pid,tid;} Process;
typedef struct {D length;H descriptor;int inherit;} Security;
IMP int CreateProcessW(const W*,W*,H,H,int,D,H,const W*,Startup*,Process*);
IMP H CreateFileW(const W*,D,D,Security*,D,D,H);
IMP D WaitForSingleObject(H,D); IMP int GetExitCodeProcess(H,D*);
_Static_assert(sizeof(Startup)==104,"STARTUPINFO layout");
_Static_assert(sizeof(Process)==24,"PROCESS_INFORMATION layout");
_Static_assert(sizeof(Security)==24,"SECURITY_ATTRIBUTES layout");
static W root[N],bin[N],exe[N],ini[N],data[N],user[N],lang[N],hd[N],local[N],base[N],tmp[N],display[260],cmd[C],logpath[N],notice[1600],override[N];
static W launchdir[N];
static unsigned length(const W*s){unsigned n=0;while(s[n])n++;return n;}
static int append(W*d,unsigned cap,const W*s){unsigned a=length(d),b=length(s);if(a+b>=cap)return 0;for(unsigned i=0;i<=b;i++)d[a+i]=s[i];return 1;}
static int path(W*d,const W*s,const W*t){unsigned n=length(s);if(n && s[n-1]==L'\\' && *t==L'\\')++t;d[0]=0;return append(d,N,s)&&append(d,N,t);}
static int dir(const W*s){D v=GetFileAttributesW(s);return v!=0xffffffffUL&&(v&16);}
static int file(const W*s){D v=GetFileAttributesW(s);return v!=0xffffffffUL&&!(v&16);}
static int extracted(const W*s){return dir(s)&&path(tmp,s,L"\\extraction_manifest.json")&&file(tmp);}
static int choose(W*dest,const W*title){Browse b={0};b.display=display;b.title=title;b.flags=0x41;H p=SHBrowseForFolderW(&b);if(!p)return 0;int ok=SHGetPathFromIDListW(p,dest);CoTaskMemFree(p);return ok&&dir(dest);}
static void fail(const W*s){MessageBoxW(0,s,L"Carmelita 0.155.5 | Randyadr",0x10);ExitProcess(1);}
static void strip_trailing(W*s){unsigned n=length(s);while(n>3&&(s[n-1]==L'\\'||s[n-1]==L'/'))s[--n]=0;}
/* CRT quoting: quote each argument, double backslashes before a quote or the
 * closing delimiter. File system paths may contain spaces and Unicode. */
static int ch(W*d,unsigned cap,W c){unsigned n=length(d);if(n+1>=cap)return 0;d[n]=c;d[n+1]=0;return 1;}
static int arg(const W*s){if(cmd[0]&&!ch(cmd,C,L' '))return 0;if(!ch(cmd,C,L'"'))return 0;while(*s){unsigned sl=0;while(*s==L'\\'){++s;++sl;}unsigned k=sl;if(!*s||*s==L'"')k=sl*2+(*s==L'"');while(k--)if(!ch(cmd,C,L'\\'))return 0;if(*s&&!ch(cmd,C,*s++))return 0;}return ch(cmd,C,L'"');}
static int opt(const W*k,const W*v){return arg(k)&&arg(v);}
static void get(const W*k,W*d){if(GetPrivateProfileStringW(L"Paths",k,L"",d,N,ini)>=N-1)d[0]=0;strip_trailing(d);}
static int put(const W*k,const W*d){return WritePrivateProfileStringW(L"Paths",k,d,ini);}
static int parent(W*d,const W*s){if(!path(d,s,L""))return 0;strip_trailing(d);unsigned n=length(d);while(n&&d[n-1]!=L'\\'&&d[n-1]!=L'/')--n;if(!n)return 0;d[n>3?n-1:n]=0;return 1;}
#include "bin_layout.h"
#include "integrity.h"

static void locate_install(void) {
 enum LayoutResult r=resolve_bin(launchdir,root,bin);
 /* A ZIP placed one level too deep should explain the fix immediately. */
 if((r==FLAT_MISSING||r==FLAT_NONE)&&is_bin_path(launchdir)){
  int nested=path(tmp,launchdir,L"\\bin")&&plain_folder(tmp)
             &&ordinary_item(tmp,L"\\Carmelita-Game.exe")&&ordinary_item(launchdir,L"\\Sly2-Release.exe");
  if(nested||(parent(tmp,launchdir)&&is_bin_path(tmp)&&ordinary_item(tmp,L"\\Sly2-Release.exe")
              &&ordinary_item(launchdir,L"\\Carmelita-Game.exe")))
    fail(L"Found bin\\bin. Open the original ZIP and drag both items into the SafeHouse folder containing bin and data. Choose Replace, then run Carmelita.exe there.");
 }
 if(r!=FLAT_FOUND && r!=FLAT_MISSING){
  const W* prompt=r==FLAT_CHOOSE?
   L"Multiple SafeHouse installations found. Select one SafeHouse folder or its bin folder.":
   L"Choose SafeHouse or its bin folder. The mod files must be next to Sly2-Release.exe.";
  if(!choose(override,prompt))ExitProcess(0);
  r=resolve_bin(override,root,bin);
 }
 if(r==FLAT_MISSING){
  notice[0]=0;
  append(notice,1600,L"Incomplete Carmelita installation. Missing or unavailable file\n\n");
  append(notice,1600,flatPath);
  append(notice,1600,L"\n\nDrag both Carmelita.exe and the bin folder from the full ZIP into the SafeHouse folder that contains bin and data. Choose Replace for the mod files.");
  fail(notice);
 }
 if(r==FLAT_CHOOSE)fail(L"Select one specific SafeHouse installation.");
 if(r==FLAT_UNREADABLE)fail(L"Cannot inspect this folder. Select the installation directly.");
 if(r!=FLAT_FOUND)fail(L"Cannot locate a SafeHouse bin folder containing Sly2-Release.exe.");
 if(!path(exe,bin,L"\\Carmelita-Game.exe")||
    !path(ini,bin,L"\\Carmelita-Launch.ini")||
    !path(logpath,bin,L"\\Carmelita_LastLaunch.log"))fail(L"Install path too long.");
}
#include "runtime.h"
static void validate_output(const W* pathName) {
 D a=GetFileAttributesW(pathName);
 if(a==0xffffffffu){
   if(GetLastError()!=2)fail(L"Cannot inspect the launcher settings or log path.");
 }else if(a&(0x400u|16u)){
   fail(L"Launcher settings and log must be regular files.");
 }
}
static int envpath(const W*k,W*d){D n=GetEnvironmentVariableW(k,d,N);if(!n||n>=N){d[0]=0;return 0;}strip_trailing(d);return 1;}
static void fail_code(const W*prefix,D code){W hex[11]=L"0x00000000";for(int i=0;i<8;i++){unsigned v=(code>>(28-i*4))&15;hex[2+i]=(W)(v<10?L'0'+v:L'A'+v-10);}notice[0]=0;append(notice,1600,prefix);append(notice,1600,hex);append(notice,1600,L"\n\nLog: ");append(notice,1600,logpath);fail(notice);}
#include "discover.h"
void mainCRTStartup(void){D n=GetModuleFileNameW(0,launchdir,N);if(!n||n>=N)fail(L"Cannot locate the launcher.");while(n&&launchdir[n-1]!=L'\\'&&launchdir[n-1]!=L'/')n--;if(!n)fail(L"Cannot locate launcher folder.");launchdir[n==3?3:n-1]=0;
 int com=CoInitializeEx(0,2)>=0;
 int reset=(GetAsyncKeyState(0x10)&0x8000)!=0;
 locate_install();
 check_payload();
 pin_dependencies();
 validate_output(ini);
 validate_output(logpath);
 /* Locate either the portable root or standard installed data root. */
 if(!path(base,root,L"\\data"))fail(L"Install path too long.");
 D l=GetEnvironmentVariableW(L"LOCALAPPDATA",local,N);if(l&&l<N){strip_trailing(local);if(!append(local,N,L"\\SafeHouse"))local[0]=0;}else local[0]=0;
 discover_paths(reset);
 /* The existing adapter recognizes a selected Carmelita-Profile and does not
  * nest another profile. Derive the parent only for optional HD files. */
 get(L"Languages",lang);if(envpath(L"CARMELITA_LAUNCH_LANG",override)){if(!dir(override)||!path(lang,override,L""))fail(L"The specified language folder is unavailable.");}else if(!dir(lang)){if(parent(tmp,data))path(lang,tmp,L"\\sly2-languages");if(!dir(lang))path(lang,base,L"\\installations\\sly2-languages");if(!dir(lang)&&local[0])path(lang,local,L"\\installations\\sly2-languages");if(!dir(lang))lang[0]=0;}
 get(L"TexturePack",hd);if(envpath(L"CARMELITA_LAUNCH_HD",override)){if(!dir(override)||!path(hd,override,L""))fail(L"The specified texture pack folder is unavailable.");}else if(!dir(hd))hd[0]=0; /* optional; never force-enable */
 if(com)CoUninitialize();
 if(!arg(exe)||!opt(L"--data-dir",data)||!opt(L"--user-dir",user)||(lang[0]&&!opt(L"--languages-dir",lang))||(hd[0]&&!opt(L"--texture-pack",hd)))fail(L"Launch arguments too long.");
 if(!put(L"SafeHouseRoot",root)||!put(L"Data",data)||!put(L"User",user)||!put(L"Languages",lang))MessageBoxW(0,L"Could not save launcher paths. You can still play; you may be asked for them again.",L"Carmelita",0x30);
 /* The game writes its own ordinary diagnostics.
  * No writes to any stock executable or game-data files. */
 Security sec={sizeof(sec),0,1};H log=BAD,in=BAD;
 log=CreateFileW(logpath,0x40000000u,1,&sec,2,0x80,0);
 in=CreateFileW(L"NUL",0x80000000u,3,&sec,3,0x80,0);
 Startup si={0};Process pi={0};si.cb=sizeof(si);int inherit=log!=BAD&&in!=BAD;
 if(inherit){si.flags=0x100;si.in=in;si.out=si.err=log;}
 int ok=CreateProcessW(exe,cmd,0,0,inherit,0x08000000u,0,bin,&si,&pi);
 D launch_error=ok?0:GetLastError();
 if(log!=BAD)CloseHandle(log);
 if(in!=BAD)CloseHandle(in);
 if(!ok)fail_code(L"Could not start Carmelita-Game.exe. Windows error ",launch_error);
 CloseHandle(pi.thread);
 D result=0;D waited=WaitForSingleObject(pi.process,0xffffffffu);int got=(waited==0)&&GetExitCodeProcess(pi.process,&result);CloseHandle(pi.process);
 if(got&&result)fail_code(L"Carmelita game exited with code ",result);
 if(!got)fail(L"Could not monitor the Carmelita game process. Check Carmelita_LastLaunch.log in the SafeHouse bin folder.");
 while(pin_count)CloseHandle(pinned[--pin_count]);
 ExitProcess(0);
}
/* Compiler-generated structure/string initialization, no external CRT. */
void *memcpy(void*d,const void*s,__SIZE_TYPE__ n){unsigned char *a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
