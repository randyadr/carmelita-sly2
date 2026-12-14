"""Linux host checks. Optional mod files are read as data only. Process creation is mocked."""
import subprocess as sp,hashlib,tempfile,re,sys
from pathlib import Path
here=Path(__file__).resolve().parent
src=here.parent/'launcher'
def run(*args):sp.run(args,check=True)
with tempfile.TemporaryDirectory() as work:
    w=Path(work)
    run('gcc','-std=c11','-Wall','-Wextra','-Werror','-fshort-wchar',here/'layout.c','-o',w/'layout')
    run(w/'layout')
    code=(src/'launch.c').read_text().replace('__declspec(dllimport)','').replace('unsigned long D; typedef long L;', 'unsigned int D; typedef int L;').replace('mainCRTStartup','launch_test').replace('void *memcpy(','void *launcher_copy(')
    assert 'CopyFileW(' not in code and 'SetEnvironmentVariableW(' not in code
    (w/'host.c').write_text(code)
    for f in ['bin_layout.h','integrity.h','imports.h','runtime.h','discover.h']:(w/f).write_bytes((src/f).read_bytes())
    ids=(src/'identity.h').read_text()
    assert 'Carmelita-Game.exe' in ids
    missing='\n'.join(line for line in ids.splitlines() if 'Carmelita-Game.exe' not in line)
    stub=hashlib.sha256(b'inert host fixture').hexdigest()
    stubtable=re.sub('[0-9a-f]{64}',stub,ids)
    # Use the Win64 calling convention for launcher code and mock API boundaries.
    mock=(here/'startup.cpp').read_text()
    a,b=mock.index('extern "C" {'),mock.index('int main(')
    (w/'startup.cpp').write_text(mock[:a]+re.sub(r'^(D|H|int|short|void) (\w+)\(',r'__attribute__((ms_abi)) \1 \2(',mock[a:b],flags=re.M)+mock[b:])
    run('g++','-std=c++17','-c',w/'startup.cpp','-o',w/'mock.o')
    extra=[]
    if len(sys.argv)==2:
        # Test the shipped mod bytes as data. Only DLLs are placeholders here.
        hybrid=re.sub(r'(\.dll",")[0-9a-f]{64}',lambda m:m[1]+stub,ids)
        extra.append((hybrid,['payload']))
    for identity,modes in [(missing,['noidentity']),(stubtable,'root bin legacy nested nestedinner outside cancel incomplete optional local saved overrides shift canceluser rootprofile fresh stale rootwithstock oldlayout binprofile stockprofile custom ambiguous othergame both upgrade renamed multisave badgame otherstock badhelper baddll link nodll missingdata launcherror exiterror'.split())]+extra:
        (w/'identity.h').write_text(identity)
        run('gcc','-std=c11','-fshort-wchar','-Os','-mabi=ms','-mno-red-zone','-ffreestanding','-fno-builtin','-c',w/'host.c','-o',w/'host.o')
        run('g++',w/'host.o',w/'mock.o','-o',w/'host','-lcrypto')
        for mode in modes:sp.run([w/'host',mode],check=True,cwd=sys.argv[1] if mode=='payload' else None)
