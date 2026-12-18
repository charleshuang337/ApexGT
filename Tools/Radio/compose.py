"""Apex GT's original instrumental score. No samples, MIDIs or third-party loops.
Render from this folder with Python 3, NumPy, SciPy and FFmpeg + libvorbis.
All timings use quarter-note beats and one deterministic noise seed per piece.
"""
from pathlib import Path
import sys, math, json, hashlib, subprocess, functools
import numpy as np
from scipy import signal
from scipy.io import wavfile

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Intermediate'/'AudioLab'
OUT.mkdir(parents=True,exist_ok=True)
SR=48000
PI=np.pi
TAU=2*PI
# Key, title, station, style, tempo, length, tonic MIDI, chord sequence and hook.
# Each chord is (root offset in semitones, voicing). Hook pitches are minor-scale degrees.
BOOK=[
('dawn','晨雾发车','前厅','felt',96,44,38,
 [(0,'m9'),(8,'M7'),(3,'M9'),(10,'sus'),(5,'m7'),(3,'six'),(8,'M9'),(7,'seven')],
 [4,6,7,9,8,4,2,3,4,2,6,5,3,1,0,2]),
('parade','列阵时刻','前厅','procession',112,48,33,
 [(0,'m'),(3,'six'),(8,'M9'),(10,'M'),(0,'m7'),(5,'m9'),(8,'M7'),(7,'sus')],
 [0,2,4,3,5,4,6,7,9,8,7,4,6,8,3,2]),
('arc','弧光','霓虹线','night',116,56,40,
 [(0,'m9'),(0,'m7'),(8,'M9'),(8,'six'),(5,'m7'),(10,'M'),(3,'M7'),(7,'sus')],
 [4,4,9,7,4,2,3,1,0,2,5,6,7,4,6,8]),
('radar','沿海雷达','霓虹线','garage',132,64,36,
 [(5,'m7'),(10,'six'),(3,'M9'),(8,'M7'),(5,'m9'),(7,'m7'),(0,'m9'),(0,'m7')],
 [9,7,6,4,2,4,3,5,8,9,11,8,6,4,6,4]),
('tunnel','隧道回声','脉冲','club',126,56,34,
 [(0,'m'),(0,'m7'),(8,'M'),(10,'sus'),(5,'m'),(5,'m7'),(3,'M'),(10,'M')],
 [0,0,2,4,7,6,4,2,5,6,7,4,3,6,5,1]),
('flare','燃点','脉冲','lift',140,64,37,
 [(8,'M7'),(3,'M9'),(10,'M'),(0,'m7'),(8,'M9'),(5,'m7'),(10,'sus'),(10,'M')],
 [5,7,9,11,8,6,4,6,7,11,12,11,9,8,6,4]),
('apex','复合弯','极速频率','break',146,64,35,
 [(0,'m'),(7,'m7'),(8,'M'),(10,'six'),(0,'m7'),(10,'M'),(8,'M7'),(5,'m9')],
 [4,3,0,2,4,6,9,7,2,0,6,8,5,4,2,1]),
('signal','零点信号','极速频率','jungle',174,80,39,
 [(0,'m9'),(8,'M7'),(5,'m9'),(10,'six'),(0,'m7'),(3,'M7'),(8,'M9'),(7,'m7')],
 [7,8,4,2,3,5,3,1,2,4,7,9,8,6,4,0]),
('forge','锻造红线','车库现场','octane',152,64,38,
 [(0,'m'),(3,'M'),(8,'M'),(10,'M'),(0,'m7'),(0,'m'),(5,'m'),(7,'m7')],
 [0,4,4,7,6,2,4,5,3,5,6,7,9,8,6,4]),
('cloud','云影公路','车库现场','post',106,48,33,
 [(0,'m9'),(8,'M7'),(3,'M9'),(10,'M'),(5,'m9'),(8,'M'),(10,'sus'),(0,'m')],
 [7,9,8,6,4,6,2,1,0,5,7,8,11,9,8,7]),
('lastlight','最后一盏灯','前厅','prelude',82,40,36,
 [(0,'m9'),(10,'sus'),(8,'M7'),(3,'M7'),(5,'m7'),(8,'M9'),(7,'m7'),(0,'m9')],
 [4,6,8,7,5,9,7,6,3,4,5,7,8,6,4,0])
]
SHAPES={'m9':[0,7,10,15,26],'M9':[0,7,11,16,26],'M7':[0,7,11,16,23],
        'm7':[0,7,10,15],'m':[0,7,12,15],'M':[0,7,12,16],
        'six':[0,7,9,16,19],'sus':[0,7,10,14,17],'seven':[0,7,10,16]}
