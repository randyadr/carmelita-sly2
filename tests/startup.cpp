#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <openssl/evp.h>
using S=std::u16string;using D=uint32_t;using H=void*;using W=uint16_t;
static S root=u"V:\\PC Ports\\SafeHouse ü", bin=root+u"\\bin",launcher=root+u"\\Carmelita.exe";
static S data=root+u"\\data\\installations\\sly2",user=root+u"\\data\\user\\sly2";
static S game=bin+u"\\Carmelita-Game.exe",iniFile=bin+u"\\Carmelita-Launch.ini",logFile=bin+u"\\Carmelita_LastLaunch.log";
static std::map<S,D> fs;static std::map<S,S> ini;
static std::vector<S> choices;
static std::string mode;
static bool started=false,seenError=false;
static int openCount=0;
static D lastError=2;
static S cv(const W*p){return S((const char16_t*)p);}
static D wr(const S&s,W*d,D n){assert(s.size()<n);std::memcpy(d,s.c_str(),(s.size()+1)*2);return s.size();}
struct Input { S name;bool read=false;std::ifstream stream; };
static bool isEarly(){return mode=="nested"||mode=="nestedinner"||mode=="cancel"||mode=="noidentity"||mode=="badgame"||mode=="badhelper"||mode=="baddll"||
 mode=="incomplete"||mode=="nodll"||mode=="missingdata"||mode=="link"||mode=="canceluser";}
