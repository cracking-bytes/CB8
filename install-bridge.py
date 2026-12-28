from pathlib import Path
import json, hashlib, base64, os
root = Path(__file__).resolve().parent
key = json.loads((root/'extension/manifest.json').read_text())['key']
digest = hashlib.sha256(base64.b64decode(key)).hexdigest()[:32]
ext = ''.join(chr(97+int(c,16)) for c in digest)
directory = Path(os.getenv('XDG_CONFIG_HOME',Path.home()/'.config'))/'BraveSoftware/Brave-Browser/NativeMessagingHosts'
directory.mkdir(parents=True,exist_ok=True)
host = directory/'local.byte.focus.json'
config = dict(name='local.byte.focus',description='CB8 focus timer',type='stdio',
              path=str(root/'byte'),allowed_origins=[f'chrome-extension://{ext}/'])
host.write_text(json.dumps(config,indent=2))
print(host, ext)