SCALE=[0,2,3,5,7,8,10]
def degree(x):return SCALE[x%7]+(x//7)*12
def hz(m):return 440*2**((m-69)/12)
def clock(d):return np.arange(round(SR*d),dtype=np.float32)/SR
def curve(t,t0,dt):return np.clip((t-t0)/dt,0,1)
def filt(x,h,kind='lowpass',poles=2):
    return signal.sosfilt(signal.butter(poles,h,btype=kind,fs=SR,output='sos'),x,axis=0).astype('f')
def unit(x):return (x/max(.0001,float(abs(x).max()))).astype('f')
def saw(x):return 2*(x-np.floor(x)) - 1
def pulse(o,t,f,w=.4):return saw(f*t+o)-saw(f*t+o+w)
def amp(t,a,d,s,gate,r):
    return np.minimum(1,t/a)**.87*(s+(1-s)*np.exp(-np.maximum(0,t-a)/d))*np.exp(-4.5*np.maximum(0,t-gate)/r)
def tail(x,t,secs=.012):
    return x*curve(t[-1]-t,0,secs)

@functools.lru_cache(maxsize=340)
def voice(p,n,d,variant=0):
    f=hz(n)
    rel={'pad':1.9,'felt':1.25,'viola':1.24,'bell':1.25,'rhodes':1.08,'synth':.48,'chime':1.47}.get(p,.22)
    t=clock(d+rel)
    tau=TAU*f*t
    rng=np.random.default_rng(int(n*99)+variant)
    if p=='felt':
        v=np.zeros_like(t)
        for h,w in enumerate([1,.69,.3,.28,.16,.121,.115,.071,.04,.016,.012,.007],1):
            a=tau*h*np.sqrt(1+.00031*h*h)
            v+=w*(np.sin(a+.02*h)+.56*np.sin(a*.99903+.16*h))*np.exp(-t*(.78+h*.31))
        v+=filt(rng.normal(0,.19,len(t)).astype('f'),2200)*np.exp(-t*38)
        v*=amp(t,.003,.071,.68,d,rel)
    elif p in ('rhodes','bell','chime'):
        ratio={'rhodes':1.999,'chime':3.994,'bell':2.72}[p]
        mod=np.sin(tau*ratio+.27*np.sin(tau*5.01))*((2 if p=='bell' else 1.35)*np.exp(-7*t)+.092)
        v=np.sin(tau+mod)+.32*np.sin(2.006*tau+.4*mod)+.14*np.sin(3*tau+mod)*np.exp(-3.7*t)
        v*=np.exp(-t*(1.15 if p=='rhodes' else 1.88))*amp(t,.005,.078,.67,d,rel)
    elif p in ('pad','viola'):
        slow=p=='pad'
        vib=np.sin(TAU*4.7*t)*.0021*curve(t,.16,.6)
        raw=np.zeros_like(t)
        for j,drift in enumerate([-.006,-.003,.0003,.0035,.008]):
            x=f*t*(1+drift)+np.sin(TAU*(.26+.04*j)*t+.7*j)*.115+vib*f*.025
            raw+=saw(x+.11*j)*.135+np.sin(x*TAU)*.39
        cutoff=min(8800,(2350 if slow else 4210)+f)
        v=filt(raw,cutoff,'lowpass',3)
        v*=amp(t,.38 if slow else .078,.45,.76,d,rel)
    elif p in ('pick','mute'):
        # Dispersive plucked-string model with a shaped attack and a decaying pick.
        v=np.zeros_like(t)
        for j in range(1,21):
            if f*j>13500:break
            v+=np.sin(tau*j*(1+.000034*j*j)+.39*j)*np.sin(.613*j)*np.exp(-t*(1.23+j*.57))/j**.88
        v+=.085*rng.normal(size=len(t))*np.exp(-t*162)
        if p=='mute':
            v=filt(np.tanh(5.2*v),3550)*np.exp(-t*6.24)
        v*=amp(t,.002,.045,.7,d,rel)
    elif p in ('bass','pluckbass','reese','drive'):
        glide=1.-np.exp(-t*51)
        a=tau+.4*glide
        osc=np.sin(a)+.3*np.sin(2*a+.7)+.17*np.sin(3*a)*np.exp(-3*t)
        if p=='reese':
            osc+=.41*(saw(.993*f*t+.7)+saw(1.016*f*t+.2))+.28*saw(2.005*f*t)
            osc=filt(np.tanh(osc*1.89),920)
        if p in ('drive','pluckbass'):
            shape=.57 if p=='drive' else .24
            osc+=filt(saw(2*f*t+.07),1080)*shape*2*np.exp(-t*(1 if p=='drive' else 5.73))
            osc=np.tanh(1.86*osc)
        v=osc*amp(t,.005,.086,.68 if p!='pluckbass' else .41,d,.092)
    elif p=='acid':
        bright=filt(saw(f*t)+.38*saw(f*2.003*t),5700)
        lo=filt(bright,min(f*2.5,1420))
        v=np.tanh(1.8*(lo+(bright-lo)*np.exp(-13.2*t)))*amp(t,.002,.062,.18,d,.103)
    else:
        # Two octaves and a centre channel to hold the melody in mono.
        a=t+np.sin(TAU*4.6*t)*.00012*curve(t,.12,.4)
        v=np.sin(TAU*f*a)*.56-.2*pulse(.03,a,f*2,.44)
        v+=.21*(saw(f*.993*a)+saw(f*1.0081*a+.29))
        v+=.14*np.sin(tau*2+np.sin(tau*3)*1.44*np.exp(-7*t))
        v=filt(np.tanh(1.65*v),min(9200,3100+f*3),'lowpass',3)
        v*=amp(t,.008,.16,.6,d,rel)
    return unit(tail(v,t)*curve(t,0,.0014))

@functools.lru_cache(maxsize=110)
def drum(name,v,colour):
    rng=np.random.default_rng(974+v*31+colour*3)
    t=clock({'kick':.49,'rim':.19,'snare':.45,'clap':.42,'hat':.132,'open':.472,
             'tom':.59,'crash':2.9,'ride':.51,'shaker':.163,'sticks':.21}[name])
    n=rng.normal(0,1,len(t)).astype('f')
    if name=='kick':
        hz0=45.8+colour*1.87
        phase=TAU*(hz0*t+1.997*(1.-np.exp(-38*t))+.34*(1.-np.exp(-342*t)))
        a=np.sin(phase)*np.exp(-8.77*t)
        top=np.sin(phase*1.92)*.17*np.exp(-28*t)+filt(n,3400)*.34*np.exp(-153*t)
        wave=np.tanh(1.89*(a+top))
    elif name=='tom':
        phase=TAU*((78+colour*3+v*17)*t+1.32*(1-np.exp(-28*t)))
        wave=(np.sin(phase)+.39*np.sin(1.77*phase)+.19*np.sin(2.49*phase))*np.exp(-8.8*t)
        wave+=.33*filt(n,[880,4900],'bandpass')*np.exp(-35*t)
    elif name in ('hat','open','ride','shaker','crash'):
        metal=sum(np.sign(np.sin(t*TAU*f)) for f in (3821,4751,5265,6713,7552,8992))*.072
        raw=n+metal
        lo=2890 if name=='crash' else 4250 if name=='ride' else 6540
        snd=filt(raw,[lo,16400],'bandpass',3)
        length={'hat':47,'ride':8.5,'shaker':32,'open':10,'crash':1.92}[name]
        shape=curve(t,0,.028 if name=='shaker' else .0014)*np.exp(-length*t)
        if name=='ride':
            snd+=.154*(np.sin(4140*TAU*t)+np.sin(6398*TAU*t))
        if name=='crash':snd+=.29*filt(n,[1550,5130],'bandpass')*np.exp(-1.41*t)
        wave=snd*shape
    elif name=='snare':
        pitch=172+colour*7
        skin=(.65*np.sin(pitch*t*TAU+.17)+.38*np.sin(pitch*1.57*t*TAU)) * np.exp(-24*t)
        snap=filt(n,[1340+colour*61,11400],'bandpass')*(.42*np.exp(-12*t)+.24*np.exp(-78*t))
        wave=np.tanh((skin+snap)*1.91)
    elif name=='clap':
        pieces=0
        for gap in (0,.011,.021,.033):
            u=np.maximum(0,t-gap)
            pieces+=curve(t,gap,.00061)*np.exp(-u*(168. if gap<.03 else 18.))
        wave=filt(n,[624,9280],'bandpass')*pieces+.21*filt(n,[2660,9000],'bandpass')*np.exp(-12*t)
    else:
        f=598+colour*19 if name=='rim' else 1085+v*127
        wave=(np.sin(f*TAU*t)+.8*np.sin(1.47*f*TAU*t)+.38*n)*np.exp(-49*t)
    return unit(tail(wave,t)*curve(t,0,.0005))

@functools.lru_cache(maxsize=205)
def guitar(n,d,side,technique):
    # Harmonic displacement at the pluck point and at two pickups.
    # Both double-tracks are played independently, with slight intonation drift.
    rng=np.random.default_rng(int(n*54+round(d*100)+17*side))
    f=hz(n)*(1+side*.0017)
    muted=technique=='palm'
    lead=technique=='solo'
    dry=technique=='glass'
    t=clock(d+(.17 if muted else .67 if lead else .36))
    raw=np.zeros_like(t)
    x=.169+side*.019
    tension=.01*(1-np.exp(-68*t))
    vib=np.sin((4.9+.31*side)*TAU*t)*curve(t,.11,.13)*(.19 if lead else .049)
    pulse0=TAU*f*(t+.00027*(1.-np.exp(-t*128)))+vib
    if lead and d>.61:
        bend=.23*curve(t,.031,.164)**2
        pulse0-=bend*np.exp(-t*3.74)*9
    for h in range(1,min(42,round(16600/f))):
        drift=h*(1+.000018*h*h)
        trace=pulse0*drift+side*.174
        pickup=np.sin(.227*h)+.34*np.sin(.871*h)
        force=pickup*np.sin(PI*x*h)/(h**1.56)
        raw+=force*np.sin(trace)*np.exp(-t*((13.8 if muted else .76)+.173*h))
    attack=filt(rng.normal(size=len(t)).astype('f'),[932,8220],'bandpass')
    raw=unit(raw+.094*attack*np.exp(-t*146))
    raw+=.14*np.sin(pulse0)*np.exp(-t*2.6)
    envelope=amp(t,.002,.07,.62,d,.097 if muted else .446 if lead else .204)
    return tail(raw*envelope,t)
def cabinet(x):
    # Complementary speaker resonances, shaped preamp and high-frequency rolloff.
    def bell(sig,center,bandwidth,gain):
        b,a=signal.iirpeak(center,center/bandwidth,fs=SR)
        return sig+gain*signal.lfilter(b,a,sig).astype('f')
    x=filt(x,83,'highpass')
    x=bell(x,682,300,.38)
    x=np.tanh(3.1*(x+.067))
    x=filt(x,61,'highpass')
    x=bell(x,1366,681,.25)
    x=bell(x,327,185,-.38)
    x=filt(np.tanh(1.54*x),4370,'lowpass',4)
    x=bell(bell(x,193,137,.43),2710,610,.49)
    return filt(x,75,'highpass',2)

class Studio:
    def __init__(self,i):
        self.id=i
        self.key,self.title,self.station,self.style,self.bpm,self.bars,self.tonic,self.seq,self.hook=BOOK[i]
        self.rng=np.random.default_rng(612603+i)
        self.beat=60/self.bpm
        self.length=round(SR*self.beat*self.bars*4)
        self.buses={x:np.zeros((self.length,2),'f') for x in ['floor','bass','bed','foreground','air','hats']}
        self.sidechain=np.ones(self.length,'f')
        self.menu=self.station=='前厅'
        self.events=0
    def place(self,x,start,level,pan,bus):
        pos=max(0,round(SR*self.beat*start))
        n=min(len(x),self.length-pos)
        if n<=0:return
        buf=self.buses[bus][pos:pos+n]
        buf[:,0]+=x[:n]*(level*math.sqrt(1-pan))
        buf[:,1]+=x[:n]*(level*math.sqrt(1+pan))
        self.events+=1
    def note(self,p,n,t,d,g,pan=0.,bus='bed',detune=0):
        offset=0. if bus=='bass' else self.rng.uniform(-.007,.007)
        lvl=self.rng.uniform(.956,1.04)*g
        sample=voice(p,n,round(d*self.beat,3),detune)
        self.place(sample,t+offset,lvl,pan,bus)
    def hit(self,k,t,g,pan=0):
        v=int(self.rng.integers(0,3))
        if k=='kick':
            v=0
            pos=max(0,round(SR*self.beat*t))
            n=min(round(SR*self.beat*.74),self.length-pos)
            if n>0:
                length=np.arange(n,dtype='f')/(SR*self.beat)
                amount=.26 if self.menu else .64 if self.style in ('club','lift') else .49
                ramp=1.-amount*curve(length,0,.013)*np.exp(-np.maximum(0,length-.063)*6.5)
                self.sidechain[pos:pos+n]=np.minimum(self.sidechain[pos:pos+n],ramp)
        else:
            t+=self.rng.uniform(-.008,.008)
            g*=self.rng.uniform(.91,1.07)
        self.place(drum(k,v,self.id),t,g,pan,'floor' if k in ('kick','snare','clap','tom') else 'hats')
    def swell(self,t,d,accent):
        u=clock(self.beat*d)
        x=np.linspace(0,1,len(u),dtype='f')
        n=self.rng.normal(0,1,len(u)).astype('f')
        y=filt(n,[560,5330],'bandpass')*x**2.66+filt(n,[4800,14500],'bandpass')*x**7
        whine=np.sin(TAU*self.beat*d*(210*x+340*x*x))*.19*x**4
        self.place(tail(y+whine,u,.058),t,accent,-.17,'air')
        self.place(tail(y-whine,u,.068),t+.04,accent*.75,.45,'air')
    def kit(self,b,stage,f):
        st=self.style
        if stage=='out' and b>=self.bars-2:return
        if stage in ['intro','bridge']:
            if st in ['garage','break','jungle'] and b%4>=2:
                self.hit('rim',f+2,.122,.19)
                for k in (0,3,4,6):self.hit('shaker',f+.5*k,.079,-.4)
            if b%4==3:
                for j in range(4):self.hit('snare',f+3+j*.25,.047+j*.027)
                self.swell(f-2,6,.108)
            return
        swing=.048 if st in ('garage','felt') else .026 if st=='jungle' else .005
        if st=='jungle':
            pattern=[0,2.5] if b%4<2 else [0,1.75,2.5] if b%4==2 else [0,.75,2.25,3.5]
        elif st=='break':pattern=[0,.75,2,2.75] if b%2==0 else [0,1.5,2.25,3.75]
        elif st=='garage':pattern=[0,1.75,2.5] if b%4!=3 else [0,1.5,2.75]
        elif st=='felt':pattern=[0,1.5,2.75] if b%2==0 else [0,2.5]
        elif st=='procession':pattern=[0,2.5] if b%4<3 else [0,1.75,2,3.25]
        else:pattern=[0,1,2,3]
        if b%8==7 and stage!='out':pattern=[x for x in pattern if x<3]
        for j,x in enumerate(pattern):
            self.hit('kick',f+x,(.58 if self.menu else .78)*(.94 if j else 1))
        backbeats=(2,) if st=='procession' else (1,3)
        for j in backbeats:
            self.hit('rim' if st=='felt' else 'snare',f+j,.33 if self.menu else .45)
            if st!='felt':self.hit('clap',f+j+.022,.215 if st in ('jungle','break') else .29,-.18)
        shuffles=st in ('garage','jungle','break')
        for j in range(8):
            tm=f+j*.5+(swing if j%2 else 0.)
            if j%2:
                self.hit('open' if st in ('club','lift') or j==5 else 'hat',tm,.159 if not self.menu else .102,.26)
            elif not self.menu:
                self.hit('hat',tm,.081,-.19)
            if shuffles or stage=='peak':
                self.hit('shaker',tm+.25+swing*.72,.066 if j%2 else .091,-.48)
            if st=='jungle' and j in [2,5]:
                self.hit('snare',tm+.26,.091,.24)
            if st in ('night','procession') and j in [4,7]:self.hit('sticks',tm+.25,.063,-.23)
        if st=='garage':
            self.hit('rim',f+.785,.104,-.46);self.hit('rim',f+2.262,.092,.49)
        if b%8==7 and stage!='out':
            for j in range(4):
                self.hit('tom' if st in ('break','night','procession') else 'snare',f+3.+.25*j,.11+.055*j,.16*(j-1))
        elif b%4==3:
            self.hit('snare',f+3.715,.07,.41)
        if stage=='peak' and b%4==0:
            self.hit('crash',f,.253,.44)
            self.hit('crash',f+.031,.149,-.58)
        if b%4==0 and st=='procession':self.hit('tom',f,.34,-.24)
        if st=='lift' and stage=='peak' and (b//4)%2:
            for j in range(4):self.hit('ride',f+j,.121,-.54)
    def foundation(self,b,stage,f,r):
        if stage=='intro' and b<3:return
        st=self.style
        if stage in ('bridge','intro','out'):
            if b%2==0:self.note('bass',r,f,2.9,.174,bus='bass')
            return
        if st in ('lift','club'):
            pattern=[(.5,.43,0),(1.5,.43,0),(2.5,.43,0),(3.5,.42,0)]
            if b%2==1:pattern += [(1.23,.21,12),(3.23,.21,7)]
        elif st=='night':
            pattern=[(.5*k,.389,12 if k in (3,7) else 0) for k in range(8)]
        elif st in ('break','jungle'):
            pattern=[(0,1.31,0),(1.53,.53,12),(2.5,1.12,0)] if b%2==0 else [(0,.62,0),(.76,1.15,7),(2.26,.63,12),(3.48,.35,7)]
        elif st=='garage':
            pattern=[(0,.68,0),(.79,.44,12),(1.55,.34,7),(2.48,.74,0),(3.32,.32,12)]
        elif st=='procession':pattern=[(0,1.42,0),(2,.68,0),(2.75,.47,7),(3.5,.39,12)]
        else:pattern=[(0,1.38,0),(1.6,.35,7),(2.7,.71,12)]
        bass='reese' if st in ('break','jungle') else 'drive' if st in ('night','club','lift') else 'pluckbass'
        for off,d,j in pattern:
            mid=r+j
            if mid>46:mid-=12
            self.note(bass,mid,f+off,d,.283 if self.menu else .356,bus='bass')
            if not self.menu and j==0:
                sub=r-12 if r>=38 else r
                self.note('bass',sub,f+off+.012,d*.96,.128,bus='bass')

    def harmony(self,b,stage,f,r,shape):
        st=self.style
        notes=[r+12+x for x in SHAPES[shape]]
        for k in range(len(notes)):
            while notes[k]>84:notes[k]-=12
        if stage!='out' or b<self.bars-2:
            for j,n in enumerate(notes):
                offset=.042*j if st=='felt' else .013*j
                us='viola' if st=='procession' else 'pad'
                self.note(us,n,f+offset,3.69,.058 if j<3 else .037,[-.55,.42,-.31,.63,.08][j])
        if st in ('garage','felt','jungle'):
            strikes=[(0,2.6)] if st=='felt' else [(.75,.34),(2.5,.31),(3.75,.27)] if st=='garage' else [(.17,1.9),(3.4,.35)]
            for tm,d in strikes:
                for j,n in enumerate(notes[1:]):
                    self.note('felt' if self.menu else 'rhodes',n,f+tm+j*.024,d,.103 if j<3 else .058,(j-1)*.246)
        if st in ('night','lift','break','club','procession'):
            speed=8 if st in ('night','procession') or stage in ('intro','bridge','out') else 16
            arr=[0,1,2,1,3,2,1,2] if st in ('night','club') else [0,2,1,3,2,1,3,1]
            prog=(b//4)%3
            for j in range(speed):
                if stage=='out' and j>=4:break
                if st=='club' and j in (2,4,9,14):continue
                idx=arr[(j+prog)%8]
                n=notes[idx]
                if j>=8 and b%4 in [1,3] and j%2==0:n+=12
                if st=='break' and j%4==0:n-=12
                sound={'club':'acid','break':'mute','night':'pick','lift':'pick','procession':'felt'}[st]
                strength=.133 if st in ('procession','break') else .121 if st=='club' else .105
                dt=4/speed
                self.note(sound,n,f+j*dt,dt*.81,strength*(.71 if j%2 else 1),.38*(-1)**j)
        if b%4==2 and st in ('felt','garage','lift','jungle'):
            for j in range(3):
                n=notes[-j-1]
                self.note('bell' if st=='garage' else 'chime',n,f+2.42+j*.516,.40,.087,.47-.36*j,'foreground')
        if stage in ['peak','theme'] and st in ('break','club','procession','night'):
            for j in range(4):
                if st=='procession' and j%2:continue
                tm=f+j+.45
                for k,n in enumerate(notes[:3]):
                    self.note('viola' if st=='procession' else 'mute',n,tm,.33,.079*(1-.19*k),-.33+.28*k)
    def melody(self,b,stage,f,r,shape):
        st=self.style
        # Each piece has an A and B arrangement of its own eight-bar phrase.
        if stage=='bridge':
            for j in range(3):
                if b%2 and j%2:continue
                n=r+24+SHAPES[shape][[2,1,3][j]]
                self.note('felt' if self.menu else 'chime',n,f+j*1.41,.82,.124,.25-.28*j,'foreground')
            return
        if stage=='intro' and b<2 or stage=='out' and b==self.bars-1:return
        patterns={
          'felt':[(.22,.58),(1.29,.42),(2.02,.97),(3.54,.36)],
          'night':[(0,1.27),(1.5,.36),(2,.69),(2.75,1.06)],
          'garage':[(.26,.46),(1.04,.33),(1.84,.3),(2.56,.74),(3.53,.34)],
          'procession':[(0,.95),(1.5,.34),(2.04,1.66)],
          'jungle':[(0,.65),(.77,1.12),(2.5,.58),(3.33,.57)],
          'club':[(.51,.36),(1.46,.62),(2.25,.22),(3.51,.39)],
          'lift':[(0,.62),(.75,.43),(1.52,1.33),(3.04,.8)],
          'break':[(.03,.37),(.8,.36),(1.48,.73),(2.68,.33),(3.27,.46)]}
        voice0={'felt':'felt','procession':'viola','garage':'pluck','night':'synth','lift':'synth',
                'club':'acid','jungle':'synth','break':'mute'}[st]
        phrase=patterns[st]
        if stage=='theme' and b%4==3 and not self.menu:return
        for k,(off,d) in enumerate(phrase):
            if stage in ('intro','out') and k>1:break
            j=(b*len(phrase)+k+(4 if b//8%2 else 0))%16
            if b//8%2 and b%4==1 and k==0:off+=.26;d*=.65
            if (b+self.id)%7==3 and k>=2 and stage!='peak':break
            if b%2 and k==1 and st in ('night','procession','lift','jungle'):continue
            diatonic=self.hook[j]
            midi=self.tonic+24+degree(diatonic)
            # Anchor phrase downbeats in the local harmony, preserving contour.
            if k==0 or d>1:
                chord=[r+12*octave+x for x in SHAPES[shape] for octave in (1,2,3)]
                midi=min(chord,key=lambda n:abs(n-midi))
            if b%8==7 and k==len(phrase)-1:midi=self.tonic+31
            if st=='jungle' and stage=='peak' and (b//4)%2==0:
                midi+=12 if k==0 or k==3 else 0
            if st=='felt' and b%2==1 and k==1:continue
            if voice0=='pluck':voice0='pick'
            weight=.226 if st=='jungle' else .189 if voice0=='synth' else .21 if voice0=='viola' else .226
            if stage in ('intro','out'):weight*=.58
            elif stage=='theme':weight*=.79
            self.note(voice0,midi,f+off,d,weight,.084*(-1)**b,'foreground')
            if stage=='peak' and (k==0 or k==2):
                self.note('pick' if st in ('lift','night') else 'rhodes',midi-12,f+off+.014,d*.8,weight*.49,-.4,'foreground')
            if stage=='peak' and b%4==2 and k==2:
                self.note('chime',midi+12,f+off+.32,.23,.062,.58,'foreground')
    def band(self):
        high=self.style=='octane'
        def gtr(n,f,beats,level,pan,tech='solo',which='foreground'):
            side=1 if pan>0 else -1
            self.place(guitar(n,round(beats*self.beat,3),side,tech),f+self.rng.uniform(-.011,.011),level,pan,which)
        for b in range(self.bars):
            f=b*4.
            phrase=b%8
            last=b>=self.bars-4
            break0=24<=b<32 or b<4 or last
            push=not break0 and (b>=self.bars-20 or 12<=b<20)
            offset,shape=self.seq[b%8]
            root=self.tonic+offset if b<self.bars-1 else self.tonic
            if not break0:
                if high:
                    pattern=[0,.74,2.,2.48] if phrase%2==0 else [0,1.49,2.,2.77,3.51]
                else:pattern=[0,1.48,2.5] if b%3 else [0,.73,2.,3.46]
                for j,at in enumerate(pattern):self.hit('kick',f+at,.711 if j==0 else .614)
                for at in (1.,3.) if high or push else (2.,):
                    self.hit('snare',f+at,.504,-.053)
                    self.hit('rim',f+at+.014,.058,.158)
                    self.hit('clap',f+at+.028,.119,.39)
                for j in range(8):
                    self.hit('ride' if push else 'hat',f+j*.5,.17 if j%2==0 else .109,.36)
                    if not high:self.hit('shaker',f+j*.5+.25,.079,-.54)
                if not b%4:self.hit('crash',f,.324,-.48)
                if b%4==3:
                    for j in range(4):self.hit('tom',f+3.+j*.25,.148+j*.059,.62-j*.39)
                for j in range(8 if high else 4):
                    span=.5 if high else 1
                    r=root if j!=6 else root+7
                    self.note('pluckbass',r-12 if r>=38 else r,f+j*span,span*.88,.341,bus='bass')
                pattern=[(0,.61),( .75,.18),(1.02,.36),(1.49,.32),(2.01,.62),(2.78,.19),(3.25,.48)] if high else [(0,1.3),(1.52,.42),(2.03,1.36),(3.54,.37)]
                for side in [-1,1]:
                    for j,(t,d) in enumerate(pattern):
                        if phrase%2 and j==1 and not push:continue
                        move=2 if high and (j==6 and phrase%2) else 0
                        x=root+move+12 if root+move<38 else root+move
                        at=f+t+.011*side
                        for k,semitone in enumerate([0,7,12]):
                            if not push and k==2:continue
                            tech='palm' if high and d<.46 else 'ring'
                            gtr(x+semitone,at+k*.012,d,.67-k*.126,.81*side,tech,'amplifier')
            elif b==3 or b==31:
                self.swell(f-3,7,.09)
                for j in range(6):self.hit('snare',f+2.5+j*.25,.082+j*.037)
            elif b==self.bars-4:self.hit('crash',f,.315,-.49)
            tones=SHAPES[shape]
            if not high or break0:
                for j in range(8):
                    n=root+12+tones[[0,1,3,2,0,3,1,2][j]]
                    gtr(n,f+.499*j,.76,.166 if break0 else .109,(-1)**j*.52,'glass','bed')
                for j in range(3):
                    self.note('pad',root+12+tones[j],f+.024*j,3.94,.073,(-1)**j*.58)
            if last:continue
            if b<4 or 24<=b<32:
                if high:
                    for j in [0,1,3]:
                        gtr(root+12+tones[j],f+j*.71,.68,.238,-.2,'glass','bed')
                    self.note('bass',root,f,2.83,.236,0.,'bass')
                continue
            step=[(0,.62),(.72,.64),(1.54,1.28),(3.05,.72)] if high else [(.04,1.23),(1.56,.62),(2.53,1.18)]
            if phrase==7 or not push and phrase%2:continue
            for j,(t,d) in enumerate(step):
                m=self.tonic+24+degree(self.hook[(b*3+j)%16])
                if phrase==6 and j==1:m+=12
                gtr(m,f+t,d,.59,.07,'solo','solo')
                if push and j==0:gtr(m+7,f+t+.014,d,.24,-.28,'solo','solo')
        for chan in (0,1):
            wall=cabinet(self.buses['amplifier'][:,chan])
            lead=cabinet(self.buses['solo'][:,chan])
            self.buses['bed'][:,chan]+=wall*(.127 if high else .092)
            self.buses['foreground'][:,chan]+=lead*(.126 if high else .131)
        self.buses.pop('solo');self.buses.pop('amplifier')
    def prelude(self):
        for b in range(self.bars):
            f=b*4.
            offset,shape=self.seq[b%8]
            root=self.tonic+offset if b<self.bars-1 else self.tonic
            notes=SHAPES[shape]
            swell=math.sin(b*PI/self.bars)
            for k in range(4):
                self.note('viola',root+12+notes[k],f+.073*k,3.74,.032+swell*.103,[-.74,.47,.68,-.23][k])
            if b>=4:
                self.note('pad',root,f,3.88,.128,.02)
                self.note('pad',root+7,f,3.71,.091,.31)
            if 10<=b<self.bars-6:
                self.hit('tom',f,.287)
                if b%4 in (2,3):
                    self.hit('tom',f+1.54,.147,-.56)
                    self.hit('tom',f+2.48,.168,.61)
                    self.hit('tom',f+3.72,.098,.22)
                if b%8==0:self.hit('crash',f,.114,-.68)
            for k in range(6):
                t=f+k*2./3.
                at=[0,1,3,2,1,3][k]
                if b%4==3 and k>2:break
                self.note('felt',root+12+notes[at],t,.92,.182 if not k else .12,.24*(-1)**k)
            for j,n in enumerate(self.hook[b%8*2:b%8*2+2]):
                self.note('chime' if b<6 else 'felt',self.tonic+24+degree(n),f+j*2.4,1.39,.193,.21-.43*j,'foreground')
            if b%8==7 and b<self.bars-6:self.swell(f-4,8,.047)
            if b==self.bars-1:self.note('chime',self.tonic+31,f+1.94,1.35,.124,0,'foreground')
    def arrangement(self):
        if self.style=='prelude':return self.prelude()
        if self.style in ('octane','post'):
            for kind in ['amplifier','solo']:self.buses[kind]=np.zeros((self.length,2),'f')
            return self.band()
        for b in range(self.bars):
            mid=(self.bars//16)*8
            stage='intro' if b<4 else 'out' if b>=self.bars-4 else 'bridge' if mid<=b<mid+4 else 'peak' if b>=self.bars-16 or mid-8<=b<mid else 'theme'
            f=b*4
            delta,shape=self.seq[b%8]
            if b==self.bars-1:delta,shape=0,'m9'
            self.kit(b,stage,f)
            self.foundation(b,stage,f,self.tonic+delta)
            self.harmony(b,stage,f,self.tonic+delta,shape)
            self.melody(b,stage,f,self.tonic+delta,shape)
            if stage=='theme' and (b+1)%8==0:self.swell(f-4,8,.068)
            if b==self.bars-1:
                self.note('felt' if self.menu else 'rhodes',self.tonic+24,f+1.73,1.88,.183,0,'foreground')
                self.note('chime',self.tonic+31,f+2.12,1.24,.097,.33,'foreground')
    def mix(self):
        floor,bass,bed,mel,air,hats=[self.buses[k] for k in ['floor','bass','bed','foreground','air','hats']]
        x=mel+.22*bed
        delay=np.zeros_like(x)
        for j in range(1,5):
            tr=round(SR*self.beat*(.75 if self.style not in ('garage','club') else .5)*j)
            delay[tr:]+=x[:-tr,::(-1 if j%2 else 1)]*(.28*.58**(j-1))
        delay=filt(filt(delay,330,'highpass'),5500)
        send=filt(.38*bed+mel+.33*hats+.21*floor+delay*.4,264,'highpass')
        reverb=np.zeros_like(x)
        for j in (0,1):
            t=clock(1.9 if self.menu else 1.33)
            ir=self.rng.normal(size=len(t)).astype('f')*np.exp(-t*(3.97 if self.menu else 5.84))*curve(t,.018,.029)
            ir=filt(filt(ir,274,'highpass'),6750)
            ir/=np.linalg.norm(ir)
            for ms,g in [(43,.29),(66,.19),(87,.184)]:ir[round((ms+j*7)*.001*SR)]+=g
            reverb[:,j]=signal.oaconvolve(send[:,j],ir)[:len(send)]
        gate=self.sidechain[:,None]
        x=floor+hats+air+gate*(bass+bed+delay)+(.74+.26*gate)*mel+(.25 if self.menu else .176)*reverb
        x=filt(x,28,'highpass')
        # Linked stereo levelling, a little bus saturation, and headroom for
        # codec overshoot and the race mix. No borrowed mastering presets.
        p=signal.lfilter([.0013],[1,-.9987],np.mean(x*x,axis=1))
        comp=np.minimum(1.,(.224/np.sqrt(p+1.e-5))**.42)
        x=np.tanh(x*comp[:,None]*1.12)
        x=filt(x,18100)
        x*=.161/np.sqrt(np.mean(x*x))
        x=np.tanh(x*1.16)*.827
        x[:int(.13*SR)]*=np.linspace(0,1,int(.13*SR))[:,None]**1.4
        end=round(SR*self.beat*2.8)
        x[-end:]*=np.linspace(1,0,end)[:,None]**1.45
        return x
    def render(self):
        self.arrangement()
        x=self.mix()
        master=OUT/(self.key+'.wav')
        dest=OUT/(self.key+'.bin')
        wavfile.write(master,SR,np.round(x*32767).astype('<i2'))
        subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-i',str(master),
             '-map_metadata','-1','-vn','-c:a','libvorbis','-q:a','7','-fflags','+bitexact',
             '-metadata','title='+self.title,'-metadata','artist=Apex GT','-f','ogg',str(dest)],check=True)
        data={'key':self.key,'name':self.title,'station':self.station,'menu':self.menu,
            'bpm':self.bpm,'bars':self.bars,'samples':len(x),'events':self.events,
            'sha256':hashlib.sha256(dest.read_bytes()).hexdigest()}
        (OUT/(self.key+'.json')).write_text(json.dumps(data,ensure_ascii=False),encoding='utf8')
        print(self.key,self.title,self.events,round(len(x)/SR,2),'sec',dest.stat().st_size,flush=True)
        voice.cache_clear();drum.cache_clear()

if __name__=='__main__':
    args=sys.argv[1:]
    for i,p in enumerate(BOOK):
        if not args or p[0] in args:Studio(i).render()
    if all((OUT/(r[0]+'.json')).exists() for r in BOOK):
        menu=[json.loads((OUT/(r[0]+'.json')).read_text(encoding='utf8')) for r in BOOK]
        menu.sort(key=lambda k:not k['menu'])
        (OUT/'program.json').write_text(json.dumps(menu,ensure_ascii=False,indent=2),encoding='utf8')
