"""Dense short-track expansion of visually placed body/head seeds.

This is semi-automatic annotation, not independently verified ground truth.
Uncertain tracking stops the whole track; hidden anatomy is never invented.
"""
from pathlib import Path
import collections
import hashlib
import json
import shutil
import os
import importlib
import cv2
import numpy as np
_seeds=importlib.import_module(os.environ.get('NOLIMIT_SEEDS_MODULE','local_video_seeds'))
SEEDS,NEGATIVES,split=_seeds.SEEDS,_seeds.NEGATIVES,_seeds.split

VIDEO=Path(os.environ.get('NOLIMIT_TRAIN_VIDEO','C:/Users/faniz/Videos/2026-11-29 03-33-08 - pseudo retire.mp4'))
ROOT=Path(os.environ.get('NOLIMIT_RUN_ROOT','D:/NoLimit-training/robrun-v2'))
DATA=ROOT/'dataset'

def correlation(a,b):
    b=cv2.resize(b,(a.shape[1],a.shape[0]))
    x=a.astype(np.float32).ravel();y=b.astype(np.float32).ravel()
    x-=x.mean();y-=y.mean()
    return float(x@y/(np.linalg.norm(x)*np.linalg.norm(y)+1e-6))

def patch(gray,box):
    x1,y1,x2,y2=np.rint(box).astype(int)
    return gray[max(0,y1):min(360,y2),max(0,x1):min(640,x2)]

def follow(previous,current,box,anchor,is_head):
    x1,y1,x2,y2=box;w=x2-x1;h=y2-y1
    if min(w,h)<4:return None
    mask=np.zeros_like(previous)
    cv2.rectangle(mask,(int(x1),int(y1)),(int(x2),int(y2)),255,-1)
    points=cv2.goodFeaturesToTrack(previous,80,.015,2,mask=mask,blockSize=3)
    candidate=None
    if points is not None and len(points)>=5:
        nxt,status,_=cv2.calcOpticalFlowPyrLK(previous,current,points,None,winSize=(19,19),maxLevel=3)
        back,rev,_=cv2.calcOpticalFlowPyrLK(current,previous,nxt,None,winSize=(19,19),maxLevel=3)
        good=(status.ravel()!=0)&(rev.ravel()!=0)&(np.linalg.norm(points-back,axis=2).ravel()<1.0)
        if good.sum()>=5:
            matrix,inliers=cv2.estimateAffinePartial2D(points[good],nxt[good],method=cv2.RANSAC,ransacReprojThreshold=1.5)
            if matrix is not None and inliers.mean()>=.65:
                scale=np.hypot(matrix[0,0],matrix[1,0])
                center=matrix@np.array([(x1+x2)/2,(y1+y2)/2,1.])
                if .93<=scale<=1.07 and np.linalg.norm(center-[(x1+x2)/2,(y1+y2)/2])<max(35,.75*np.hypot(w,h)):
                    candidate=np.array([center[0]-w*scale/2,center[1]-h*scale/2,center[0]+w*scale/2,center[1]+h*scale/2])
    if candidate is None:
        # Strict template fallback, particularly for small heads.
        template=patch(previous,box)
        margin=max(12,min(50,int(np.hypot(w,h)*.7)))
        left=max(0,int(x1)-margin);top=max(0,int(y1)-margin)
        search=current[top:min(360,int(y2)+margin),left:min(640,int(x2)+margin)]
        if min(template.shape)<4 or any(a<b for a,b in zip(search.shape,template.shape)):return None
        _,score,_,location=cv2.minMaxLoc(cv2.matchTemplate(search,template,cv2.TM_CCOEFF_NORMED))
        if not np.isfinite(score) or score<.78:return None
        nx=left+location[0];ny=top+location[1]
        candidate=np.array([nx,ny,nx+w,ny+h])
    if candidate[0]<0 or candidate[1]<0 or candidate[2]>640 or candidate[3]>360:return None
    proposed=patch(current,candidate)
    if min(proposed.shape)<3 or correlation(patch(previous,box),proposed)<(.5 if is_head else .3) or correlation(anchor,proposed)<(.4 if is_head else .25):return None
    return candidate

def redact(image,boxes):
    image=image.copy()
    # Opaque masks on known HUD/chat names; source video remains untouched.
    for x1,y1,x2,y2 in [(0,0,1280,35),(0,248,200,310),(0,570,430,615),(0,635,430,700),(1040,65,1280,120)]:
        image[y1:y2,x1:x2]=0
    if len(boxes)>1:
        x1,y1,x2,y2=boxes[1]*2
        left=max(0,int((x1+x2)/2-100));right=min(1280,left+200)
        image[max(35,int(y1)-45):max(35,int(y1)-3),left:right]=0
    return image

def save(image,boxes,stem,subset,crop=False):
    h,w=image.shape[:2]
    lines=[]
    for cls,box in enumerate(boxes):
        x1,y1,x2,y2=box
        assert 0<=x1<x2<=w and 0<=y1<y2<=h,(stem,box,w,h)
        lines.append(f'{cls} {(x1+x2)/2/w:.7f} {(y1+y2)/2/h:.7f} {(x2-x1)/w:.7f} {(y2-y1)/h:.7f}')
    cv2.imwrite(str(DATA/'images'/subset/f'{stem}.jpg'),image,[cv2.IMWRITE_JPEG_QUALITY,94])
    (DATA/'labels'/subset/f'{stem}.txt').write_text('\n'.join(lines)+'\n' if lines else '')

