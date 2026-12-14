/* Test the real resolver and Win32-style UTF-16 paths against an in-memory
   file tree. No actual game, Windows executables or Windows APIs are used. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef __WCHAR_TYPE__ W;
typedef unsigned int D;
typedef void *H;
#define IMP
#define BAD ((H)(long long)-1)
#define N 1024
#include "paths.h"
D GetFileAttributesW(const W*);
D GetLastError(void);
#include "../launcher/bin_layout.h"
typedef struct { W item[N]; D attr; } Node;
static Node tree[96];
static W search[N],out[N],bout[N];
static D used,pos,err,open_count,failed,checks;
static int equal(const W *a,const W *b){
 while(*a&&*a==*b){a++;b++;}
 return *a==*b;
}
static void reset(void){assert(!open_count);used=pos=err=failed=0;}
static void node(const W *root,const W *suffix,D a){
 assert(used<96&&path(tree[used].item,root,suffix));tree[used++].attr=a;
}
static void folder(const W *s){node(s,L"",16);}
static void install(const W *root,int omit){
 folder(root);
 node(root,L"\\bin",16);
 const W *names[]={L"\\bin\\Sly2-Release.exe",L"\\bin\\Carmelita-SFW.edition",
 L"\\bin\\Carmelita-Game.exe",L"\\bin\\Sly2-Official-Carmelita.exe",L"\\bin\\Carmelita_JobComplete.frames"};
 for(int i=0;i<5;i++)if(i!=omit)node(root,names[i],0);
}
D GetFileAttributesW(const W *s){
 for(int i=used-1;i>=0;i--)if(equal(s,tree[i].item))return tree[i].attr;
 return 0xffffffffu;
}
D GetLastError(void){return err;}
int FindNextFileW(H scan,FlatFindData *data){
 assert(scan==tree&&open_count==1);
 if(failed==2&&pos){err=5;return 0;}
 while(pos<used){
  Node *n=&tree[pos++];
  unsigned k=0;while(search[k]&&n->item[k]==search[k])k++;
  if(search[k]||!n->item[k])continue;
  const W *name=n->item+k;
  unsigned i=0;while(name[i]&&name[i]!='\\')i++;
  if(name[i]||i>=260)continue;
  data->flags=n->attr;
  memcpy(data->name,name,(i+1)*sizeof(W));
  return 1;
 }
 err=18;return 0;
}
H FindFirstFileW(const W* pattern,FlatFindData *data){
 assert(!open_count);if(failed==1){err=5;return BAD;}
 assert(path(search,pattern,L""));search[length(search)-1]=0;pos=0;open_count++;
 if(FindNextFileW(tree,data))return tree;
 open_count--;err=2;return BAD;
}
int FindClose(H h){assert(h==tree&&open_count==1);open_count--;return 1;}
static void test(const W *from,enum LayoutResult want,const W* root){
 out[0]=bout[0]='z';
 enum LayoutResult got=resolve_bin(from,out,bout);
 if(got!=want)fprintf(stderr,"scenario %u observed %d expected %d\n",checks+1,got,want);
 assert(got==want&&!open_count);
 if(want==FLAT_FOUND){
  W expected[N];assert(path(expected,root,L"\\bin")&&equal(root,out)&&equal(expected,bout));
 }else assert(!out[0]&&!bout[0]);
 checks++;
}
#define P L"C:\\Games"
#define A P L"\\SafeHouse"
#define B P L"\\SafeHouse 2"
int main(void){
 reset();folder(P);install(A,-1);
 test(A,FLAT_FOUND,A);test(A L"\\bin",FLAT_FOUND,A);
 test(A L"\\bin\\",FLAT_FOUND,A);test(P,FLAT_FOUND,A);
 test(A L"\\bin\\Carmelita-SFW",FLAT_NONE,0);
 folder(A L"\\bin\\Carmelita-SFW");test(A L"\\bin\\Carmelita-SFW",FLAT_FOUND,A);
 folder(A L"\\bin\\Carmelita-SFW-old");test(A L"\\bin\\Carmelita-SFW-old",FLAT_NONE,0);
 folder(A L"\\bin\\cArmELiTa-sfw");test(A L"\\bin\\cArmELiTa-sfw",FLAT_FOUND,A);
 node(A,L"\\bin\\Carmelita-sfw",0x410);test(A L"\\bin\\Carmelita-sfw",FLAT_NONE,0);
 install(B,-1);test(P,FLAT_CHOOSE,0);test(B,FLAT_FOUND,B);
 reset();folder(P);install(A,2);install(B,-1);test(P,FLAT_CHOOSE,0);
 reset();folder(P);install(A,3);install(A L"\\other",-1);test(A,FLAT_MISSING,0);
 for(int i=1;i<5;i++){reset();install(A,i);test(A,FLAT_MISSING,0);}
 reset();install(A,0);test(A,FLAT_NONE,0);
 reset();folder(P);folder(A);folder(A L"\\bin");install(A L"\\bin\\Carmelita-SFW",-1);
 test(A,FLAT_NONE,0);
 reset();folder(P);install(A,-1);node(A,L"\\bin",0x410);test(P,FLAT_NONE,0);
 reset();folder(P);install(A,-1);node(A,L"",0x410);test(P,FLAT_NONE,0);
 reset();install(A,-1);node(A,L"\\bin\\Carmelita-Game.exe",0x400);test(A,FLAT_MISSING,0);
 reset();folder(P);folder(A);install(A L"\\inner",-1);test(P,FLAT_NONE,0);
 reset();folder(P);install(P L"\\Édition 東京",-1);test(P,FLAT_FOUND,P L"\\Édition 東京");
 reset();folder(P);test(P,FLAT_NONE,0);failed=1;test(P,FLAT_UNREADABLE,0);
 reset();folder(P);install(A,-1);failed=2;test(P,FLAT_UNREADABLE,0);
 reset();test(0,FLAT_NONE,0);test(L"",FLAT_NONE,0);
 reset();install(A,-1);folder(A L"\\Other");test(A L"\\Other",FLAT_NONE,0);
 reset();folder(P);folder(P L"\\PLACE-IN-SAFEHOUSE-bin-Folder");test(P,FLAT_NONE,0);
 reset();install(A,-1);install(A L"\\Older",-1);test(A,FLAT_FOUND,A);
 W oversized[N+20];for(int i=0;i<N+19;i++)oversized[i]='a';oversized[N+19]=0;
 test(oversized,FLAT_NONE,0);
 printf("%u layout checks passed\n",checks);
}
