import subprocess,json,sys,pathlib
sys.stdout.reconfigure(encoding='utf-8')
out=pathlib.Path(__file__).parent/'validation';out.mkdir(exist_ok=True)
r=subprocess.run(['D:/lceda-pro/lceda-pro.exe']+sys.argv[1:],capture_output=True,timeout=60)
try:
 s=r.stdout.decode('utf-8-sig').strip()
except UnicodeDecodeError:
 s=r.stdout.decode('gb18030',errors='replace').strip()
print(s)
(out/(sys.argv[1]+'-latest.json')).write_text(s,encoding='utf-8')
if r.returncode: print(r.stderr.decode(errors='replace'));sys.exit(r.returncode)
try:
 d=json.loads(s)
 if d.get('ok') is False:sys.exit(1)
except json.JSONDecodeError:pass
