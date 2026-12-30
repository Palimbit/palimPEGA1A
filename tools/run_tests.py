# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 rtzor (Palimbit). See LICENSE.
"""Run this component's standalone, ROM-free Verilator tests."""
import argparse,datetime,hashlib,json,os,shutil,subprocess,time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 cfg=json.loads((ROOT/'component.json').read_text());p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--suite',action='append',choices=list(cfg['tests']));p.add_argument('--all',action='store_true')
 p.add_argument('--negative',choices=list(cfg['negative_controls']));p.add_argument('--output',type=Path)
 p.add_argument('--verilator-root',type=Path);p.add_argument('--make',dest='make_program');p.add_argument('--jobs',type=int,default=2)
 a=p.parse_args();env=dict(os.environ)
 if os.name=='nt':
  bins=[str(q) for q in [Path('C:/msys64/ucrt64/bin'),Path('C:/msys64/usr/bin')] if q.is_dir()]
  env['PATH']=';'.join(bins+[env['PATH']])
 if a.verilator_root:
  vl=a.verilator_root.resolve();binary=next((q for q in [vl/'bin/verilator_bin.exe',vl/'bin/verilator_bin',vl/'bin/verilator'] if q.is_file()),None)
  if not binary:p.error('no Verilator executable in --verilator-root/bin')
  env['VERILATOR_ROOT']=(vl/'share/verilator' if (vl/'share/verilator/include').is_dir() else vl).as_posix()
 else:binary=shutil.which('verilator_bin',path=env['PATH']) or shutil.which('verilator',path=env['PATH'])
 if not binary:p.error('install Verilator or supply --verilator-root')
 make=a.make_program or shutil.which('mingw32-make' if os.name=='nt' else 'make',path=env['PATH'])
 if not make:p.error('GNU make is required')
 if a.all and a.suite:p.error('choose --all or --suite')
 if a.negative and (a.all or a.suite):p.error('negative control selects its own suite')
 suites=[cfg['negative_controls'][a.negative]['suite']] if a.negative else a.suite or list(cfg['tests'])
 out=(a.output or ROOT/'build'/datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d-%H%M%S')).resolve()
 if out.exists() or not out.is_relative_to((ROOT/'build').resolve()):p.error('new output inside component build/ required')
 out.mkdir(parents=True)
 version=subprocess.run([str(binary),'--version'],env=env,capture_output=True,text=True,check=True).stdout.strip()
 summary={'schema':'palimbit-component-tests-v1','component':cfg['name'],'verilator_version':version,'passed':True,'physical_hardware_validated':False,'firmware_used':False,'tests':[]}
 for suite in suites:
  t=cfg['tests'][suite];d=out/suite;d.mkdir();names=cfg['rtl']['all']+[t['cpp'],'component.json','ORIGIN.json','tools/run_tests.py']
  r={'suite':suite,'parameters':t['parameters'],'negative':a.negative,'source_sha256':{},'compiled_source_sha256':{},'steps':[],'passed':False}
  for n in names:
   q=Path(n)
   if q.is_absolute() or '..' in q.parts:raise ValueError('non-relative source path')
   src=ROOT/q;dst=d/'source'/q;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(src.read_bytes());r['source_sha256'][n]=sha(src)
  if a.negative:
   m=cfg['negative_controls'][a.negative];q=d/'source'/m['path'];s=q.read_text();assert s.count(m['old'])==1;q.write_text(s.replace(m['old'],m['new']),newline='\n')
  r['compiled_source_sha256']={n:sha(d/'source'/n) for n in names}
  top=t['top'];flags='-std=c++20 -DVL_TIME_CONTEXT'+(' -D_GLIBCXX_USE_CXX11_ABI=0' if os.name=='nt' else '')
  commands=[('verilate',[str(binary),'--cc','--exe','--assert','--timescale','1ns/1ps','-Wall','-Wno-fatal','--top-module',top,*['-G'+k+'='+str(v) for k,v in t['parameters'].items()],
    '--Mdir','obj_dir','-CFLAGS',flags,*[str(d/'source'/n) for n in cfg['rtl']['all']],str(d/'source'/t['cpp'])]),
   ('compile',[str(make),'-C','obj_dir','-f','V'+top+'.mk','-j'+str(a.jobs),'OPT_FAST=-O3','VM_PARALLEL_BUILDS=0'])]
  for stage,cmd in commands:
   start=time.monotonic();run=subprocess.run(cmd,cwd=d,env=env,capture_output=True,timeout=600);log=d/(stage+'.log');log.write_bytes(run.stdout+run.stderr)
   r['steps'].append({'name':stage,'exit':run.returncode,'seconds':time.monotonic()-start,'log_sha256':sha(log)})
   if run.returncode:break
  if len(r['steps'])==2 and all(s['exit']==0 for s in r['steps']):
   exe=d/'obj_dir'/('V'+top+('.exe' if os.name=='nt' else ''));run=subprocess.run([str(exe)],cwd=d,env=env,capture_output=True,timeout=600)
   (d/'observation.json').write_bytes(run.stdout);(d/'test.log').write_bytes(run.stderr)
   r.update(test_exit=run.returncode,executable_sha256=sha(exe),observation_sha256=sha(d/'observation.json'),test_log_sha256=sha(d/'test.log'))
   if a.negative:r['passed']=run.returncode!=0 and cfg['negative_controls'][a.negative]['expected'] in run.stderr.decode(errors='replace')
   else:
    try:r['observation']=json.loads(run.stdout);r['passed']=run.returncode==0 and r['observation']['passed']
    except (ValueError,KeyError):r['passed']=False
  (d/'result.json').write_text(json.dumps(r,indent=2)+'\n',encoding='utf-8');summary['tests'].append({'suite':suite,'parameters':t['parameters'],'negative':a.negative,'passed':r['passed'],'observation':r.get('observation'),'source_sha256':r['source_sha256'],'result_sha256':sha(d/'result.json')})
  summary['passed']&=r['passed'];print(json.dumps({'suite':suite,'negative':a.negative,'passed':r['passed']}),flush=True)
  if not r['passed']:break
 (out/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8');return int(not summary['passed'])
if __name__=='__main__':raise SystemExit(main())
