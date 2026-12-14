/* Local integrity guard. Detects changes to known files. Never makes
   an antivirus decision or overrides an OS security control. */
#include "identity.h"
typedef unsigned char Byte;
IMP int ReadFile(H,void*,D,D*,H);
IMP L BCryptOpenAlgorithmProvider(H*,const W*,const W*,D);
IMP L BCryptCreateHash(H,H*,Byte*,D,Byte*,D,D);
IMP L BCryptHashData(H,Byte*,D,D);
IMP L BCryptFinishHash(H,Byte*,D,D);
IMP L BCryptDestroyHash(H);
IMP L BCryptCloseAlgorithmProvider(H,D);
static H pinned[16];
static unsigned pin_count;
static Byte chunk[65536];
static const char *expected_sha(const W *name){
 for(unsigned j=0;j<sizeof(expected)/sizeof(expected[0]);++j){
  const W *a=expected[j].name,*b=name;
  while(*a&&*a==*b){++a;++b;}
  if(!*a&&!*b)return expected[j].hash;
 }
 return 0;
}
/* -1 read/hash error, 0 different, 1 identical */
static int compare_digest(H handle,const char *want){
 H algorithm=0,hash=0;
 Byte sum[32];
 int ok=-1;
 if(!want||BCryptOpenAlgorithmProvider(&algorithm,L"SHA256",0,0)<0)return -1;
 if(BCryptCreateHash(algorithm,&hash,0,0,0,0,0)<0)goto exit_hash;
 for(;;){
  D got=0;
  if(!ReadFile(handle,chunk,sizeof(chunk),&got,0))goto exit_hash;
  if(!got)break;
  if(BCryptHashData(hash,chunk,got,0)<0)goto exit_hash;
 }
 if(BCryptFinishHash(hash,sum,sizeof(sum),0)<0)goto exit_hash;
 ok=0;
 for(unsigned i=0;i<32;++i){
  const char *hex="0123456789abcdef";
  if(want[i*2]!=hex[sum[i]>>4]||want[i*2+1]!=hex[sum[i]&15])goto exit_hash;
 }
 ok=want[64]==0;
exit_hash:
 if(hash)BCryptDestroyHash(hash);
 BCryptCloseAlgorithmProvider(algorithm,0);
 return ok;
}
static void check_file(const W *location,const W *name,int hold){
 /* Read sharing only. No write/delete sharing or inherited handles. */
 if(!expected_sha(name)){
  fail(L"No release checksum is available for this file. Launch stopped.");
  return;
 }
 H h=BAD;
 D attr=GetFileAttributesW(location);
 if(attr!=0xffffffffu && !(attr&(0x400u|16u)))
  h=CreateFileW(location,0x80000000u,1,0,3,0x80,0);
 if(h==BAD||compare_digest(h,expected_sha(name))!=1||(hold&&pin_count>=16)){
  if(h!=BAD)CloseHandle(h);
  notice[0]=0;
  append(notice,1600,L"Launch stopped. Could not verify the contents of\n");
  append(notice,1600,location);
  append(notice,1600,L"\n\nUse the complete Carmelita 0.155.5 ZIP. Drag both items into the SafeHouse folder containing bin and data and choose Replace. Keep any security blocks in place.");
  fail(notice);
  return;
 }
 if(hold)pinned[pin_count++]=h;
 else CloseHandle(h);
}
static void check_payload(void){
 check_file(exe,L"Carmelita-Game.exe",1);
 if(!path(tmp,bin,L"\\Sly2-Official-Carmelita.exe"))fail(L"Invalid path.");
 check_file(tmp,L"Sly2-Official-Carmelita.exe",1);
 if(!path(tmp,bin,L"\\" EDITION_TAG))fail(L"Invalid edition path.");
 check_file(tmp,EDITION_TAG,1);
 if(!path(tmp,bin,L"\\Carmelita_JobComplete.frames"))fail(L"Invalid animation path.");
 check_file(tmp,L"Carmelita_JobComplete.frames",1);
 /* The stock Sly2-Release.exe is only a folder marker in inspect_root().
    It is never the child process or an input to the module. Its build can
    differ from the private helper verified above. */
}
