"""retime.py PLAN : moves a finished cut to another song. PLAN.py (in the current folder) holds:
SPEC='mycut'            the shot list to move (SPEC.py with BPF and SHOTS)
OUT='mycut_song'        name of the new files
SONG='song.mp3'         the new song
PIECES=[(0.13, 46.3), (53.7, 88.0)]      parts of the song to use, in song seconds; cut on bar lines
GRID=[(0, 130, 27), (50.7, 140, 16)]     (second in the joined track, beats a minute, bars): one line per tempo
SEGMENTS=[(0, 12, 0, 3.69), ...]         beats a to b of the old cut fill seconds c to d of the new one, in the order you want. Start and end each on a bar line.
Writes OUT.py (times in output frames, BPF=1), OUT.map.json (old beat -> new second, for the sounds) and OUT_song.wav.
Titles of the old cut are moved along and start on a beat."""
import sys
if __name__=='__main__' and len(sys.argv)<2: sys.exit(__doc__)
import sys,os,json,importlib,numpy as np; sys.path[:0]=[os.path.dirname(os.path.abspath(__file__)),os.getcwd()]
from conform import *; import soundfile as sf
P=importlib.import_module(sys.argv[1]); O=importlib.import_module(P.SPEC); F=O.BPF; end=P.SEGMENTS[-1][3]
song=Song(P.SONG,P.PIECES); G=[g for g in grid(P.GRID) if g[0]<end+.01]; N,f=conform(O.SHOTS[:-1],F,P.SEGMENTS,G,song,show='-q' not in sys.argv)
near=lambda x:min((g for g in G if g[1]>=1),key=lambda g:abs(g[0]-x))[0]; T=[]
for q in O.SHOTS[-1][1:]: a=near(f(q[0])); T.append((round(a*FPS),max(12,round((f(q[0]+q[1]-.01)-a)*FPS)))+tuple(q[2:]))
open(P.OUT+'.py','w',newline='\n').write('BPF=1\nSHOTS=[\n'+''.join(f' {s!r},\n' for s in N)+f' ({round(end*FPS)},'+''.join(f'{t!r},' for t in T)+'),\n]\n')
json.dump([[a,b,list(map(float,o)),list(map(float,t))] for a,b,o,t in f.__closure__[0].cell_contents],open(P.OUT+'.map.json','w')); sf.write(P.OUT+'_song.wav',song.a,R,subtype='FLOAT')
v=[song.at(s[0]/FPS) for s in N]; r=[song.at(x) for x in np.random.default_rng(1).uniform(0,end,600)]
print(len(N),'cuts, %.2f s. Drum strength at a cut: %.1f, at a random moment: %.1f. The first must be clearly higher.'%(end,np.median(v),np.median(r)))
