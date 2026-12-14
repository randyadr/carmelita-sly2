"""Build against the exact standard Carmelita 0.153.2 runtime only."""
from pathlib import Path
import json,struct,sys,subprocess
from pe_patch import sha,fo,rel,checksum,check_preserved,info,symbols
app=Path('Source/police')
build=app/'build'
SITES={
 0x2fff214:(0x2ffef20,'hf_choice'),
 0x2fff139:(0x2ffef20,'hf_choice'),
 0x2fff1b0:(0x2ffef20,'hf_choice'),
 0x2fff1bc:(0x2ffef20,'hf_choice'),
 0x39d565:(0x175e0,'gang_start'),
 0x232dee:(0x222050,'gang_gait'),
 0x16f83:(0x16bd0,'gang_refresh'),
 0x16463:(0x332990,'gang_path_entry'),
 0x42d8de:(0x50e6b0,'shock_launch'),
 0x510c69:(0x3cabe0,'shock_tick'),
 0x42d72d:(0x429670,'wire_effect'),
 0x60bfcd:(0x3ca000,'perch_before'),
 0x5a6594:(0x429670,'wire_size'),
 0x55df07:(0x3cc740,'tango_material'),
 0x42879a:(0x428690,'canopy_visible'),
 0x429419:(0x428690,'canopy_visible'),
 0x5a4915:(0x428690,'canopy_visible'),
 0x5a6e76:(0x429530,'canopy_delta'),
 0x1579573:(0x3cb620,'canopy_material'),
 0x450cbf:(0x3f6920,'glide_update'),
 0x451e62:(0x424cf0,'travel_ground'),
 0x451e0e:(0x424cf0,'travel_ground'),
 0x451dfa:(0x1b54000,'travel_choice'),
 0x451dba:(0x424cf0,'travel_ground'),
 0x451da6:(0x1b54000,'travel_choice'),
 0x451c04:(0x424cf0,'travel_ground'),
 0x45175f:(0x424cf0,'travel_launch'),
 0x453fff:(0x424cf0,'travel_descent'),
 0x452969:(0x424cf0,'travel_touchdown'),
 0x44fc25:(0x404490,'travel_recovery'),
 0x424d6a:(0x418e80,'travel_audio'),
 0x44b051:(0x5a8500,'talk_place'),
 0x204a15:(0x44a870,'binoc_scene'),
 0x173056:(0x1659c0,'cv_voice_group'),
 0x67b63d:(0x2aa010,'hud_health'),
 0x67bb3c:(0x3cbc60,'hud_symbols'),
 0x6738cd:(0x3cbc60,'hud_symbols'),
 0x5dfa2f:(0x3cbc60,'hud_symbols'),
 0x2abcf1:(0x3c6f40,'hud_ammo'),
 0x18397b:(0x3ca6d0,'hud_cross'),
}
def rebuild(source):
 assert sha(source)=='c907fcb2764800d7c774d4be3eb0b8b6083fc72a5d0368c7b4c1bb6302bc3496'
 data=bytearray(source)
 changes=[]
 def replace(off,old,new):
  assert len(old)==len(new) and source[off:off+len(old)]==old,hex(off)
  changes.append((off,off+len(new)))
  data[off:off+len(new)]=new
 from chin import guide,previous
 replace(fo(source,0x381a780),previous,guide())
 from cell import apply_cell
 apply_cell(source,replace)
 from tango import apply_glove
 apply_glove(source,replace)
 old=symbols('baseline_symbols.txt')
 syms=symbols(build/'symbols.txt')
 start=fo(source,0x4b02000)
 end=fo(source,0x565c000)
 module=(build/'officers.bin').read_bytes()
 assert sha(source[start:start+11899717])=='a0a3d4d21a2868f2bfecb59f431e5cded960d69965da935a99f25320c0b6038e'
 assert not any(source[start+11899717:end])
 assert len(module)<=end-start and module.count(b'0.155.5')==3
 replace(start,source[start:end],module.ljust(end-start,b'\0'))
 targets={}
 def route(pc,original,name):
  off=fo(source,pc)
  op=source[off]
  assert op in (0xe8,0xe9)
  replace(off,rel(pc,original,op),rel(pc,syms[name],op))
  targets[pc]=name
 for site,name in json.load(open('calls.json')).items():route(int(site,16),old[name],name)
 assert len(targets)==113
 for pc,(target,name) in SITES.items():route(pc,target,name)
 pc=0x413680
 def lea(table):return bytes.fromhex('4c8d3d')+struct.pack('<i',table['hf_preferred']-pc-7)
 replace(fo(data,pc),lea(old),lea(syms))
 for label in (b'PC Extras: Carmelita v',b'Sly 2 - Carmelita v'):
  replace(source.index(label+b'0.153.2')+len(label),b'0.153.2',b'0.155.5')
 replace(fo(source,0x95f915),b'Voice / sound\0',b'Voice / Sound\0')
 # Enable the port's native debug controls for the mod process only.
 # ApplyPcDebugMode sets the input bit and prints its normal start message.
 # Leave the stock game and both profiles' Debug Mode.ini files alone.
 def edit(pc,prior,new):
  replace(fo(data,pc),bytes.fromhex(prior),new)
 # Gun-only mode used to skip FPcCarmRopeShot unless using combined
 # controls. Ask the native rope predicate for either loadout. It checks
 # the actual character, equipment, interaction kind and attack state.
 edit(0x410d38,'4584e4755f',rel(0x410d38,0x410d9c,0xe9))
 # In the non-gadget path the earlier check already rejects cane-only
 # mode. Let state 7 reach the existing kind test for gun-only too.
 edit(0x3c91c6,'833d0f800e01020f85e3feffff',bytes.fromhex('83bf10140000070f85e3feffff'))
 # After casting to SLY, pass that actor to the final shoulder-camera check.
 # Keep the original null branch and function epilogue intact.
 edit(0x3c92c0,'83b810140000070f95c0',
      bytes.fromhex('4889c1')+rel(0x3c92c3,syms['perch_shoulder'],0xe8)+b'\x90\x90')
 edit(0x44e804,'f3450f59d8',rel(0x44e804,syms['travel_step'],0xe8))
 for pc in [0x44fbec,0x450642]:
  assert data[fo(data,pc):fo(data,pc)+5]==rel(pc,0x3e2460,0xe8)
 edit(0x4aa024,'e817da3400',b'\xb8\x01\x00\x00\x00')
 # Drop each entire row (constructor, append and cleanup) and both legacy
 # fields from the settings load / snapshot. Never create blank controls.
 for pc,dest,check in [
  (0x17df8a,0x17e036,'e8a1f12400'),(0x17ebf8,0x17eca4,'e853e42400'),
  (0x4203e8,0x420416,'488d151ca4'),(0x420744,0x420772,'488d1525a3'),
  (0x4135f8,0x413636,'488d150c72'),(0x414154,0x414194,'488d151569')]:
  edit(pc,check,rel(pc,dest,0xe9))
 # Remove the unused text, including preference keys from older saves.
 for pc,label in [(0x95f9aa,b'Replace Sly on Binocucom'),(0x9606d7,b'Mirror gun arm pose'),
                  (0xa9a80b,b'binocucom_replacement'),(0xa9aa70,b'mirror_gun_arm')]:
  replace(fo(data,pc),label+b'\0',bytes(len(label)+1))
 # With the menu rows gone, no longer classify these labels in GroupCarmMenu.
 for pc,dest in [(0x17301e,0x173035),(0x1731bc,0x1731d3)]:
  replace(fo(data,pc),source[fo(data,pc):fo(data,pc)+7],rel(pc,dest,0xe9)+b'\x90\x90')
 replace(fo(data,0x95fab3),b'Mirror gun\0',bytes(11))
 # The mesh selector originally read only the transient outfit slot.
 edit(0x4937c2,'8b05ecb44a00488d15a1b44a0083f8020f4705e3da010148988b0482',
      rel(0x4937c2,syms['hf_mesh'],0xe8)+b'\x90'*23)
 targets[0x4937c2]='hf_mesh'
 # Retire setters. Keep normal pistol angles and transitions, and permanently
 # select the original non-mirrored route for both idle and puppet steps.
 # The normal settings loader can still override the startup preference.
 edit(0x93ec7e,'01',b'\0')
 edit(0x93ec93,'01',b'\0')
 edit(0x3cd050,'0fb6053c1c5700',b'\x31\xc0\xc3'+b'\x90'*4)
 edit(0x3cd060,'53',b'\xc3')
 edit(0x411514,'803d78d7520000750e',b'\x90'*9)
 edit(0x411642,'803d4ad6520000',b'\x90'*7)
 edit(0x411650,'0f84fa0b0000',rel(0x411650,0x412250,0xe9)+b'\x90')
 edit(0x44eb48,'803d44014f00000f85331a0000',b'\x90'*13)
 # The wrapper checks current ownership once per scene. The native scene
 # still validates its puppet, outfit, skeleton and target list.
 edit(0x3cd130,'0fb60529410e01',rel(0x3cd130,syms['binoc_owner'],0xe9)+b'\x90\x90')
 edit(0x3cd140,'880d1a410e01',b'\xc3'+b'\x90'*5)
 edit(0x44a8b7,'803da269060100',b'\x90'*7)
 edit(0x44a8c7,'7415',b'\x90'*2)
 checksum(data);off=info(source)[1]+64;changes.append((off,off+4))
 # Exclude only the existing jetpack duration call, which is rebound by name.
 assert targets[0x2d011a]=='pj_duration_stub'
 for a,b in [(0x2cfbb0,0x2d011a),(0x2d011f,0x2d051a)]:
  assert data[fo(data,a):fo(data,b)]==source[fo(data,a):fo(data,b)]
 check_preserved(source,data,changes)
 assert data[end:]==source[end:] and len(source)==len(data)
 for pc,name in targets.items():
  assert pc+5+struct.unpack_from('<i',data,fo(data,pc)+1)[0]==syms[name]
 assert not b'0.153.2' in data and data.count(b'0.155.5')==5
 print('Runtime verified:',len(targets),'call/jump sites, module',len(module),'bytes,',end-start-len(module),'bytes free')
 print('Runtime SHA256',sha(data))
 return data
if __name__=='__main__':
 if '--compiled' not in sys.argv: subprocess.run(['sh',app/'build.sh'],check=True)
 out=Path('build');out.mkdir(exist_ok=True)
 (out/'Carmelita-Game.exe').write_bytes(rebuild(Path(sys.argv[1]).read_bytes()))
