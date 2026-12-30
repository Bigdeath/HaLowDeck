from pathlib import Path as _TestPath
import os as _test_os
_TEST_BIN=_TestPath(_test_os.environ.get("JW_TEST_BIN_DIR","/tmp"))
import pathlib,tempfile,subprocess
with tempfile.TemporaryDirectory() as d:
 p=pathlib.Path(d)
 def run(*a,ok=True):
  r=subprocess.run([str(_TEST_BIN/'jw-ota-state'),d,*a],capture_output=True,text=True);assert (r.returncode==0)==ok,(a,r.returncode,r.stdout)
  return r.stdout.strip()
 run('init');assert run('begin')=='active 0 1';assert run('inactive')=='1 1'
 run('prepare','1','2');assert run('begin')=='trial 1 2'
 # Power failure before commit: next boot must use baseline.
 assert run('begin')=='active 0 1';run('prepare','1','2',ok=False)
 run('prepare','1','3');assert run('begin')=='trial 1 3';run('commit','2','3',ok=False);run('commit','1','3');assert run('begin')=='active 1 3'
 assert run('inactive')=='2 3'
 run('prepare','2','4');assert run('begin')=='trial 2 4';run('commit','2','4');assert run('begin')=='active 2 4'
 run('rollback');assert run('begin')=='active 1 3';run('prepare','2','4',ok=False)
 run('prepare','2','5');assert run('begin')=='trial 2 5';run('fail','2','5');assert run('begin')=='active 1 3'
 # Incomplete temp after power loss; valid original state remains.
 (p/'ota-state.new').write_text('partial');(p/'ota-state.new').chmod(0o600);run('prepare','2','6');assert run('begin')=='trial 2 6'
 print('PASS: OTA trial rollback, commit, A/B rollback, version floor, interrupted state write.')
