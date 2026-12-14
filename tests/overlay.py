"""Apply the exact shipping archive over each supplied previous mod in isolation."""
import sys,hashlib,tempfile,zipfile,pefile
from pathlib import Path

def digest(p):return hashlib.file_digest(p.open('rb'),'sha256').digest()
def fixtures(exe):
 pe=pefile.PE(data=exe)
 return {(a.id,b.id,c.id):pe.get_data(c.data.struct.OffsetToData,c.data.struct.Size)
         for a in pe.DIRECTORY_ENTRY_RESOURCE.entries for b in a.directory.entries for c in b.directory.entries if a.id in (3,14)}

launcher=Path('build/Carmelita.exe').read_bytes()
game=Path('build/Carmelita-Game.exe')
pe=pefile.PE(data=launcher)
assert pe.verify_checksum() and pe.FILE_HEADER.Machine==0x8664
fields=pe.FileInfo[0][0].StringTable[0].entries
assert fields[b'ProductVersion']==fields[b'FileVersion']==b'0.155.5'
assert len(fixtures(launcher))==9
assert 'This build expects the original SafeHouse'.encode('utf-16le') not in launcher
aliases=['Carmelita.exe','bin/Carmelita.exe','bin/Carmelita-SFW/Carmelita.exe']
with zipfile.ZipFile(next(Path('.').glob('Carmelita_Sly2_0.155.5_GameBanana*.zip'))) as new:
 for version in [None,*sys.argv[1:]]:
  with tempfile.TemporaryDirectory() as folder:
   root=Path(folder)/'PC Ports'/'SafeHouse-Launcher-Windows-x86_64-Portable'
   (root/'bin').mkdir(parents=True)
   if version:
    with zipfile.ZipFile(version) as prior:
     legacy='bin/Carmelita-SFW/Carmelita.exe' in prior.namelist()
     assert 'Carmelita.exe' in prior.namelist()
     prior.extractall(root if legacy else root/'bin')
     if '0.153.3_FULL' in str(version):
      msg='This build expects the original SafeHouse 0.4.165 files and Carmelita 0.153.3.'
      assert msg.encode('utf-16le') in (root/'bin/Carmelita.exe').read_bytes()
      print('Confirmed prior 0.153.3 message before overwrite')
     if '0.153.6_GameBanana' in str(version):
      assert fixtures(prior.read('Carmelita.exe'))==fixtures(launcher)
      prev=pefile.PE(data=prior.read('bin/Carmelita-Game.exe'),fast_load=True)
      updated=pefile.PE(data=game.read_bytes(),fast_load=True)
      def canopy(image):
       return {s.Name.rstrip(b'\0'):s.get_data() for s in image.sections if s.Name.rstrip(b'\0') in (b'.canopy',b'.canpdat')}
      custom=canopy(prev)
      after=canopy(updated)
      assert len(custom)==2 and custom.keys()==after.keys()
      assert custom[b'.canpdat']==after[b'.canpdat']
      # One material query is redirected to include the fold window.
      a=custom[b'.canopy'];b=after[b'.canopy']
      assert a[:0x574]==b[:0x574] and a[0x578:]==b[0x578:] and a[0x573]==0xe8
      assert a[0x574:0x578]!=b[0x574:0x578]
      for rva,size in [(0x55e03e,6),(0x55e2d6,5),(0x4616c9,6),(0x3cb620,0x70)]:
       assert len(prev.get_data(rva,size))==size and prev.get_data(rva,size)==updated.get_data(rva,size)
      # The existing jetpack duration call at 2d011a is rebound by name.
      for a,b in [(0x2cfbb0,0x2d011a),(0x2d011f,0x2d051a)]:
       assert prev.get_data(a,b-a)==updated.get_data(a,b-a)
      print('PASS pre-0.153.7 paraglider input, transitions, ownership and release restored')
      print('PASS launcher icons, canopy art and stock flight paths match 0.153.6 except fold query. Original section',hashlib.sha256(custom[b'.canopy']).hexdigest())
     if '0.153.7_GameBanana' in str(version):
      prev=pefile.PE(data=prior.read('bin/Carmelita-Game.exe'),fast_load=True)
      updated=pefile.PE(data=game.read_bytes(),fast_load=True)
      for a,b in [(0x1b54000,0x1b58c03),(0x3bc930,0x3bcb00)]:
       assert prev.get_data(a,b-a)==updated.get_data(a,b-a)
      print('PASS Sly 3 animation loader, original clip lookup, idle, walk and run assets unchanged')
   for name in ['bin/SDL2.dll','bin/Sly2-Release.exe','data/installations/sly2/extraction_manifest.json','Carmelita-Profile/Saves/slot1','Carmelita-Profile/Carmelita_Movement.ini','bin/Carmelita-Launch.ini','bin/Carmelita_Mod.ini']:
    p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b'host test '+name.encode())
   keep={p:digest(p) for p in root.rglob('*') if p.is_file() and p.relative_to(root).as_posix() not in new.namelist()}
   new.extractall(root)
   assert all(digest(p)==value for p,value in keep.items())
   assert all((root/name).read_bytes()==launcher for name in aliases)
   assert digest(root/'bin/Carmelita-Game.exe')==digest(game)
   assert all(digest(root/'bin'/n)==digest(Path('build/bin')/n) for n in ['Carmelita-SFW.edition','Carmelita_JobComplete.frames','Sly2-Official-Carmelita.exe'])
   print('PASS',Path(version).name if version else 'clean install','all launcher paths, payload and preserved files')
