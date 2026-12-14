/* Inspect alternate builds as plain read-only files. Export checks establish
   minimum compatibility, not provenance. Do not run library initialization. */
IMP int GetFileSizeEx(H,long long*);
IMP H CreateFileMappingW(H,Security*,D,D,D,const W*);
IMP H MapViewOfFile(H,D,D,D,U);
IMP int UnmapViewOfFile(const void*);
typedef struct {const W *name;const char *const *names;D count,required;} Dependency;
#include "imports.h"
typedef struct {const Byte *start,*sections;D size,count;} Image;
static D read16(const Byte *p){return (D)p[0]|((D)p[1]<<8);}
static D read32(const Byte *p){return read16(p)|(read16(p+2)<<16);}
static const Byte *raw_at(const Image *im,D rva,D bytes,D *left){
 for(D i=0;i<im->count;i++){
  const Byte *s=im->sections+40*i;
  D addr=read32(s+12),raw=read32(s+16),pos=read32(s+20);
  if(rva<addr||rva-addr>=raw)continue;
  D offset=rva-addr;
  if(pos>im->size||raw>im->size-pos||bytes>raw-offset)return 0;
  if(left)*left=raw-offset;
  return im->start+pos+offset;
 }
 return 0;
}
static const W *inspect(const Byte *p,D size,const Dependency *dep,const char **absent){
 const W *bad=L"invalid or incomplete DLL";
 if(size<64||read16(p)!=0x5a4d)return bad;
 D head=read32(p+60);
 if(head<64||head>size-24||read32(p+head)!=0x4550)return bad;
 const Byte *coff=p+head+4,*opt=coff+20;
 D count=read16(coff+2),oh=read16(coff+16);
 if(!(read16(coff+18)&0x2000)||!count||count>96||oh<120||oh+40*count>size-head-24)return bad;
 if(read16(coff)!=0x8664||read16(opt)!=0x20b)return L"requires x64";
 if(!read32(opt+108)||!read32(opt+112)||read32(opt+116)<40)return bad;
 Image im={p,opt+oh,size,count};
 const Byte *exports=raw_at(&im,read32(opt+112),40,0);
 if(!exports)return bad;
 D nf=read32(exports+20),nn=read32(exports+24);
 if(!nf||!nn||nf>131072||nn>131072)return bad;
 const Byte *func=raw_at(&im,read32(exports+28),4*nf,0);
 const Byte *names=raw_at(&im,read32(exports+32),4*nn,0);
 const Byte *ords=raw_at(&im,read32(exports+36),2*nn,0);
 if(!func||!names||!ords)return bad;
 /* PE name pointers and the generated import lists are sorted bytewise. */
 D j=0;
 for(D i=0;i<dep->count;i++){
  const char *want=dep->names[i];
  int found=0;
  while(j<nn){
   D remain=0;
   const Byte *str=raw_at(&im,read32(names+j*4),1,&remain);
   if(!str)return bad;
   D k=0;
   while(k<remain&&want[k]&&str[k]==(Byte)want[k])++k;
   if(k==remain)return bad;
   if(str[k]>(Byte)want[k])break;
   D ordinal=read16(ords+j*2);
   ++j;
   if(str[k]<(Byte)want[k])continue;
   if(ordinal>=nf)return bad;
   D target=read32(func+4*ordinal);
   if(!target||target>=read32(opt+56))return bad;
   found=1;break;
  }
  if(!found){*absent=want;return L"missing export ";}
 }
 return 0;
}
static const W *check_library(const Dependency *dep,const char **absent){
 if(!path(tmp,bin,L"\\")||!append(tmp,N,dep->name))return L"path too long";
 D attr=GetFileAttributesW(tmp);
 if(attr==0xffffffffu){
  if(GetLastError()==2)return dep->required?L"missing":0;
  return L"cannot inspect file";
 }
 if(attr&(0x400u|16u))return L"expected a regular file";
 H h=CreateFileW(tmp,0x80000000u,1,0,3,0x80,0);
 if(h==BAD)return L"cannot open for reading";
 const W *error=0;
 int status=compare_digest(h,expected_sha(dep->name));
 if(status<0)error=L"cannot read or calculate checksum";
 else if(status==0){
  long long bytes=0;
  if(!GetFileSizeEx(h,&bytes))error=L"cannot read file size";
  else if(bytes<64||bytes>536870912)error=L"unexpected file size";
  else{
   H m=CreateFileMappingW(h,0,2,0,0,0);
   const Byte *p=m?MapViewOfFile(m,4,0,0,0):0;
   error=p?inspect(p,(D)bytes,dep,absent):L"cannot read file contents";
   if(p)UnmapViewOfFile(p);
   if(m)CloseHandle(m);
  }
 }
 if(!error&&pin_count>=16)error=L"file handle limit reached";
 if(error)CloseHandle(h);
 else pinned[pin_count++]=h;
 return error;
}
static void pin_dependencies(void){
 notice[0]=0;
 for(D i=0;i<sizeof(dependencies)/sizeof(dependencies[0]);i++){
  const char *missing=0;
  const W *problem=check_library(&dependencies[i],&missing);
  if(!problem)continue;
  if(!notice[0])append(notice,1600,L"SafeHouse dependency check failed\n");
  append(notice,1600,L"\n");
  append(notice,1600,dependencies[i].name);
  append(notice,1600,L" - ");
  append(notice,1600,problem);
  if(missing){
   D k=0;
   for(;k<60&&missing[k];k++)ch(notice,1600,(W)missing[k]);
   if(missing[k])append(notice,1600,L"...");
  }
 }
 if(notice[0]){
  append(notice,1600,L"\n\nRepair the SafeHouse x64 installation using the original package. Keep the runtime files together in bin.");
  fail(notice);
 }
}
