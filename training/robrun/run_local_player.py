"""Detached training supervisor with held-out role checks and guarded publication."""
import csv
import argparse
import html
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import traceback
import msvcrt

ROOT = Path('D:/NoLimit-training/robrun-v4-local')
PROJECT = Path(__file__).resolve().parents[2]
RUN = ROOT/'runs/body-head-local-player'

def state(phase, message, **details):
    report = {'phase': phase, 'message': message, 'updated': time.strftime('%Y-%m-%d %H:%M:%S'), **details}
    temp = ROOT/'status.tmp'
    temp.write_text(json.dumps(report, indent=2), encoding='utf8')
    os.replace(temp, ROOT/'status.json')
    page=ROOT/'progression.tmp'
    page.write_text('<!doctype html><meta charset="utf-8"><meta http-equiv="refresh" content="10">'
        '<title>NoLimit — joueur local</title><style>body{background:#101018;color:#eee;font:18px system-ui;max-width:900px;margin:60px auto}pre{white-space:pre-wrap;color:#b9adff}</style>'
        '<h1>Robrun · corps, tête et joueur local</h1><p>'+html.escape(message)+'</p><pre>'+html.escape(json.dumps(report, indent=2, ensure_ascii=False))+'</pre>', encoding='utf8')
    os.replace(page,ROOT/'progression.html')

def iou(a, b):
    area = max(0,min(a[2],b[2])-max(a[0],b[0]))*max(0,min(a[3],b[3])-max(a[1],b[1]))
    return area/max(1,(a[2]-a[0])*(a[3]-a[1])+(b[2]-b[0])*(b[3]-b[1])-area)

