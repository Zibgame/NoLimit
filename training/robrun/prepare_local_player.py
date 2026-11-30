"""Build a separate, auditable 3-class dataset; never mutate previous labels."""
import json
import shutil
from collections import Counter
from pathlib import Path
import cv2
from local_player_holdout import VIDEO, FRAMES

ROOT = Path('D:/NoLimit-training/robrun-v4-local')

def main():
    records = json.loads((ROOT / 'self-proposals.json').read_text())
    audit, counts, objects = [], Counter(), Counter()
    for index, record in enumerate(records):
        image = Path(record['image'])
        box = record['self_box']
        # Arrest animation: foreground teacher box is the arresting officer.
        if index == 924:
            audit.append({'image': str(image), 'action': 'excluded ambiguous arrest animation'})
            continue
        if index == 1136:
            # Reviewed at 640x360: teacher selected the friend facing the camera.
            box = [308, 302, 554, 720]
        labels = image.parent.parent.parent / 'labels' / record['split'] / (image.stem + '.txt')
        lines = labels.read_text().strip().splitlines() if labels.exists() else []
        if box is None and '_zoom' not in image.stem:
            audit.append({'image': str(image), 'action': 'excluded missing/uncertain local label'})
            continue
        w, h = record['shape']
        kept = []
        for line in lines:
            cls, cx, cy, bw, bh = map(float, line.split())
            # These two original images mislabeled the POV officer as body/head.
            if index in (925, 927) and box[0] <= cx*w <= box[2] and box[1] <= cy*h <= box[3]:
                audit.append({'image': str(image), 'action': 'removed reviewed POV body/head label', 'label': line})
                continue
            kept.append(line)
            objects[f"{record['split']}:{int(cls)}"] += 1
        if box:
            x1, y1, x2, y2 = box
            kept.append(f'2 {(x1+x2)/2/w:.7f} {(y1+y2)/2/h:.7f} {(x2-x1)/w:.7f} {(y2-y1)/h:.7f}')
            objects[f"{record['split']}:2"] += 1
        for kind in ('images', 'labels'):
            (ROOT / 'dataset' / kind / record['split']).mkdir(parents=True, exist_ok=True)
        shutil.copy2(image, ROOT / 'dataset/images' / record['split'] / image.name)
        (ROOT / 'dataset/labels' / record['split'] / (image.stem+'.txt')).write_text('\n'.join(kept)+'\n')
        counts[record['split']] += 1
    (ROOT/'dataset/data.yaml').write_text(f'path: {ROOT.as_posix()}/dataset\ntrain: images/train\nval: images/val\ntest: images/test\nnames:\n  0: body\n  1: head\n  2: local_player\n')
    holdout = ROOT/'role_holdout'
    holdout.mkdir(exist_ok=True)
    capture = cv2.VideoCapture(VIDEO)
    gold = []
    for seconds, own, others in FRAMES:
        capture.set(cv2.CAP_PROP_POS_MSEC, seconds*1000)
        ok, frame = capture.read()
        if not ok:
            raise RuntimeError(f'Cannot read holdout frame {seconds}')
        h, w = frame.shape[:2]
        # Hide HUD names without obscuring labeled people.
        frame[:35] = 0
        path = holdout/f'{seconds:02d}.jpg'
        cv2.imwrite(str(path), frame)
        scale = lambda b: [v*(w/640 if i%2==0 else h/360) for i,v in enumerate(b)]
        gold.append({'image': str(path), 'second': seconds, 'local_player': scale(own), 'other_bodies': [scale(b) for b in others]})
    capture.release()
    (holdout/'labels.json').write_text(json.dumps(gold, indent=2))
    report = {'images': dict(counts), 'objects': dict(objects), 'holdout_frames': len(gold),
              'source': 'v3 existing video frames; original temporal splits retained; last 39s recording held out entirely',
              'annotation': 'COCO teacher + POV geometry, sampled visual review and explicit corrections; not fully human-verified',
              'limitations': 'Role, not identity. Similar clothing, camera changes and overlapping people remain difficult. Holdout is role-only, not complete head/body ground truth.',
              'excluded_and_corrected': audit}
    (ROOT/'dataset-report.json').write_text(json.dumps(report, indent=2))
    print(json.dumps({k:v for k,v in report.items() if k!='excluded_and_corrected'}, indent=2))

if __name__ == '__main__':
    main()
