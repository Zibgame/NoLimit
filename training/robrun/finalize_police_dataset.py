"""Freeze reviewed Studio labels into the new run and verify dataset integrity."""
from pathlib import Path
import json,hashlib,shutil,sys
import cv2,numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prepare_local_video import redact

def main():
 root=Path('D:/NoLimit-training/robrun-v3');data=root/'dataset';base=Path('D:/NoLimit-training/robrun-v2/dataset')
 # Every previous image must survive intact; clip-relative filenames cannot collide.
 checked=0
 for source in (base/'images').glob('*/*'):
  target=data/'images'/source.relative_to(base/'images')
  assert target.is_file() and source.read_bytes()==target.read_bytes(),f'Base image changed: {source}'
  checked+=1
 studio=Path('D:/NoLimit-training/studio-data/projects/91780a67b3f44e9c')
 project=json.loads((studio/'project.json').read_text(encoding='utf8'))
 previous=json.loads(Path('D:/NoLimit-training/robrun-v2/annotations.json').read_text())
 frames={f['frame']:f for f in previous['frames']};added=0;corrected=0;human=[]
 for image in project['images']:
  if not image['reviewed'] or image.get('second') is None or image['second']>=200:continue
  if Path(image['source']).name!='2026-11-29 03-33-08 - pseudo retire.mp4':continue
  frame_number=round(image['second']*30);old=frames.get(frame_number)
  if old and old['split']!='train':continue
  stem=f'local_{frame_number:06d}' if old else 'human_'+image['id']
  if not old:
   source=studio/'images'/f"{image['id']}.jpg";f=cv2.imdecode(np.fromfile(source,dtype=np.uint8),cv2.IMREAD_COLOR)
   body=next((b for b in image['boxes'] if b['class_id']==0),None)
   head=next((b for b in image['boxes'] if b['class_id']==1),None)
   boxes=[]
   if body and head:
    for b in [body,head]:boxes.append(np.array([b['x'],b['y'],b['x']+b['w'],b['y']+b['h']])/2)
   f=redact(f,boxes);cv2.imwrite(str(data/'images/train'/f'{stem}.jpg'),f);added+=1
  else:corrected+=1
  lines=[]
  for b in image['boxes']:
   w=image['width'];h=image['height']
   lines.append(f"{b['class_id']} {(b['x']+b['w']/2)/w:.8f} {(b['y']+b['h']/2)/h:.8f} {b['w']/w:.8f} {b['h']/h:.8f}")
  (data/'labels/train'/f'{stem}.txt').write_text('\n'.join(lines),encoding='utf8')
  human.append(dict(image_id=image['id'],second=image['second'],reviewed=True,replaces_assistant=bool(old)))
 counts={};objects={}
 for subset in ['train','val','test']:
  images={p.stem for p in (data/'images'/subset).glob('*.jpg')};labels={p.stem for p in (data/'labels'/subset).glob('*.txt')}
  assert images==labels,(subset,'Missing labels/images');counts[subset]=len(images);objects[subset]=[0,0]
  for name in labels:
   for line in (data/'labels'/subset/f'{name}.txt').read_text().splitlines():
    c,x,y,w,h=map(float,line.split());assert c in (0,1) and all(np.isfinite(v) for v in (x,y,w,h)) and 0<=x<=1 and 0<=y<=1 and 0<w<=1 and 0<h<=1
    objects[subset][int(c)]+=1
 report=dict(base_images_verified=checked,studio_added=added,studio_corrected=corrected,counts=counts,objects=objects,human=human)
 (root/'dataset-check.json').write_text(json.dumps(report,indent=2))
 print(json.dumps({k:v for k,v in report.items() if k!='human'},indent=2))
if __name__=='__main__':main()