def main():
    if DATA.exists():raise RuntimeError('Refusing to mix with an existing dataset')
    old=Path(os.environ.get('NOLIMIT_BASE_DATASET','D:/NoLimit-training/robrun-v1/dataset'))
    for subset in ['train','val','test']:
        for kind in ['images','labels']:
            destination=DATA/kind/subset;destination.mkdir(parents=True)
            for source in (old/kind/subset).iterdir():
                if source.suffix.lower() in ('.jpg','.png','.txt'):shutil.copy2(source,destination/source.name)
    capture=cv2.VideoCapture(str(VIDEO));fps=capture.get(cv2.CAP_PROP_FPS)
    assert int(capture.get(3))==1280 and int(capture.get(4))==720
    records=[];qa=[];seen=set();counts=collections.Counter()
    prefix=hashlib.sha256(str(VIDEO.resolve()).encode('utf8')).hexdigest()[:8]
    for seed_number,(second,body,head) in enumerate(SEEDS):
        center=round(second*fps);radius=min(90,max(1,int(os.environ.get('NOLIMIT_TRACK_RADIUS','24'))))
        capture.set(cv2.CAP_PROP_POS_FRAMES,max(0,center-radius))
        images={}
        for frame_number in range(max(0,center-radius),center+radius+1):
            ok,image=capture.read()
            if not ok:break
            images[frame_number]=image
        initial=[np.array(body,dtype=float),np.array(head,dtype=float)]
        gray=lambda f:cv2.cvtColor(cv2.resize(f,(640,360)),cv2.COLOR_BGR2GRAY)
        if center not in images:raise RuntimeError(f'Missing seed {second}')
        anchor_gray=gray(images[center]);anchors=[patch(anchor_gray,b).copy() for b in initial]
        accepted={center:initial}
        for direction in [-1,1]:
            previous=anchor_gray;boxes=initial
            for step in range(1,radius+1):
                index=center+direction*step
                if index not in images:break
                current=gray(images[index]);next_boxes=[follow(previous,current,b,a,cls==1) for cls,(b,a) in enumerate(zip(boxes,anchors))]
                if any(b is None for b in next_boxes):break
                b,h=next_boxes
                if not (b[0]-3<=h[0]<h[2]<=b[2]+3 and b[1]-3<=h[1]<h[3]<=b[3]+3):break
                accepted[index]=next_boxes;previous=current;boxes=next_boxes
        subset=split(second)
        for index,boxes in sorted(accepted.items()):
            if index in seen:continue
            seen.add(index)
            stem=f'{prefix}_local_{index:06d}';image=redact(images[index],boxes);scaled=[b*2 for b in boxes]
            save(image,scaled,stem,subset)
            counts[subset]+=1
            records.append({'frame':index,'second':index/fps,'seed_second':second,'split':subset,
                            'review':'assistant_visual_seed' if index==center else 'short_track_unreviewed',
                            'boxes':[b.tolist() for b in scaled]})
            # Additional training view for small heads; not counted as another source frame.
            if subset=='train' and index%6==0:
                b=scaled[0];side=min(720,max(384,int(max(b[2]-b[0],b[3]-b[1])*2)))
                left=max(0,min(1280-side,int((b[0]+b[2]-side)/2)))
                top=max(0,min(720-side,int((b[1]+b[3]-side)/2)))
                crop=image[top:top+side,left:left+side]
                clipped=[np.array([max(0,z[0]-left),max(0,z[1]-top),min(side,z[2]-left),min(side,z[3]-top)]) for z in scaled]
                if all(z[2]>z[0] and z[3]>z[1] for z in clipped):
                    save(crop,clipped,stem+'_zoom',subset);counts['zoom_views']+=1
        # Show the farthest accepted track frame alongside every seed for review.
        for index in [center,max(accepted,key=lambda i:abs(i-center))]:
            f=cv2.resize(redact(images[index],accepted[index]),(640,360))
            for cls,box in enumerate(accepted[index]):
                x1,y1,x2,y2=np.rint(box).astype(int);cv2.rectangle(f,(x1,y1),(x2,y2),(0,255,0) if cls==0 else (255,80,255),1)
            cv2.putText(f,f'{second}s -> {index/fps:.2f}s',(8,24),cv2.FONT_HERSHEY_SIMPLEX,.6,(0,255,255),1)
            qa.append(f)
        print(f'Seed {seed_number+1}/{len(SEEDS)}: {second}s, {len(accepted)} accepted',flush=True)
    for second in NEGATIVES:
        capture.set(cv2.CAP_PROP_POS_MSEC,second*1000);ok,image=capture.read()
        if ok:save(redact(image,[]),[],f'{prefix}_negative_{second:04d}',split(second));counts['negative']+=1
    capture.release()
    (DATA/'data.yaml').write_text(f'path: {DATA.as_posix()}\ntrain: images/train\nval: images/val\ntest: images/test\nnames:\n  0: body\n  1: head\n')
    for i in range(0,len(qa),16):
        group=qa[i:i+16];group += [np.zeros_like(group[0])]*(16-len(group))
        cv2.imwrite(str(ROOT/f'qa-{i//16}.jpg'),np.vstack([np.hstack(group[j:j+4]) for j in range(0,16,4)]))
    result={'video':str(VIDEO),'base_dataset':str(old),'sha256':hashlib.file_digest(VIDEO.open('rb'),'sha256').hexdigest(),
            'seeds':len(SEEDS),'counts':dict(counts),'unique_local_frames':len(records),
            'limitation':'Assistant seeds plus conservative short tracking. No independent human review; adjacent frames are correlated. Hidden occupants excluded.',
            'frames':records}
    (ROOT/'annotations.json').write_text(json.dumps(result,indent=2))
    print(json.dumps({k:v for k,v in result.items() if k!='frames'},indent=2))
if __name__=='__main__':main()