def evaluate(version='0.4',head_source=None):
    import torch
    from ultralytics import YOLO
    torch.set_num_threads(4)
    torch.cuda.set_per_process_memory_fraction(.7)
    candidate = RUN/'weights/best.pt'
    exported = RUN/'weights/best.onnx'
    baseline, trained = YOLO(str(ROOT/'baseline/robrun.pt')), YOLO(str(candidate))
    common = {}; detailed={}
    models=[('baseline',baseline),('candidate',trained)]
    if head_source is not None:models.append(('previous_stage',YOLO(str(head_source))))
    for name, model in models:
        common[name] = {}
        detailed[name]={}
        for split in ('val','test'):
            result = model.val(data='D:/NoLimit-training/robrun-v3/dataset/data.yaml',
                split=split, classes=[0,1], imgsz=960, batch=1, device=0, workers=0,
                project=str(ROOT/'comparison'), name=f'{name}-{split}', plots=False, verbose=False)
            common[name][split] = {str(int(c)): float(ap) for c,ap in zip(result.box.ap_class_index,result.box.ap50)}
            detailed[name][split]={str(int(c)):{'ap50':float(ap50),'ap50_95':float(ap),'precision':float(p),'recall':float(r)}
                for c,ap50,ap,p,r in zip(result.box.ap_class_index,result.box.ap50,result.box.ap,result.box.p,result.box.r)}
    gold = json.loads((ROOT/'role_holdout/labels.json').read_text())
    roles = {}
    for name, model in [('baseline', baseline), ('candidate', trained)]:
        self_hits = enemies = enemy_hits = false_ignores = 0
        for item in gold:
            pred = model.predict(item['image'], imgsz=960, conf=.35, device=0, half=False, verbose=False)[0]
            boxes = [(int(c),b.tolist()) for c,b in zip(pred.boxes.cls.cpu(),pred.boxes.xyxy.cpu())]
            self_hits += any(c==2 and iou(b,item['local_player'])>=.3 for c,b in boxes)
            for enemy in item['other_bodies']:
                enemies += 1
                enemy_hits += any(c==0 and iou(b,enemy)>=.3 for c,b in boxes)
                false_ignores += any(c==2 and iou(b,enemy)>=.3 for c,b in boxes)
        roles[name] = {'self_recall_iou30':self_hits/len(gold), 'other_body_recall_iou30':enemy_hits/max(1,enemies),
                       'other_bodies_wrongly_ignored':false_ignores, 'frames':len(gold), 'other_bodies':enemies}
    native = []
    executable = PROJECT/'out/build/mingw-release/NoLimitBenchmark.exe'
    for second in (8,26,34):
        report = ROOT/f'native-{second}.json'
        subprocess.run([str(executable),str(exported),str(ROOT/f'role_holdout/{second:02d}.jpg'),str(report),'v8','gpu','3'],
            cwd=executable.parent, check=True, creationflags=subprocess.CREATE_NO_WINDOW)
        data=json.loads(report.read_text())
        if any(b['class']==2 for b in data['boxes']):
            raise RuntimeError('Native engine failed to ignore local_player')
        native.append(data)
    retention = all(common['candidate'][s].get(str(c),0)>=common['baseline'][s].get(str(c),0)-.02
                    for s in ('val','test') for c in (0,1))
    role_ok = roles['candidate']['self_recall_iou30']>=.8 and roles['candidate']['other_bodies_wrongly_ignored']==0 and \
        roles['candidate']['other_body_recall_iou30']>=roles['baseline']['other_body_recall_iou30']-.1
    head_ok=True
    if head_source is not None:
        new=detailed['candidate'];old=detailed['previous_stage']
        head_ok=(new['val']['1']['ap50']>=old['val']['1']['ap50']+.01 and
                 new['val']['1']['ap50_95']>=old['val']['1']['ap50_95'] and
                 new['test']['1']['ap50']>=old['test']['1']['ap50']-.02)
    result = {'common_classes_ap50':common,'per_class_metrics':detailed,'role_holdout':roles,'native':native,
              'head_improvement_passed':head_ok,
              'retention_passed':retention,'role_passed':role_ok,'published':False,
              'limitation':'Assistant-reviewed small role holdout, semi-automatic training labels; does not certify general reliability.'}
    unchanged=hashlib.sha256((PROJECT/'models/robrun.onnx').read_bytes()).digest()==hashlib.sha256((ROOT/'baseline/robrun.onnx').read_bytes()).digest()
    result['previous_release_unchanged']=unchanged
    if retention and role_ok and head_ok and unchanged:
        # Preserve the exact previous release and update only this model entry.
        catalog_path=PROJECT/'models/catalog.json'
        shutil.copy2(catalog_path,ROOT/'baseline/catalog.json')
        catalog=json.loads(catalog_path.read_text(encoding='utf-8-sig'))
        entries=catalog if isinstance(catalog,list) else catalog['models']
        matching=[entry for entry in entries if entry.get('id')=='robrun-v1']
        if len(matching)!=1:
            raise RuntimeError('Expected exactly one Robrun entry; publication cancelled')
        for entry in matching:
            if entry.get('id')=='robrun-v1':
                entry['version']=version
                entry['description']='Corps, tête et joueur local ignoré (classe 2). '+('Passe spécialisée sur les petites têtes. ' if head_source is not None else '')+'Expérimental ; validation détaillée dans '+ROOT.name+'.'
                entry['sha256']=hashlib.sha256(exported.read_bytes()).hexdigest()
        for source,destination in [(candidate,PROJECT/'models/robrun.pt'),(exported,PROJECT/'models/robrun.onnx')]:
            tmp=destination.with_suffix(destination.suffix+'.tmp')
            shutil.copy2(source,tmp)
            os.replace(tmp,destination)
        temp_catalog=catalog_path.with_suffix('.json.tmp')
        temp_catalog.write_text(json.dumps(catalog,indent=2,ensure_ascii=False),encoding='utf8')
        os.replace(temp_catalog,catalog_path)
        result['published']=True
    (ROOT/'result.json').write_text(json.dumps(result,indent=2))
    return result