extern "C" {
void launch_test();
D GetModuleFileNameW(H,W*d,D n){return wr(launcher,d,n);}
D GetFileAttributesW(const W*p){auto it=fs.find(cv(p));lastError=it==fs.end()?2:0;return it==fs.end()?0xffffffffu:it->second;}
D GetLastError(){return lastError;}
static std::vector<std::pair<S,D>> listing;
int FindNextFileW(H,void* dst){
 if(listing.empty()){lastError=18;return 0;}
 auto e=listing.back();listing.pop_back();*(D*)dst=e.second;
 wr(e.first,(W*)dst+22,260);lastError=0;return 1;
}
H FindFirstFileW(const W*glob,void*dst){
 S pat=cv(glob);assert(pat.back()=='*');pat.pop_back();listing.clear();
 for(auto &e:fs){
  if(e.first.find(pat)!=0)continue;
  auto leaf=e.first.substr(pat.size());if(leaf.find(u"\\")==S::npos)listing.emplace_back(leaf,e.second);
 }
 if(!FindNextFileW(nullptr,dst)){lastError=2;return (void*)-1;}
 return (void*)4;
}
int FindClose(H h){assert(h==(H)4);listing.clear();return 1;}
int CoInitializeEx(H,D){return 0;}
void CoUninitialize(){}
void CoTaskMemFree(H){}
short GetAsyncKeyState(int){return (mode=="shift"||mode=="canceluser")?-32768:0;}
H SHBrowseForFolderW(void*){if(mode=="cancel"||(mode=="canceluser"&&choices.empty()))return nullptr;assert(!choices.empty());return (H)1;}
int SHGetPathFromIDListW(H,W*d){assert(!choices.empty());wr(choices.front(),d,260);choices.erase(choices.begin());return 1;}
D GetEnvironmentVariableW(const W*k,W*d,D n){
 S key=cv(k);assert(key!=u"PATH");
 if(key==u"LOCALAPPDATA")return wr(u"C:\\Users\\Test\\AppData\\Local",d,n);
 if(mode=="overrides"&&key==u"CARMELITA_LAUNCH_DATA")return wr(data,d,n);
 if(mode=="overrides"&&key==u"CARMELITA_LAUNCH_USER")return wr(user,d,n);
 return wr(u"",d,n);
}
D GetPrivateProfileStringW(const W*,const W*k,const W*,W*d,D n,const W*f){if(mode=="upgrade"&&cv(f)==bin+u"\\Carmelita-SFW\\Carmelita-Launch.ini"){
  if(cv(k)==u"Data")return wr(data,d,n);
  if(cv(k)==u"User")return wr(user,d,n);
 }
 assert(cv(f)==iniFile);return wr(ini[cv(k)],d,n);}
int WritePrivateProfileStringW(const W*,const W*k,const W*v,const W*f){assert(!isEarly()&&cv(f)==iniFile);ini[cv(k)]=cv(v);return 1;}
int MessageBoxW(H,const W*m,const W*,unsigned flags){
 assert((flags&15)!=3);
 std::map<std::string,S> messages={{"nested",u"bin\\bin"},{"nestedinner",u"bin\\bin"},{"missingdata",u"extraction_manifest"},{"incomplete",bin+u"\\Sly2-Official-Carmelita.exe"},
 {"noidentity",u"No release checksum"},{"nodll",u"dependency"},{"badgame",u"verify"},{"badhelper",u"Sly2-Official-Carmelita.exe"},{"baddll",u"SDL2.dll"},
 {"link",u"regular files"},{"launcherror",u"0x0000007E"},{"exiterror",u"0x00000002"}};
 assert(messages.count(mode)&&cv(m).find(messages[mode])!=S::npos);
 seenError=true;return 1;
}
void ExitProcess(unsigned code){
 assert(choices.empty());
 assert(started!=isEarly());
 assert(seenError==(code!=0));
 if(mode=="cancel"||mode=="canceluser")assert(!code);
 else if(isEarly()||mode=="exiterror"||mode=="launcherror")assert(code);
 else assert(!code&&openCount==0);
 std::cout<<"PASS "<<mode<<std::endl;std::exit(0);
}
H CreateFileW(const W*p,D acc,D share,H sec,D action,D,H){
 if(acc==0x80000000u&&cv(p)!=u"NUL"){
  assert(cv(p)!=bin+u"\\Sly2-Release.exe");
  assert(!sec&&action==3&&share==1&&fs.count(cv(p)));openCount++;return new Input{cv(p)};
 }
 assert(!isEarly()&&sec&&(cv(p)==logFile||cv(p)==u"NUL"));return (H)1;
}
int CloseHandle(H h){if((uintptr_t)h>4){delete static_cast<Input*>(h);openCount--;}return 1;}
int GetFileSizeEx(H,long long*size){*size=19;return 1;}
H CreateFileMappingW(H,H,D,D,D,const W*){assert(false);return nullptr;}
H MapViewOfFile(H,D,D,D,uintptr_t){assert(false);return nullptr;}
int UnmapViewOfFile(const void*){assert(false);return 0;}
int ReadFile(H handle,void*p,D size,D*count,H){
 auto &in=*static_cast<Input*>(handle);
 if(mode=="payload"){
  auto leaf=in.name.substr(in.name.find_last_of(u"\\")+1);

  if(leaf.find(u".dll")==S::npos){
   if(!in.read){
    in.stream.open(std::string(leaf.begin(),leaf.end()),std::ios::binary);
    assert(in.stream); in.read=true;
   }
   in.stream.read((char*)p,size);
   *count=in.stream.gcount();return !in.stream.bad();
  }
 }
 if(in.read){*count=0;return 1;}
 in.read=true;std::string sample="inert host fixture";
 if((mode=="badgame"&&in.name==game)||(mode=="badhelper"&&in.name==bin+u"\\Sly2-Official-Carmelita.exe")||(mode=="baddll"&&in.name==bin+u"\\SDL2.dll"))sample+="!";
 assert(size>sample.size());memcpy(p,sample.data(),sample.size());*count=sample.size();return 1;
}
int BCryptOpenAlgorithmProvider(H*a,const W*n,const W*,D){assert(cv(n)==u"SHA256");*a=(H)EVP_sha256();return 0;}
int BCryptCreateHash(H a,H*b,void*,D,void*,D,D){*b=EVP_MD_CTX_new();return EVP_DigestInit_ex((EVP_MD_CTX*)*b,(EVP_MD*)a,NULL)?0:-1;}
int BCryptHashData(H a,void*b,D n,D){return EVP_DigestUpdate((EVP_MD_CTX*)a,b,n)?0:-1;}
int BCryptFinishHash(H a,unsigned char*b,D n,D){assert(n==32);return EVP_DigestFinal_ex((EVP_MD_CTX*)a,b,NULL)?0:-1;}
int BCryptDestroyHash(H a){EVP_MD_CTX_free((EVP_MD_CTX*)a);return 0;}
int BCryptCloseAlgorithmProvider(H,D){return 0;}
int CreateProcessW(const W*e,W*c,H,H,int,D,H,const W*cwd,H,H pi){
 assert(!isEarly()&&cv(e)==game&&cv(cwd)==bin);
 S expected=u"\""+game+u"\" \"--data-dir\" \""+data+u"\" \"--user-dir\" \""+user+u"\"";
 if(mode=="custom"||mode=="ambiguous")expected+=u" \"--languages-dir\" \""+root+u"\\data\\installations\\sly2-languages\"";
 if(mode=="saved")expected+=u" \"--languages-dir\" \"V:\\Language\" \"--texture-pack\" \"V:\\HD\"";
 assert(cv(c)==expected&&ini[u"SafeHouseRoot"]==root&&ini[u"Data"]==data&&ini[u"User"]==user);
 assert(openCount==(mode=="optional"?10:14));
 ((H*)pi)[0]=(H)2;((H*)pi)[1]=(H)3;
 started=true;lastError=126;return mode!="launcherror";
}
D WaitForSingleObject(H,D){return 0;}
int GetExitCodeProcess(H,D*p){*p=mode=="exiterror"?2:0;return 1;}
}
int main(int argc,char**argv){
 assert(argc==2);mode=argv[1];
 fs[root]=fs[bin]=16;
 for(auto n:{u"Sly2-Release.exe",u"Carmelita-SFW.edition",u"Carmelita-Game.exe",u"Carmelita_JobComplete.frames",u"Sly2-Official-Carmelita.exe",u"avcodec-61.dll",u"avutil-59.dll",u"swscale-8.dll",u"SDL2.dll",u"libwinpthread-1.dll",u"libc++.dll"})fs[bin+u"\\"+n]=0;
 if(mode!="optional")for(auto n:{u"libunwind.dll",u"avformat-61.dll",u"xaudio2_9redist.dll",u"openxr_loader.dll"})fs[bin+u"\\"+n]=0;
 if(mode=="bin"||mode=="otherstock")launcher=bin+u"\\Carmelita.exe";
 if(mode=="legacy"){
  S old=bin+u"\\Carmelita-SFW";fs[old]=16;
  launcher=old+u"\\Carmelita.exe";fs[old+u"\\Carmelita-Game.exe"]=0;
 }
 if(mode=="nested"||mode=="nestedinner"){
  S nest=bin+u"\\bin";fs[nest]=16;fs[nest+u"\\Carmelita-Game.exe"]=0;
  fs.erase(game);launcher=(mode=="nested"?bin:nest)+u"\\Carmelita.exe";
 }
 if(mode=="outside"||mode=="cancel"){launcher=u"E:\\Other\\Carmelita.exe";if(mode=="outside")choices={bin};}
 if(mode=="incomplete"){fs.erase(bin+u"\\Sly2-Official-Carmelita.exe");}
 if(mode=="link")fs[logFile]=0x400;
 if(mode=="nodll")fs.erase(bin+u"\\SDL2.dll");
 if(mode=="saved"||mode=="overrides"||mode=="shift"){
  data=u"V:\\Game data\\sly 2";user=u"V:\\Saves\\Carmelita-Profile";
  if(mode=="saved"){ini[u"Data"]=data;ini[u"User"]=user;ini[u"Languages"]=u"V:\\Language";ini[u"TexturePack"]=u"V:\\HD";fs[u"V:\\Language"]=fs[u"V:\\HD"]=16;ini[u"SafeHouseRoot"]=u"V:\\Stale install";}
  if(mode=="shift")choices={data,user};
 }
 if(mode=="local"){data=u"C:\\Users\\Test\\AppData\\Local\\SafeHouse\\installations\\sly2";user=u"C:\\Users\\Test\\AppData\\Local\\SafeHouse\\user\\sly2";}
 S standard=user;
 if(mode=="otherstock"||mode=="rootprofile"||mode=="fresh"||mode=="stale"||mode=="rootwithstock"){
  launcher=bin+u"\\Carmelita.exe";user=root;
  if(mode!="fresh")fs[root+u"\\Carmelita-Profile"]=16;
  if(mode=="stale"){ini[u"User"]=u"Y:\\Old folder";ini[u"Data"]=u"Y:\\Unavailable";}
  if(mode=="rootwithstock"){fs[standard]=16;fs[standard+u"\\Saves"]=16;}
 }
 if(mode=="oldlayout"){user=root+u"\\user\\sly2";fs[user+u"\\Saves"]=16;}
 if(mode=="binprofile"){user=bin;fs[user+u"\\Carmelita-Profile"]=16;}
 if(mode=="canceluser")choices={data};
 if(mode=="stockprofile"){fs[user+u"\\Carmelita-Profile"]=16;fs[root+u"\\Carmelita-Profile"]=16;}
 if(mode=="custom"||mode=="ambiguous"){
  S parent=root+u"\\data\\installations";fs[parent]=16;
  data=parent+u"\\Sly 2 - Band of Thieves";
  for(auto name:{u"Sly3",u"Sly1",u"Sly20",u"sly2-languages",u"Sly 2 - Linked"}){
   S other=parent+u"\\"+name;fs[other]=S(name)==u"Sly 2 - Linked"?0x410:16;
   fs[other+u"\\extraction_manifest.json"]=0;
  }
  if(mode=="ambiguous"){S other=parent+u"\\sly2-alt";fs[other]=16;fs[other+u"\\extraction_manifest.json"]=0;choices={data};}
 }
 if(mode=="othergame"){S other=root+u"\\Sly3";fs[other]=16;fs[other+u"\\extraction_manifest.json"]=0;
  data=u"G:\\Sly 2";choices={data};}
 if(mode=="both"){
  S other=u"C:\\Users\\Test\\AppData\\Local\\SafeHouse";
  fs[other+u"\\installations\\sly2"]=16;fs[other+u"\\installations\\sly2\\extraction_manifest.json"]=0;
  fs[other+u"\\user\\sly2"]=16;fs[other+u"\\user\\sly2\\Carmelita-Profile"]=16;
 }
 if(mode=="upgrade"){
  launcher=bin+u"\\Carmelita.exe";
  fs[bin+u"\\Carmelita-SFW"]=16;fs[bin+u"\\Carmelita-SFW\\Carmelita-Launch.ini"]=0;
  data=u"G:\\My Game";user=u"V:\\My Saves\\Carmelita-Profile";
 }
 if(mode=="renamed"||mode=="multisave"){
  S p=root+u"\\data\\user";fs[p]=16;
  user=p+u"\\Sly 2 - Band of Thieves";fs[user+u"\\Saves"]=16;
  fs[p+u"\\sly3"]=16;fs[p+u"\\sly3\\Saves"]=16;
  if(mode=="multisave"){
   fs[p+u"\\sly2-alt"]=16;fs[p+u"\\sly2-alt\\Carmelita-Profile"]=16;
   choices={user};
  }
 }
 fs[data]=fs[user]=16;
 if(mode=="missingdata")choices={data};else fs[data+u"\\extraction_manifest.json"]=0;
 launch_test();return 1;
}
