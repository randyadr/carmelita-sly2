/* Carmelita | Randyadr | standard edition, flat SafeHouse layout
   Read-only discovery. File presence is not approval to execute anything.
   Uses launcher path helpers, GetFileAttributesW and the Win32 directory API. */
#pragma once
typedef struct {
 D flags, time_fields[6], size_high, size_low, reserved[2];
 W name[260], alternate[14];
} FlatFindData;
_Static_assert(sizeof(FlatFindData)==592,"WIN32_FIND_DATAW layout");
IMP H FindFirstFileW(const W*,FlatFindData*);
IMP int FindNextFileW(H,FlatFindData*);
IMP int FindClose(H);

enum LayoutResult {
 FLAT_NONE, FLAT_FOUND, FLAT_CHOOSE, FLAT_MISSING, FLAT_UNREADABLE
};
static W flatBase[N],flatBin[N],flatPath[N],flatFirst[N],flatChild[N],flatGlob[N];
static FlatFindData entry;
static int plain_folder(const W *s){
 D a=GetFileAttributesW(s);
 return a!=0xffffffffu && (a&16u) && !(a&0x400u);
}
static int ordinary_item(const W *dir,const W *leaf){
 if(!path(flatPath,dir,leaf))return 0;
 D a=GetFileAttributesW(flatPath);
 return a!=0xffffffffu && !(a&(0x400u|16u));
}
static int is_bin_path(const W *s){
 unsigned n=length(s);
 if(n<3)return 0;
 if(n>3 && s[n-4]!='\\' && s[n-4]!='/')return 0;
 return (s[n-3]|32)=='b' && (s[n-2]|32)=='i' && (s[n-1]|32)=='n';
}
static enum LayoutResult inspect_root(const W *s){
 if(!plain_folder(s)||!path(flatBin,s,L"\\bin")||!plain_folder(flatBin)
    ||!ordinary_item(flatBin,L"\\Sly2-Release.exe"))return FLAT_NONE;
 if(!ordinary_item(flatBin,L"\\Carmelita-SFW.edition")||
    !ordinary_item(flatBin,L"\\Carmelita-Game.exe")||
    !ordinary_item(flatBin,L"\\Sly2-Official-Carmelita.exe")||
    !ordinary_item(flatBin,L"\\Carmelita_JobComplete.frames"))return FLAT_MISSING;
 return FLAT_FOUND;
}
/* Accept only the exact old private launcher suffix, with a real bin
   directory and the local game marker. Never launch a stale private game. */
static int legacy_bin(const W *s){
 const W leaf[]=L"Carmelita-SFW";
 unsigned n=length(s),k=length(leaf);
 if(n<=k||(s[n-k-1]!='\\'&&s[n-k-1]!='/'))return 0;
 for(unsigned i=0;i<k;i++){
  unsigned c=s[n-k+i],b=leaf[i];
  if(c>='A'&&c<='Z')c+=32;
  if(b>='A'&&b<='Z')b+=32;
  if(c!=b)return 0;
 }
 return parent(flatChild,s)&&is_bin_path(flatChild)&&plain_folder(flatChild)
        &&ordinary_item(flatChild,L"\\Sly2-Release.exe");
}
/* Return both folders only when the result is unambiguous. The output arrays
   must be distinct, N characters each. Callers retain their integrity checks. */
static enum LayoutResult resolve_bin(const W *start,W *outRoot,W *outBin){
 outRoot[0]=outBin[0]=0;
 if(!start||!*start||!path(flatBase,start,L""))return FLAT_NONE;
 strip_trailing(flatBase);
 if(!plain_folder(flatBase))return FLAT_NONE;
 if(legacy_bin(flatBase)&&!path(flatBase,flatChild,L""))return FLAT_NONE;
 int direct=is_bin_path(flatBase);
 if(direct){
  if(!parent(flatChild,flatBase)||!path(flatBase,flatChild,L""))return FLAT_NONE;
 }
 enum LayoutResult r=inspect_root(flatBase);
 if(r==FLAT_NONE&&!direct){
  /* Look at immediate children only. Don't follow links, search parents,
     descend recursively, or silently choose among multiple installations. */
  if(!path(flatGlob,flatBase,L"\\*"))return FLAT_UNREADABLE;
  H scan=FindFirstFileW(flatGlob,&entry);
  if(scan==BAD)return GetLastError()==2?FLAT_NONE:FLAT_UNREADABLE;
  unsigned count=0;
  do{
   const W *s=entry.name;
   if(!(entry.flags&16u)||(entry.flags&0x400u)||!*s||
      (s[0]=='.'&&(!s[1]||(s[1]=='.'&&!s[2]))))continue;
   if(!path(flatChild,flatBase,L"\\")||!append(flatChild,N,s)){
    FindClose(scan);return FLAT_UNREADABLE;
   }
   enum LayoutResult found=inspect_root(flatChild);
   if(found==FLAT_NONE)continue;
   if(++count>1){FindClose(scan);return FLAT_CHOOSE;}
   if(!path(flatFirst,flatChild,L"")){FindClose(scan);return FLAT_UNREADABLE;}
  }while(FindNextFileW(scan,&entry));
  D error=GetLastError();
  FindClose(scan);
  if(error!=18)return FLAT_UNREADABLE;
  if(!count)return FLAT_NONE;
  if(!path(flatBase,flatFirst,L""))return FLAT_UNREADABLE;
  r=inspect_root(flatBase);
 }
 if(r==FLAT_FOUND){
  path(outRoot,flatBase,L"");
  path(outBin,flatBin,L"");
 }
 return r;
}