def completed_training():
    """Require the final trainer report and export, not merely epoch 100."""
    try:
        rows=list(csv.DictReader((RUN/'results.csv').open()))
        epoch=int(float({k.strip():v for k,v in rows[-1].items()}['epoch']))
        report=json.loads((RUN/'evaluation.json').read_text())
        return (epoch>=100 and report['classes']=={'0':'body','1':'head','2':'local_player'}
                and (RUN/'weights/best.pt').is_file()
                and (RUN/'weights/best.onnx').stat().st_size>0)
    except (OSError, ValueError, KeyError, IndexError):
        return False

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--attach',type=int,help='Observe the existing trainer without restarting it or changing its baseline.')
    parser.add_argument('--finalize',action='store_true',help='Validate an already completed run without retraining.')
    args=parser.parse_args()
    if args.finalize and args.attach:
        parser.error('--finalize and --attach are mutually exclusive')
    ROOT.mkdir(exist_ok=True)
    # Keep this file handle open: a second supervisor must not overwrite status,
    # baseline or run directory. The OS releases the lock on process exit.
    lock=(ROOT/'supervisor.lock').open('a+b')
    lock.seek(0);lock.write(b'0');lock.flush();lock.seek(0)
    msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
    (ROOT/'supervisor.pid').write_text(str(os.getpid()))
    (ROOT/'baseline').mkdir(exist_ok=True)
    if not args.attach and not args.finalize:
        if RUN.exists():
            raise RuntimeError('Training run already exists; refusing to overwrite the baseline or silently create a new run.')
        for suffix in ('pt','onnx'):
            shutil.copy2(PROJECT/f'models/robrun.{suffix}',ROOT/f'baseline/robrun.{suffix}')
    env=os.environ.copy()
    env.update(YOLO_CONFIG_DIR='D:/NoLimit-training/config', OMP_NUM_THREADS='4')
    command=[sys.executable,'-u',str(PROJECT/'training/robrun/train.py'),
        '--data',str(ROOT/'dataset/data.yaml'),'--weights',str(ROOT/'baseline/robrun.pt'),
        '--project',str(ROOT/'runs'),'--name','body-head-local-player','--epochs','100',
        '--imgsz','960','--batch','6','--freeze','0','--workers','4','--cache','ram','--boost','--local-player']
    success=False
    try:
        if args.finalize:
            if not completed_training():
                raise RuntimeError('Run is incomplete; refusing to skip training.')
        else:
            with (ROOT/'train.log').open('a' if args.attach else 'w',encoding='utf8') as log:
                if args.attach:
                    import psutil
                    process=psutil.Process(args.attach)
                    if 'train.py' not in ' '.join(process.cmdline()) or not (ROOT/'baseline/robrun.pt').exists():
                        raise RuntimeError('Invalid trainer attachment; refusing to watch another process')
                    class Attached:
                        pid=args.attach
                        returncode=None
                        def poll(self):
                            # A non-child's exit code can be unavailable on Windows.
                            # Returning None after it exited would poll forever.
                            if not process.is_running():
                                self.returncode=0 if completed_training() else 1
                                return self.returncode
                            try: self.returncode=process.wait(timeout=0)
                            except psutil.TimeoutExpired: return None
                            if self.returncode is None and not process.is_running():
                                self.returncode=0 if completed_training() else 1
                            return self.returncode
                    child=Attached()
                else:
                    child=subprocess.Popen(command,cwd=PROJECT,env=env,stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
                (ROOT/'trainer.pid').write_text(str(child.pid))
                while child.poll() is None:
                    epoch=0
                    csv_path=RUN/'results.csv'
                    if csv_path.exists():
                        try:
                            rows=list(csv.DictReader(csv_path.open()))
                            if rows: epoch=int(float({k.strip():v for k,v in rows[-1].items()}['epoch']))
                        except (ValueError,KeyError): pass
                    state('training', 'Entraînement en cours — le modèle 0.3 reste disponible.',epoch=epoch,maximum_epochs=100,
                        images={'train':813,'val':173,'test':121},classes=['body','head','local_player'],pid=child.pid)
                    time.sleep(5)
                if child.returncode: raise RuntimeError(f'Training failed ({child.returncode}); see train.log')
        state('validation','Vérification du joueur local et des autres joueurs sur les images réservées.')
        result=evaluate()
        state('finished','Modèle 0.4 validé et publié. Recharge Robrun dans le Workshop.' if result['published'] else
              'Entraînement terminé, critères insuffisants : modèle candidat conservé, version 0.3 inchangée.',result=result)
        success=True
    except Exception:
        (ROOT/'error.txt').write_text(traceback.format_exc())
        state('failed','Arrêt sur erreur : détails dans error.txt et train.log.')
        raise
    finally:
        lock.close()
        import winsound
        winsound.MessageBeep(winsound.MB_ICONASTERISK if success else winsound.MB_ICONHAND)
        subprocess.Popen(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(PROJECT/'training/robrun/notify-training.ps1'),
            '-Status','termine' if success else 'echec','-ResultPath',str(ROOT/'progression.html')],creationflags=subprocess.CREATE_NO_WINDOW)

if __name__=='__main__':
    main()
