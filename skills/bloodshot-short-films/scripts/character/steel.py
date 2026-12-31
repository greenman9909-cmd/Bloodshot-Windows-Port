"""steel.py IN.glb OUT.glb [--lamp 14]
A machine drawn in flat light comes out as matte plastic: nothing in its file says metal. This reads the drawing back:
bright grey is steel, strong colour is paint, near black is rubber, and says so in the metal and roughness picture.
The dark lines between the plates are cut into the surface picture as real grooves (--cut 0 leaves them painted).
--lamp N lights pale cream glass by N. The shape, the bones and the moves stay as they are."""
import sys, json, struct, io
import numpy as np, cv2
from PIL import Image, ImageFilter
src, out = sys.argv[1:3]; lamp = float(sys.argv[sys.argv.index('--lamp')+1]) if '--lamp' in sys.argv else 0
b = open(src,'rb').read(); n = struct.unpack_from('<I',b,12)[0]; d = json.loads(b[20:20+n]); B = b[28+n:]
def raw(v): v = d['bufferViews'][v]; o = v.get('byteOffset',0); return B[o:o+v['byteLength']]
step = lambda x,a,b: (lambda t: t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
cut = float(sys.argv[sys.argv.index('--cut')+1]) if '--cut' in sys.argv else 1.0
gauss = lambda x,r: cv2.GaussianBlur(x,(0,0),r)
new = {}
for m in d['materials']:
    p = m['pbrMetallicRoughness']; ci = d['textures'][p['baseColorTexture']['index']]['source']; ri = d['textures'][p['metallicRoughnessTexture']['index']]['source']
    C = Image.open(io.BytesIO(raw(d['images'][ci]['bufferView']))).convert('RGB'); a = np.asarray(C).astype(np.float32)/255
    s = np.asarray(C.filter(ImageFilter.GaussianBlur(C.width/900))).astype(np.float32)/255      # what it is made of doesn't change from dot to dot
    hi, lo = s.max(2), s.min(2); sat = (hi-lo)/np.maximum(hi,1e-3); cream = step(sat,.10,.20)*(1-step(sat,.42,.52))*step(hi,.72,.84)*step(s[...,0]-s[...,2],.08,.16)
    paint = step(sat,.38,.55)*step(hi,.25,.4); dark = 1-step(hi,.16,.30); steel = np.clip(1-paint-dark-cream,0,1)
    grain = a.max(2)-hi                                                                            # scratches: brighter lines are smoother
    rough = steel*np.clip(.30-.9*grain+.10*(1-hi),.16,.6)+paint*np.clip(.42-.4*grain,.3,.6)+dark*.62+cream*.22
    # steel gives back more light than a drawing of it: lift its colour, keep its lines
    lin = a**2.2; k = steel[...,None]; lift = np.clip(lin*np.array([1.75,1.62,1.42])+.05,0,.92); lin = lin*(1-k)+lift*k
    # a seam is a line darker than what lies round it: how much darker is how deep it goes
    lum = a.max(2).astype(np.float32); u = C.width/2048; seam = step(gauss(lum,9*u)-gauss(lum,1.0*u),.05,.26)
    if cut and 'normalTexture' in m:
        ni = d['textures'][m['normalTexture']['index']]['source']; N = np.asarray(Image.open(io.BytesIO(raw(d['images'][ni]['bufferView']))).convert('RGB').resize(C.size,Image.LANCZOS)).astype(np.float32)/127.5-1
        h = -gauss(seam,.8*u)*cut*5.0*u; gx = (np.roll(h,-1,1)-np.roll(h,1,1))/2; gy = (np.roll(h,-1,0)-np.roll(h,1,0))/2      # rows run down, v runs up
        N = np.dstack([N[...,0]-gx*N[...,2],N[...,1]+gy*N[...,2],N[...,2]]); N /= np.linalg.norm(N,axis=2,keepdims=True)
    lin = lin*(1-.72*seam[...,None]*cut); rough = np.clip(rough+.30*seam*cut,0,1); steel = steel*(1-.5*seam*cut)
    old = np.asarray(Image.open(io.BytesIO(raw(d['images'][ri]['bufferView']))).convert('RGB').resize(C.size,Image.LANCZOS))
    def save(x,kind='JPEG',half=False):      # metal and lamp need no more than half the size, and four full 4096 pictures don't fit the ray tables
        f = io.BytesIO(); g = Image.fromarray((np.clip(x,0,1)*255+.5).astype(np.uint8)); g = g.resize((g.width//2,g.height//2),Image.BOX) if half and g.width > 2048 else g; g.save(f,kind,**({'quality':95,'subsampling':0} if kind=='JPEG' else {})); return f.getvalue()
    new[d['images'][ci]['bufferView']] = save(lin**(1/2.2)); d['images'][ci]['mimeType'] = 'image/jpeg'
    new[d['images'][ri]['bufferView']] = save(np.dstack([old[...,0]/255,rough,steel]),'PNG',True); d['images'][ri]['mimeType'] = 'image/png'
    if cut and 'normalTexture' in m: new[d['images'][ni]['bufferView']] = save(N/2+.5); d['images'][ni]['mimeType'] = 'image/jpeg'
    if lamp:
        new[len(d['bufferViews'])] = save((a*cream[...,None]),'PNG',True); d['images'].append({'bufferView':len(d['bufferViews']),'mimeType':'image/png'}); d['bufferViews'].append({'buffer':0,'byteLength':0})
        d['textures'].append({'source':len(d['images'])-1}); m['emissiveTexture'] = {'index':len(d['textures'])-1}; m['emissiveFactor'] = [1,1,1]; m.setdefault('extensions',{})['KHR_materials_emissive_strength'] = {'emissiveStrength':lamp}; d.setdefault('extensionsUsed',[]).append('KHR_materials_emissive_strength')
    print('steel %.0f %%, paint %.0f %%, dark %.0f %%, glass %.1f %%' % tuple(100*x.mean() for x in (steel,paint,dark,cream)))
o = bytearray()
for i,v in enumerate(d['bufferViews']):
    x = new.get(i) if i in new else raw(i); o += b'\0'*(-len(o)%4); v['byteOffset'] = len(o); v['byteLength'] = len(x); o += x
o += b'\0'*(-len(o)%4); d['buffers'][0]['byteLength'] = len(o); j = json.dumps(d,separators=(',',':')).encode(); j += b' '*(-len(j)%4)
open(out,'wb').write(struct.pack('<4sII',b'glTF',2,28+len(j)+len(o))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(o),b'BIN\0')+o)
