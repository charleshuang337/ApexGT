"""Render a short preview from the same masters as the offline in-game menu and stereo."""
from pathlib import Path
import hashlib, subprocess, json
import numpy as np
from scipy.io import wavfile

root=Path(__file__).resolve().parents[2]
library=root/'Intermediate'/'AudioLab'
songs=json.loads((library/'program.json').read_text(encoding='utf8'))
report=json.loads((root/'Checks'/'music-masters.json').read_text(encoding='utf8'))
assert len(songs)==len(report)==11
sr=48000
output=np.zeros((sr*8*len(songs),2),dtype='f')
listing=['APEX GT   /   原创音乐试听','每首节选 8 秒。前三首用于菜单，后八首用于车载电台。','']
for i,track in enumerate(songs):
    bpm=track['bpm']
    name=track['key']
    assert report[i]['sha']==track['sha256']
    hz,x=wavfile.read(library/(name+'.wav'))
    assert hz==sr
    start=round((14 if name=='lastlight' else 12)*240*sr/bpm)
    line=x[start:start+8*sr].astype('f')
    for j in (-1,1):
        y=line[::j]
        m=round(sr*(.286 if j>0 else .565))
        y[:m]*=np.linspace(0,1,m)[:,None]**.89
    output[sr*8*i:sr*8*(i+1)]=line
    tm=8*i
    listing.append(f"{tm//60:02}:{tm%60:02}   {track['station']}  /  {track['name']}   ·   {bpm} BPM")
wav=library/'sampler.wav'
wavfile.write(wav,sr,np.round(output).astype('int16'))
out=root/'Previews'/'ApexGT-Radio-Preview.mp3'
subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(wav),'-c:a','libmp3lame','-b:a','256k','-metadata','artist=Apex GT','-metadata','title=赛道极速 · 原创音乐试听',str(out)],check=True)
subprocess.run(['ffmpeg','-loglevel','error','-xerror','-i',str(out),'-f','null','-'],check=True)
info=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(out)]))['streams'][0]
assert abs(float(info['duration'])-88)<.05 and info['channels']==2
out.with_suffix('.txt').write_text('\n'.join(listing)+'\n',encoding='utf8')
print('\n'.join(listing),hashlib.sha256(out.read_bytes()).hexdigest())
