from pathlib import Path
import json,cv2,collections,hashlib,shutil,numpy as np
r=Path('D:/NoLimit-training/robrun-v1');sets=json.loads((r/'keyframes.json').read_text());records=[]
def add(vid,t,*people,split='train'):
 j=sets[vid].index(t)%4;dx=j%2*960;dy=j//2*552+12;labels=[]
 for body,head in people:
  for c,box in [(0,body),(1,head)]:
   if box is None:continue
   a,b,x,y=box;bounds=[(a-dx)*2,(b-dy)*2,(x-dx)*2,(y-dy)*2]
   assert 0<=bounds[0]<bounds[2]<=1920 and 0<=bounds[1]<bounds[3]<=1080,(vid,t,bounds)
   labels.append({'class_id':c,'xyxy':bounds})
 assert labels
 records.append({'video_id':vid,'second':t,'split':split,'image':str(r/'keyframes'/f'{vid}_{t:04}.jpg'),'review':'assistant_visual_seed','labels':labels})
a='XUkHeaAgMyo';b='-YcxwiYerZc'
# Entire night location is held out; adjacent scenes are never randomly split.
add(a,124,([1418,910,1630,997],[1420,927,1451,954]),([1424,826,1498,864],[1433,828,1453,842]),split='test')
add(a,126,([166,152,348,231],[175,199,210,224]),([423,274,549,379],[427,296,465,326]),split='test')
add(a,194,([629,677,728,850],[654,677,697,720]))
add(a,196,([1215,564,1680,1090],None),([960,564,1229,1065],None))
add(a,198,([310,265,563,552],[392,266,445,330]),([70,246,230,552],[114,246,185,309]),([253,253,280,276],[265,255,276,267]))
add(a,200,([1302,285,1498,523],[1327,285,1378,330]),([960,280,1271,552],[1110,281,1215,350]))
add(a,202,([229,761,775,1104],[410,765,541,898]),([0,805,208,1104],[25,809,97,865]),([408,858,430,878],[416,858,426,866]))
add(a,358,([677,398,960,552],[792,398,860,450]))
add(a,362,([1336,286,1459,446],[1394,286,1449,331]))
add(a,366,([476,790,510,859],[483,789,499,805]))
add(a,414,([1524,261,1583,284],[1527,266,1542,279]))
add(a,496,([682,739,729,796],[701,740,716,754]),([650,766,673,800],None),split='test')
add(a,814,([475,722,523,757],[496,725,513,739]),split='test')
add(a,822,([568,187,693,259],[620,186,653,212]),([145,209,245,295],[207,210,239,239]),split='test')
add(b,150,([1728,239,1758,288],[1735,239,1748,250]))
add(b,434,([505,265,514,283],[506,265,512,272]))
add(b,586,([1621,187,1640,207],[1628,188,1637,196]))
add(b,624,([103,782,149,820],[125,782,138,795]),([152,777,185,810],[161,778,173,790]),([203,769,234,795],[212,769,225,781]))
add(b,628,([474,202,569,448],[504,202,534,236]))
add(b,630,([1392,246,1440,308],[1415,245,1432,262]),([1438,263,1525,335],[1505,263,1522,280]))
add(b,632,([373,731,565,1104],[413,731,479,805]))
add(b,634,([960,789,1162,952],[960,791,982,819]))
add(b,822,([1590,920,1665,1003],[1640,966,1662,990]),([1530,786,1553,810],[1535,787,1547,799]))
add(b,826,([431,253,540,364],[512,305,539,331]))
# Separate coast encounter reserved for model selection, including a crouched policeman.
add(b,892,([1647,340,1809,422],[1662,342,1701,373]),split='val')
add(b,894,([439,798,535,914],[495,800,516,823]),split='val')
add(b,990,([1431,246,1456,291],[1437,247,1449,259]),([1527,287,1557,313],[1541,296,1556,310]))
manifest={'sources':[], 'classes':{'0':'body','1':'head'},'review':'Assistant visual annotations, no independent human validation. Partial visible bodies annotated; hidden heads never extrapolated. Own foreground avatar excluded.','split_policy':'Original temporal splits retained; new coast 892-894s validation; entire new night corridor test; all new frames contain visible external characters.','frames':records}
for vid in sets:
 with (r/'source'/f'{vid}.mp4').open('rb') as f:sha=hashlib.file_digest(f,'sha256').hexdigest()
 manifest['sources'].append({'id':vid,'url':'https://www.youtube.com/watch?v='+vid,'sha256':sha})
(r/'annotations-additions.json').write_text(json.dumps(manifest,indent=2))
original=json.loads(Path('D:/NoLimit-training/robrun/annotations.json').read_text())
counts=collections.defaultdict(collections.Counter)
all_frames=[dict(x,video_id='2MccYHBwsC8') for x in original['frames']]+records
seen=set()
for f in all_frames:
 key=(f['video_id'],f['second']);assert key not in seen;seen.add(key)
 split=f['split'];name=f"{f['video_id']}_{f['second']:07.2f}".replace('.','_')
 for sub in ['images','labels']:(r/'dataset'/sub/split).mkdir(parents=True,exist_ok=True)
 shutil.copy2(f['image'],r/'dataset/images'/split/f'{name}.jpg');lines=[]
 for box in f['labels']:
  x1,y1,x2,y2=box['xyxy'];lines.append(f"{box['class_id']} {(x1+x2)/3840:.8f} {(y1+y2)/2160:.8f} {(x2-x1)/1920:.8f} {(y2-y1)/1080:.8f}");counts[split][str(box['class_id'])]+=1
 (r/'dataset/labels'/split/f'{name}.txt').write_text('\n'.join(lines)+ ('\n' if lines else ''))
 counts[split]['images']+=1;counts[split]['positive' if lines else 'negative']+=1
(r/'dataset/data.yaml').write_text('path: D:/NoLimit-training/robrun-v1/dataset\ntrain: images/train\nval: images/val\ntest: images/test\nnames:\n  0: body\n  1: head\n')
(r/'dataset/stats.json').write_text(json.dumps(counts,indent=2));print(json.dumps(counts,indent=2))
# Render every added annotation for coordinate QA.
for p in range((len(records)+5)//6):
 sheet=np.zeros((1134,1344,3),np.uint8)
 for j,f in enumerate(records[p*6:p*6+6]):
  im=cv2.imread(f['image'])
  for box in f['labels']:
   x1,y1,x2,y2=map(int,box['xyxy']);cv2.rectangle(im,(x1,y1),(x2,y2),(0,255,0) if box['class_id']==0 else (255,0,255),3)
  cv2.putText(im,f"{f['video_id']} {f['second']}",(12,55),0,1.4,(0,255,255),3)
  sheet[j//2*378:(j//2+1)*378,j%2*672:(j%2+1)*672]=cv2.resize(im,(672,378))
 cv2.imwrite(str(r/'review'/f'added-labels-{p}.jpg'),sheet)
