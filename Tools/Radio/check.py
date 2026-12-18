"""Check the original masters and the exact offline, stereo Vorbis programs."""
from pathlib import Path
import hashlib, sys, json, subprocess
import numpy as np
from scipy.io import wavfile

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Intermediate' / 'AudioLab'
def rms(x): return float(np.sqrt(np.mean(x*x)))
def db(x): return round(float(20*np.log10(max(1e-10,x))),2)

def check(item):
    name=item['key']
    master=OUT/(name+'.wav')
    clip=OUT/(name+'.bin')
    hz, l=wavfile.read(master)
    assert hz==48000 and l.shape[1]==2 and len(l)==item['samples']
    assert len(l)>hz*68 and len(l)<hz*185
    z=subprocess.check_output(['ffmpeg','-v','error','-i',str(clip),'-f','f32le','-acodec','pcm_f32le','-'])
    x=np.frombuffer(z,np.float32).reshape(-1,2)
    assert abs(len(l)-len(x))<480
    n=min(len(l),len(x))
    sound=x[:n]
    assert np.isfinite(sound).all() and np.max(abs(sound))<.996
    assert db(rms(sound))>-21 and db(rms(sound))<-11
    assert db(rms(sound[:,0]-sound[:,1]))>-39
    assert db(rms(sound[:240]))<-46 and db(rms(sound[-240:]))<-45
    cntr=round(.5*hz)
    bars=np.array([db(rms(sound[k:k+cntr])) for k in range(hz,n-hz,cntr)])
    assert np.min(bars)>-48 and np.ptp(bars)>3.2
    err=db(rms(sound-l[:n].astype(np.float32)/32768))
    assert err<-30, (name,err)
    peaks=[]
    for i in np.linspace(hz*4,n-hz*5,46,dtype=int):
        p=sound[i:i+16384].mean(axis=1)
        s=abs(np.fft.rfft(p*np.hanning(len(p))))**2
        band=np.split(s,[28,125,375,1420,3600])
        peaks.append([chunk.sum() for chunk in band])
    energy=np.mean(peaks,axis=0)
    parts=energy/sum(energy)
    assert .003<parts[3]<.47 and parts[4]>.00025 and parts[0]<.85
    digest=hashlib.sha256(clip.read_bytes()).hexdigest()
    assert digest==item['sha256']
    return dict(key=name,duration=round(n/hz,3),rms_db=db(rms(sound)),peak_db=db(np.max(abs(sound))),
                stereo_db=db(rms(sound[:,0]-sound[:,1])),range_db=round(float(np.ptp(bars)),2),
                bands=[round(float(f),5) for f in parts],residual_db=err,sha=digest)

if __name__=='__main__':
    names=sys.argv[1:]
    if names:
        data=[json.loads((OUT/(k+'.json')).read_text(encoding='utf8')) for k in names]
    else:
        data=json.loads((OUT/'program.json').read_text(encoding='utf8'))
        assert len(data)>=11 and len({r['sha256'] for r in data})==len(data)
        assert sum(r['menu'] for r in data)>=3 and sum(not r['menu'] for r in data)>=8
        assert len({r['bpm'] for r in data})>=7
        assert len({r['station'] for r in data if not r['menu']})>=4
    rows=[]
    for item in data:
        rows.append(check(item))
        print(json.dumps(rows[-1],ensure_ascii=False),flush=True)
    if not names:
        (ROOT/'Checks'/'music-masters.json').write_text(json.dumps(rows,indent=2),encoding='utf8')
        print('Verified seconds',sum(r['duration'] for r in rows))
