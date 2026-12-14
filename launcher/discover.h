/* All searches are relative to this installation or the SafeHouse user
   data directory. No drive-wide search, no guessing by manifest alone. */
static W probe[N],candidate[N],scanMask[N],scanDir[N],userBase[N],userPath[N];
static W dataHome[N],stockHome[N],profileHome[N],markedHome[N];
static int same_path(const W *a,const W *b){
 for(;*a&&*b;++a,++b){
   unsigned x=*a,y=*b;
   if(x>='A'&&x<='Z')x+=32;
   if(y>='A'&&y<='Z')y+=32;
   if(x!=y)return 0;
 }
 return *a==*b;
}
static int is_sly2(const W *p){
 if((p[0]|32)!='s'||(p[1]|32)!='l'||(p[2]|32)!='y')return 0;
 p+=3;
 while(*p==' '||*p=='_'||*p=='-')p++;
 if(*p++!='2')return 0;
 if(same_path(p,L"-languages")||same_path(p,L"-language")||
    same_path(p,L"-textures")||same_path(p,L"-texture-pack"))return 0;
 return !*p||*p==' '||*p=='-'||*p=='_'||*p=='.';
}
static int try_title(const W *where,const W *leaf,const W *home){
 if(!path(probe,where,leaf)||!plain_folder(probe)||
    !ordinary_item(probe,L"\\extraction_manifest.json"))return 0;
 return path(data,probe,L"")&&path(dataHome,home,L"");
}
/* Scan one level in known containers when the canonical path is absent.
   Only Sly 2 names qualify. More than one custom extraction needs a choice. */
static int scan_titles(const W *where,const W *home){
 if(!plain_folder(where)||!path(scanMask,where,L"\\*"))return 0;
 H h=FindFirstFileW(scanMask,&entry);if(h==BAD)return 0;
 int found=0;
 do{
  if(!(entry.flags&16u)||(entry.flags&0x400u)||!is_sly2(entry.name))continue;
  if(!path(probe,where,L"\\")||!append(probe,N,entry.name)||
     !ordinary_item(probe,L"\\extraction_manifest.json"))continue;
  if(found){found=-1;break;}
  if(path(candidate,probe,L""))found=1;
 }while(FindNextFileW(h,&entry));
 if(found==1&&GetLastError()!=18)found=-1;
 FindClose(h);
 if(found==1){path(data,candidate,L"");path(dataHome,home,L"");}
 return found;
}
static int discover_data(void){
 if(try_title(base,L"\\installations\\sly2",base)||
    try_title(root,L"\\installations\\sly2",root)||
    try_title(base,L"\\sly2",base)||try_title(root,L"\\sly2",root))return 1;
 int hit=0;
 if(path(scanDir,base,L"\\installations"))hit=scan_titles(scanDir,base);
 if(!hit&&path(scanDir,root,L"\\installations"))hit=scan_titles(scanDir,root);
 if(!hit)hit=scan_titles(base,base);
 if(!hit)hit=scan_titles(root,root);
 if(!hit&&local[0]){
   if(try_title(local,L"\\installations\\sly2",local))return 1;
   if(path(scanDir,local,L"\\installations"))hit=scan_titles(scanDir,local);
 }
 return hit==1;
}
static void consider_user(const W *home,const W *leaf,int stock){
 if(!home[0]||!path(userPath,home,leaf)||!plain_folder(userPath))return;
 if(stock&&!stockHome[0])path(stockHome,userPath,L"");
 if(!profileHome[0]&&path(probe,userPath,L"\\Carmelita-Profile")&&plain_folder(probe))
   path(profileHome,userPath,L"");
 if(!markedHome[0]&&path(probe,userPath,L"\\Saves")&&plain_folder(probe))
   path(markedHome,userPath,L"");
}
static void stock_users(const W *home){
 consider_user(home,L"\\user\\sly2",1);
 consider_user(home,L"\\users\\sly2",1);
}
/* Support a renamed Sly 2 saves directory, but only below user/users
   and only when Saves or Carmelita-Profile confirms its purpose. */
