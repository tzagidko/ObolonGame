"""Trims the seven first recordings of the city, brings them to -26 LUFS and closes them into loops. Docs/World/Ambience.md
    .venv/Scripts/python.exe Tools/Sound/loops.py <folder with 01.wav .. 07.wav, 48 kHz stereo> [SourceArt/City/Sounds/First]
The recordings came as mp3: any converter makes the wav files."""
import sys
import numpy as np
from pathlib import Path
from scipy import signal
from scipy.io import wavfile
R=48000
a_dir=Path(sys.argv[1]); b_dir=Path(sys.argv[2] if len(sys.argv)>2 else 'SourceArt/City/Sounds/First')
def k(x):   # K weighting of BS.1770 at 48 kHz
    x=signal.lfilter([1.53512485958697,-2.69169618940638,1.19839281085285],[1,-1.69065929318241,.73248077421585],x,axis=0); return signal.lfilter([1,-2,1],[1,-1.99004745483398,.99007225036621],x,axis=0)
def lufs(x):
    y=k(x); n=int(.4*R); h=n//4; p=np.array([(y[i:i+n]**2).mean(0).sum() for i in range(0,len(y)-n,h)]); l=-.691+10*np.log10(p+1e-12); g=l>-70; r=-.691+10*np.log10(p[g].mean())-10; g&=l>r; return -.691+10*np.log10(p[g].mean())
def close(x,fade):   # the tail is laid over the head with equal power
    n=int(fade*R); t=np.linspace(0,np.pi/2,n)[:,None]; y=x[:-n].copy(); y[:n]=x[:n]*np.sin(t)+x[-n:]*np.cos(t); return y
def period(x,lo,hi):  # where the recording repeats itself
    e=np.abs(signal.hilbert(signal.sosfilt(signal.butter(4,2000,'high',fs=R,output='sos'),x.mean(1)))); e=signal.resample_poly(e,1,480); e-=e.mean(); c=signal.correlate(e,e,'full')[len(e)-1:]; c/=c[0]*np.arange(len(e),0,-1)/len(e); i=int(lo*100)+np.argmax(c[int(lo*100):int(hi*100)]); return i/100,c[i]
JOB=[('S_Amb_Night_Hum',1,9,60,3,45),('S_Amb_Night_Crickets',2,1,60,3,60),('S_Amb_Night_Storm',3,1,60,4,30),('S_Amb_Day_Still',4,1,61,3,90),('S_Amb_Day_Birds',5,4,60,3,70),('S_Amb_Day_Wind',6,1,61,4,40),('S_Amb_Day_Chirr',7,None,None,1.5,120)]
for name,i,a,b,fade,cut in JOB:
    r,x=wavfile.read(fa_dir / f'{i:02}.wav'); x=x.astype('f8')/32768
    if a is None: p,c=period(x,20,35); print('period %.2f s, likeness %.2f'%(p,c)); a,b=2,2+p+fade
    x=signal.sosfiltfilt(signal.butter(2,cut,'high',fs=R,output='sos'),x,axis=0)[int(a*R):int(b*R)]
    if i==4:   # hiss of a very quiet one
        x=signal.sosfiltfilt(signal.butter(2,9000,'low',fs=R,output='sos'),x,axis=0)
    was=lufs(x); y=close(x,fade); gain=-26-lufs(y); y*=10**(gain/20); pk=abs(y).max()
    if pk>.89: y=np.tanh(y/.89*1.0)*.89 if pk<1.6 else y*(.89/pk)
    wavfile.write(b_dir / f'{name}.wav',R,np.rint(np.clip(y,-1,1)*32767).astype('i2'))
    j=np.concatenate([y[-R//2:],y[:R//2]]); d=abs(np.diff(j,axis=0)).max(1); print('%-22s %.1f s  %.1f -> %.1f LUFS, gain %.0f dB, peak %.1f dB, step at the seam %.4f against %.4f'%(name,len(y)/R,was,lufs(y),gain,20*np.log10(abs(y).max()),d[R//2-1],np.percentile(d,99)))
