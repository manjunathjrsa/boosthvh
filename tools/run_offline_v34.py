"""Build/run a version-gated LAN fixture, without altering installed game files."""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import time
import shutil

ROOT = Path(__file__).resolve().parents[1]

def image(path):
    data=path.read_bytes(); pe=struct.unpack_from('<I',data,60)[0]
    return struct.unpack_from('<I',data,pe+8)[0],struct.unpack_from('<I',data,pe+80)[0]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game',type=Path,default=Path('C:/Program Files (x86)/Counter-Strike Source'))
    parser.add_argument('--timeout',type=int,default=90)
    parser.add_argument('--prepare-only',action='store_true')
    parser.add_argument('--video',choices=('none','textmode','window'),default='textmode',help='graphics start-up mode of the fixture game')
    args=parser.parse_args()
    out=ROOT/'build/offline-v34'; game=out/'cstrike';game.mkdir(parents=True,exist_ok=True)
    for dll,stamp,size in [('bin/engine.dll',0x4b1867fc,0x5ef000),('cstrike/bin/server.dll',0x4a959276,0x642000)]:
        if image(args.game/dll)!=(stamp,size):raise RuntimeError('unsupported binary: '+dll)
    vswhere=Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/Installer/vswhere.exe'
    vs=subprocess.check_output([str(vswhere),'-latest','-products','*','-property','installationPath'],text=True).strip()
    clang=Path(vs)/'VC/Tools/Llvm/bin/clang-cl.exe';plugin=out/'offline_v34.dll'
    command=[str(clang),'--target=i686-pc-windows-msvc','-fuse-ld=lld','/nologo','/std:c++latest','/LD','/O2','/EHsc','/MT','/W3',
             str(ROOT/'tools/offline_v34_plugin.cpp'),'/Fo'+str(out/'offline_v34.obj'),'/Fe'+str(plugin)]
    built=subprocess.run(command,capture_output=True,text=True)
    (out/'build.log').write_text(built.stdout+built.stderr,encoding='utf-8')
    if built.returncode:raise RuntimeError(built.stdout+built.stderr)
    addons=game/'addons';addons.mkdir(exist_ok=True);shutil.copy2(plugin,addons/plugin.name)
    # The engine resolves plugin_load names through the bin folder next to hl2.exe (a path or addons/ prefix is refused)
    for game_bin in (out/'bin',game/'bin'):game_bin.mkdir(exist_ok=True);shutil.copy2(plugin,game_bin/plugin.name)
    other_addons=out/'addons';other_addons.mkdir(exist_ok=True);shutil.copy2(plugin,other_addons/plugin.name)
    cfg=game/'cfg';cfg.mkdir(exist_ok=True)
    (cfg/'autoexec.cfg').write_text('// Isolated fixture: do not execute the installed custom autoexec.\n',encoding='ascii')
    (cfg/'offline_fixture.cfg').write_text('developer 2\nsv_lan 1\nmaxplayers 4\nplugin_load offline_v34\nmap de_dust2\n',encoding='ascii')
    # First search path owns writes; installed assets are mounted as search-only paths.
    paths=[str(game),str(args.game/'cstrike'),str(args.game/'hl2')]
    info='"GameInfo"\n{ game "v34 offline fixtures" type multiplayer_only FileSystem { SteamAppId 240 SearchPaths {\n'
    info+='\n'.join('Game "'+p.replace('\\','/')+'"' for p in paths)+'\n} } }\n'
    (game/'gameinfo.txt').write_text(info,encoding='ascii')
    report={'status':'prepared','plugin_sha256':hashlib.sha256(plugin.read_bytes()).hexdigest(),'authoritative_fixtures':0}
    if not args.prepare_only:
        log=game/'fixture.jsonl'
        # Preserve prior runs; never mistake an old successful fixture for this process.
        if log.exists():log.rename(game/('fixture-'+str(time.time_ns())+'.jsonl'))
        error_log=out/'launcher-error.txt'
        if error_log.exists():error_log.rename(out/('launcher-error-'+str(time.time_ns())+'.txt'))
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
        cmd=[str(args.game/'hl2.exe'),'-game',str(game),'-insecure','-novid','-nosound']+{'textmode':['-textmode','-noshaderapi'],'window':['-sw','-w','640','-h','480','-noborder'],'none':[]}[args.video]+[
             '-console','-condebug','-dev','-nojoy','-port','27965','+developer','2','+sv_lan','1','+maxplayers','4',
             '+exec','offline_fixture.cfg']
        child_env=os.environ.copy()
        child_env['__COMPAT_LAYER']='RunAsInvoker'
        child_env['V34_OFFLINE_GAME_DIR']=str(args.game)
        child_env['V34_OFFLINE_OUTPUT']=str(out)
        try:proc=subprocess.Popen(cmd,cwd=args.game,startupinfo=startup,env=child_env)
        except OSError as error:
            if getattr(error,'winerror',None)!=740:raise
            # LauncherMain derives the engine bin directory from its EXE, even
            # with -basedir. Cache unmodified support DLLs beside this wrapper.
            private_bin=out/'bin';private_bin.mkdir(exist_ok=True)
            for source in (args.game/'bin').glob('*.dll'):
                destination=private_bin/source.name
                if not destination.exists() or destination.stat().st_size!=source.stat().st_size:
                    shutil.copy2(source,destination)
            for source in args.game.glob('*.dll'):
                destination=out/source.name
                if not destination.exists():shutil.copy2(source,destination)
            native_copy=out/'hl2.exe';shutil.copy2(args.game/'hl2.exe',native_copy)
            cmd[0]=str(native_copy);cmd[1:1]=['-basedir',str(args.game)]
            proc=subprocess.Popen(cmd,cwd=args.game,startupinfo=startup,env=child_env)
            report['launcher']='unmodified game EXE in workspace; installed files unchanged'
        report['process_id']=proc.pid
        try:report['exit_code']=proc.wait(timeout=args.timeout)
        except subprocess.TimeoutExpired:
            proc.terminate();proc.wait(timeout=10);report['status']='timeout'
        rows=[]
        if log.exists():
            for line in log.read_text(encoding='utf-8').splitlines():
                try:rows.append(json.loads(line))
                except ValueError:pass
        fixtures=[r for r in rows if r.get('kind')=='server-ray-fixture']
        report['authoritative_fixtures']=len(fixtures)
        report['head_intersections']=sum(r['head_rays'] for r in fixtures)
        report['statuses']=[r['status'] for r in rows if r.get('kind')=='status']
        report['status']='complete' if len(fixtures)==32 and 'complete' in report['statuses'] else 'unavailable'
        if report['status']!='complete':report['reason']='No authoritative fixtures produced; native engine startup/exit must be checked in the isolated console log.'
        error_log=out/'launcher-error.txt'
        if error_log.exists():report['startup_error']=error_log.read_text(encoding='utf-8-sig',errors='replace').strip()
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))
    return 0 if report['status'] in ('prepared','complete') else 2

if __name__=='__main__':raise SystemExit(main())