static int renamed_users(const W *home,const W *leaf){
 if(!home[0]||!path(scanDir,home,leaf)||!plain_folder(scanDir)||
    !path(scanMask,scanDir,L"\\*"))return 0;
 H h=FindFirstFileW(scanMask,&entry);if(h==BAD)return 0;
 int found=0;
 do{
  if(!(entry.flags&16u)||(entry.flags&0x400u)||!is_sly2(entry.name))continue;
  if(!path(userPath,scanDir,L"\\")||!append(userPath,N,entry.name))continue;
  if(!(path(probe,userPath,L"\\Carmelita-Profile")&&plain_folder(probe))&&
     !(path(probe,userPath,L"\\Saves")&&plain_folder(probe)))continue;
  if(found){found=-1;break;}
  if(path(candidate,userPath,L""))found=1;
 }while(FindNextFileW(h,&entry));
 if(found==1&&GetLastError()!=18)found=-1;
 FindClose(h);
 if(found==1)path(markedHome,candidate,L"");
 return found;
}
static int custom_users(const W *home){
 int found=renamed_users(home,L"\\user");
 return found?found:renamed_users(home,L"\\users");
}
static void discover_user(void){
 /* Locate the profile beside the selected extraction first, including
    a non-portable install saved in the INI from an earlier session. */
 if(!dataHome[0]&&parent(tmp,data)&&parent(userBase,tmp)){
   if(same_path(userBase,base)||same_path(userBase,root)||
      (local[0]&&same_path(userBase,local)))path(dataHome,userBase,L"");
 }
 int installed=local[0]&&same_path(dataHome,local);
 if(installed)stock_users(local);
 stock_users(base);stock_users(root);
 consider_user(root,L"",0);
 consider_user(bin,L"",0);
 consider_user(base,L"",0);
 if(!profileHome[0]&&!markedHome[0]&&!stockHome[0]){
   int hit=installed?custom_users(local):0;
   if(!hit)hit=custom_users(base);
   if(!hit)hit=custom_users(root);
   if(!hit&&!installed&&local[0]){
     stock_users(local);
     if(!stockHome[0])hit=custom_users(local);
   }
   if(hit<0){
     if(!choose(user,L"Multiple Sly 2 profiles found. Select your usual Sly 2 user folder."))ExitProcess(0);
     return;
   }
 }
 /* The adapter creates Carmelita-Profile under the selected directory.
    An existing profile wins over an empty user folder. The final fallback
    is exactly the SafeHouse root shown by the old Select Folder dialog. */
 const W *choice=profileHome[0]?profileHome:markedHome[0]?markedHome:stockHome[0]?stockHome:root;
 if(!path(user,choice,L""))fail(L"Save path too long.");
}
/* Read a prior private install's explicit choices only if this launcher
   has none. Never write the old INI or copy a save. */
static void previous(const W *key,W *result){
 if(result[0]||!path(probe,bin,L"\\Carmelita-SFW")||!plain_folder(probe)||
    !ordinary_item(probe,L"\\Carmelita-Launch.ini"))return;
 if(GetPrivateProfileStringW(L"Paths",key,L"",result,N,flatPath)>=N-1)result[0]=0;
 strip_trailing(result);
}
static void discover_paths(int reset){
 get(L"Data",data);if(!reset)previous(L"Data",data);
 if(envpath(L"CARMELITA_LAUNCH_DATA",override)){
   if(!extracted(override)||!path(data,override,L""))fail(L"The specified extracted data folder is invalid.");
 }else if(reset||(!extracted(data)&&!discover_data())){
   if(!choose(data,L"Choose your extracted Sly 2 folder containing extraction_manifest.json."))ExitProcess(0);
   if(!extracted(data))fail(L"The selected folder does not contain extraction_manifest.json.");
 }
 get(L"User",user);if(!reset)previous(L"User",user);
 if(envpath(L"CARMELITA_LAUNCH_USER",override)){
   if(!dir(override)||!path(user,override,L""))fail(L"The specified save folder is unavailable.");
 }else if(reset){
   if(!choose(user,L"Choose your Sly 2 user folder or Carmelita-Profile."))ExitProcess(0);
 }else if(!dir(user))discover_user();
 if(!dir(user))fail(L"The selected save folder is unavailable.");
}
