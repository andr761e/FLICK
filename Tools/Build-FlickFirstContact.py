"""Run from the project root after rendering Afterburn. Requires Pillow and NumPy offline.
Each reel stores stereo 48 kHz PCM followed by length-prefixed 720p JPEGs at 30 fps.
See FFlickGuideFilm::Open for the matching frame counts.
"""
from pathlib import Path
from PIL import Image
import struct,wave,io,numpy as np
Path('Content/FirstContact').mkdir(exist_ok=True)
P=Path('Deliverables/Afterburn-Cinematic/Production')
for name,start,count in [('Opening',0,360),('Bob',912,192)]:
 with wave.open(str(P/'mix.wav'),'rb') as w:
  w.setpos(start*1600)
  a=np.frombuffer(w.readframes(count*1600),'<i2').reshape(-1,2).astype(float)
  a[:12000]*=np.linspace(0,1,12000)[:,None]
  a[-48000:]*=np.linspace(1,0,48000)[:,None]
  with open('Content/FirstContact/'+name+'.film','wb') as out:
   out.write(a.astype('<i2').tobytes())
   for j in range(count):
    # Recut the collection closeups into a faceoff for the opening.
    i=start+j if start or j<264 else 384+j-264
    with Image.open(P/'finished'/f'{i:04}.jpg') as im:
     im.draft('RGB',(1920,1080))
     sheet=im.resize((1280,720),Image.Resampling.LANCZOS)
     stream=io.BytesIO()
     sheet.save(stream,'JPEG',quality=91)
     data=stream.getvalue()
     out.write(struct.pack('<i',len(data))+data)
 print(name,flush=True)

