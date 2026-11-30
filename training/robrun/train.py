"""Offline training only; NoLimit.exe continues to require no Python runtime."""
from __future__ import annotations

import argparse
import json
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument('--data', type=Path, default=Path('D:/NoLimit-training/robrun/dataset/data.yaml'))
    parser.add_argument('--weights', default='yolov8n.pt')
    parser.add_argument('--project', default='D:/NoLimit-training/robrun/runs')
    parser.add_argument('--name', default='body-head-v0')
    parser.add_argument('--epochs', type=int, default=60)
    parser.add_argument('--imgsz', type=int, default=960)
    parser.add_argument('--batch', type=int, default=2)
    parser.add_argument('--freeze', type=int, default=5)
    parser.add_argument('--resume', type=Path)
    parser.add_argument('--workers', type=int, default=0)
    parser.add_argument('--cache', choices=['none', 'ram', 'disk'], default='none')
    parser.add_argument('--boost', action='store_true')
    parser.add_argument('--local-player', action='store_true', help='Camera-role training: preserve left/right and full-frame context.')
    parser.add_argument('--lr0', type=float, help='Optional learning rate for a subsequent fine-tuning stage.')
    parser.add_argument('--patience', type=int, default=25)
    args = parser.parse_args()
    import torch
    from ultralytics import YOLO
    from ultralytics.models.yolo.detect import DetectionTrainer

    class ResumeTrainer(DetectionTrainer):
        def check_resume(self, overrides):
            super().check_resume(overrides)
            # Ultralytics normally restores these from the checkpoint and
            # silently ignores new values. Apply only execution settings.
            if self.resume:
                for key in ('workers', 'cache', 'deterministic'):
                    if key in overrides:
                        setattr(self.args, key, overrides[key])

    if not torch.cuda.is_available():
        raise RuntimeError('CUDA unavailable; refusing accidental slow CPU training.')
    torch.set_num_threads(4)
    if args.boost:
        # Bound allocator use, retaining VRAM for desktop/video applications.
        torch.cuda.set_per_process_memory_fraction(0.70, 0)
        torch.backends.cudnn.benchmark = True
    execution = dict(workers=args.workers,
                     cache=False if args.cache == 'none' else args.cache,
                     deterministic=not args.boost)
    if args.resume:
        model = YOLO(str(args.resume))
        model.train(trainer=ResumeTrainer, resume=True, device=0,
                    batch=args.batch, **execution)
    else:
        model = YOLO(args.weights)
        model.train(
            data=str(args.data.resolve()), epochs=args.epochs, imgsz=args.imgsz,
            batch=args.batch, device=0, project=args.project,
            name=args.name, seed=42, optimizer='AdamW', **execution,
            lr0=args.lr0 if args.lr0 is not None else (0.0005 if args.local_player else 0.001),
            lrf=0.1, patience=args.patience, freeze=args.freeze, amp=False,
            plots=True, save=True, save_period=10,
            mosaic=0.0 if args.local_player else 0.5, close_mosaic=10, mixup=0.0, copy_paste=0.0,
            degrees=0.0, translate=0.02 if args.local_player else 0.05,
            scale=0.1 if args.local_player else 0.3, fliplr=0.0 if args.local_player else 0.5,
            hsv_h=0.015, hsv_s=0.4, hsv_v=0.3,
        )
    best = Path(model.trainer.best)
    trained = YOLO(str(best))
    val = trained.val(data=str(args.data), split='val', imgsz=args.imgsz,
                      batch=1, device=0, workers=0, plots=True,
                      project=args.project, name=args.name + '-validation')
    test = trained.val(data=str(args.data), split='test', imgsz=args.imgsz,
                       batch=1, device=0, workers=0, plots=True,
                       project=args.project, name=args.name + '-test')
    exported = trained.export(format='onnx', imgsz=args.imgsz, batch=1,
                              dynamic=False, simplify=False, opset=17,
                              half=False, nms=False, device='cpu')
    if args.local_player:
        if trained.names != {0: 'body', 1: 'head', 2: 'local_player'}:
            raise RuntimeError('Unexpected local-player class contract')
        import onnx
        exported_model = onnx.load(exported)
        entry = exported_model.metadata_props.add()
        entry.key, entry.value = 'nolimit.ignore_class', '2'
        onnx.checker.check_model(exported_model)
        onnx.save(exported_model, exported)
    result = {'checkpoint': str(best), 'onnx': str(exported),
              'classes': trained.names, 'validation': val.results_dict,
              'test': test.results_dict,
              'test_per_class': [{'class_id': int(c), 'precision': float(p), 'recall': float(r),
                                  'ap50': float(a50), 'ap50_95': float(a)}
                                 for c, p, r, a50, a in zip(test.box.ap_class_index, test.box.p, test.box.r, test.box.ap50, test.box.ap)],
              'limitation': 'Small dataset with assistant seed annotations; no independent human review. Temporal holdouts do not certify reliability.'}
    (best.parent.parent / 'evaluation.json').write_text(json.dumps(result, indent=2), encoding='utf8')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
