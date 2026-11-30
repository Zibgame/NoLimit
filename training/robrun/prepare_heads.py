"""Head-focused training views, strictly derived from the training split only."""
import json
from collections import Counter
from pathlib import Path
import shutil
import cv2
import numpy as np

SOURCE=Path('D:/NoLimit-training/robrun-v4-local/dataset')
ROOT=Path('D:/NoLimit-training/robrun-v5-heads')

def read_labels(path,w,h):
    result=[]
    for line in path.read_text().splitlines():
        if not line.strip():continue
        c,x,y,bw,bh=map(float,line.split())
        result.append((int(c),[(x-bw/2)*w,(y-bh/2)*h,(x+bw/2)*w,(y+bh/2)*h]))
    return result

def intersect(a,b):
    return max(0,min(a[2],b[2])-max(a[0],b[0]))*max(0,min(a[3],b[3])-max(a[1],b[1]))

def main():
    dataset=ROOT/'dataset'
    if (ROOT/'dataset-report.json').exists():
        raise RuntimeError('Dataset already prepared; refusing to mix repeated generations.')
    counts=Counter();manifest=[];review=[]
    for split in ('train','val','test'):
        for kind in ('images','labels'):(dataset/kind/split).mkdir(parents=True,exist_ok=True)
        for image in sorted((SOURCE/'images'/split).glob('*.jpg')):
            label=SOURCE/'labels'/split/(image.stem+'.txt')
            shutil.copy2(image,dataset/'images'/split/image.name)
            shutil.copy2(label,dataset/'labels'/split/label.name)
            counts[split]+=1
            # Avoid crops of crops, and preserve validation/test exactly as-is.
            if split!='train' or '_zoom' in image.stem:continue
            frame=cv2.imread(str(image));h,w=frame.shape[:2]
            labels=read_labels(label,w,h)
            for index,(cls,head) in enumerate(labels):
                if cls!=1 or min(head[2]-head[0],head[3]-head[1])<6 or max(head[2]-head[0],head[3]-head[1])>48:continue
                cx,cy=(head[0]+head[2])/2,(head[1]+head[3])/2
                bodies=[b for c,b in labels if c==0 and b[0]<=cx<=b[2] and b[1]-8<=cy<=b[3]]
                if not bodies:continue
                body=min(bodies,key=lambda b:(b[2]-b[0])*(b[3]-b[1]))
                side=round(max(160,max(body[2]-body[0],body[3]-body[1])*1.35))
                if side>640 or side>min(w,h):continue
                x=round(max(0,min(w-side,(body[0]+body[2])/2-side/2)))
                y=round(max(0,min(h-side,(body[1]+body[3])/2-side/2)))
                crop=[x,y,x+side,y+side]
                # Cropping the POV avatar changes its camera-role context.
                # Use only close-ups where that avatar is entirely absent.
                if any(c==2 and intersect(b,crop)>0 for c,b in labels):continue
                if not (x<=head[0] and head[2]<=x+side and y<=head[1] and head[3]<=y+side):continue
                output=[]
                for c,b in labels:
                    x1,y1,x2,y2=max(x,b[0]),max(y,b[1]),min(x+side,b[2]),min(y+side,b[3])
                    if x2-x1<3 or y2-y1<3:continue
                    output.append(f'{c} {((x1+x2)/2-x)/side:.7f} {((y1+y2)/2-y)/side:.7f} {(x2-x1)/side:.7f} {(y2-y1)/side:.7f}')
                name=f'{image.stem}_headfocus_{index}'
                view=frame[y:y+side,x:x+side]
                cv2.imwrite(str(dataset/'images/train'/f'{name}.jpg'),view,[cv2.IMWRITE_JPEG_QUALITY,95])
                (dataset/'labels/train'/f'{name}.txt').write_text('\n'.join(output)+'\n')
                counts['head_closeups']+=1;counts['train']+=1
                manifest.append({'image':name+'.jpg','source':str(image),'crop':crop,'head':head,'derived_view':True})
                if len(review)<32:
                    display=view.copy()
                    cv2.rectangle(display,(round(head[0]-x),round(head[1]-y)),(round(head[2]-x),round(head[3]-y)),(0,255,0),2)
                    review.append(cv2.resize(display,(160,160)))
    sheet=np.zeros((4*160,8*160,3),np.uint8)
    for i,view in enumerate(review):sheet[i//8*160:(i//8+1)*160,i%8*160:(i%8+1)*160]=view
    cv2.imwrite(str(ROOT/'heads-review.jpg'),sheet)
    (dataset/'data.yaml').write_text(f'path: {dataset.as_posix()}\ntrain: images/train\nval: images/val\ntest: images/test\nnames:\n  0: body\n  1: head\n  2: local_player\n')
    report={'images':dict(counts),'unique_training_source_frames':813,
        'note':'Close-ups are derived views, not additional independent frames. All original labels retained; no synthetic or hidden heads.',
        'validation_test':'Unmodified v4 temporal holdouts. Separate role holdout recording remains excluded.',
        'annotation_limit':'Existing semi-automatic labels, not fully human-reviewed.', 'closeups':manifest}
    (ROOT/'dataset-report.json').write_text(json.dumps(report,indent=2))
    print(json.dumps({k:v for k,v in report.items() if k!='closeups'},indent=2))

if __name__=='__main__':main()
