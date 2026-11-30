"""Recreate the reviewed YOLO dataset from its source video and annotation manifest."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


def audit(manifest: dict) -> None:
    seen: set[float] = set()
    for frame in manifest['frames']:
        second = frame['second']
        if second in seen or second < 25:
            raise ValueError(f'Duplicate timestamp or excluded intro: {second}')
        seen.add(second)
        expected = 'val' if 330 <= second <= 420 else 'test' if 740 <= second <= 800 else 'train'
        if frame['split'] != expected:
            raise ValueError(f'Temporal split mismatch: {second}')
        for box in frame['labels']:
            x1, y1, x2, y2 = box['xyxy']
            if box['class_id'] not in (0, 1) or not (0 <= x1 < x2 <= 1920 and 0 <= y1 < y2 <= 1080):
                raise ValueError(f'Invalid box at {second}: {box}')
    for split in ('train', 'val', 'test'):
        labels = [b['class_id'] for f in manifest['frames'] if f['split'] == split for b in f['labels']]
        if not {0, 1}.issubset(labels):
            raise ValueError(f'Missing class in {split}')


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument('--manifest', type=Path, default=Path(__file__).with_name('annotations.json'))
    parser.add_argument('--video', type=Path, default=Path('D:/NoLimit-training/robrun/source/robrun.mp4'))
    parser.add_argument('--output', type=Path, default=Path('D:/NoLimit-training/robrun/dataset-rebuilt'))
    parser.add_argument('--check-only', action='store_true')
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding='utf8'))
    audit(manifest)
    if args.check_only:
        print(f"Annotation audit passed: {len(manifest['frames'])} frames; disjoint temporal splits.")
        return
    if args.output.exists() and any(args.output.iterdir()):
        raise ValueError('Output must be empty; choose a new folder to avoid mixing datasets.')
    with args.video.open('rb') as source:
        if hashlib.file_digest(source, 'sha256').hexdigest() != manifest['source_sha256']:
            raise ValueError('Source video hash mismatch: timestamps no longer trustworthy.')
    import cv2
    capture = cv2.VideoCapture(str(args.video))
    try:
        for frame in manifest['frames']:
            split = frame['split']
            name = f"t{frame['second']:09.3f}".replace('.', '_')
            images = args.output / 'images' / split
            labels = args.output / 'labels' / split
            images.mkdir(parents=True, exist_ok=True)
            labels.mkdir(parents=True, exist_ok=True)
            capture.set(cv2.CAP_PROP_POS_MSEC, frame['second'] * 1000)
            ok, image = capture.read()
            if not ok or image.shape[:2] != (1080, 1920):
                raise ValueError(f"Invalid source frame at {frame['second']}")
            if not cv2.imwrite(str(images / (name + '.jpg')), image, [cv2.IMWRITE_JPEG_QUALITY, 96]):
                raise OSError('Cannot write frame')
            lines = []
            for box in frame['labels']:
                x1, y1, x2, y2 = box['xyxy']
                lines.append(f"{box['class_id']} {(x1+x2)/3840:.8f} {(y1+y2)/2160:.8f} {(x2-x1)/1920:.8f} {(y2-y1)/1080:.8f}")
            (labels / (name + '.txt')).write_text('\n'.join(lines) + ('\n' if lines else ''), encoding='ascii')
    finally:
        capture.release()
    # JSON-quoted absolute path is also a valid YAML scalar.
    (args.output / 'data.yaml').write_text(
        f'path: {json.dumps(args.output.resolve().as_posix())}\n'
        'train: images/train\nval: images/val\ntest: images/test\nnames:\n  0: body\n  1: head\n', encoding='utf8')
    print(f'Dataset ready: {args.output}')


if __name__ == '__main__':
    main()
