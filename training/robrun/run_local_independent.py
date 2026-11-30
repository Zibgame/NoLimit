"""Detached local training, progress file, evaluation, export and notification."""
from pathlib import Path
import csv
import html
import json
import os
import shutil
import subprocess
import sys
import time
import traceback
import winsound

PROJECT=Path(__file__).resolve().parents[2]
ROOT=Path(os.environ.get('NOLIMIT_RUN_ROOT','D:/NoLimit-training/robrun-v2'))
START=float(os.environ.get('NOLIMIT_ORIGINAL_START',time.time()))

def write_state(stage,message,epoch=0,**extra):
    state={'stage':stage,'message':message,'epoch':epoch,'max_epochs':100,
           'elapsed_minutes':round((time.time()-START)/60,1),'pid':os.getpid(),**extra}
    for path,text in [(ROOT/'status.json',json.dumps(state,ensure_ascii=False,indent=2)),
                      (ROOT/'STATUT.txt',stage.upper()+' : '+message)]:
        temporary=path.with_suffix(path.suffix+'.tmp');temporary.write_text(text,encoding='utf8');os.replace(temporary,path)
    finished=stage in ('termine','echec')
    refresh='' if finished else '<meta http-equiv="refresh" content="10">'
    page=f'''<!doctype html><html lang="fr"><meta charset="utf-8">{refresh}
<title>NoLimit — Entraînement Robrun</title><style>body{{background:#0c0d13;color:#eee;font:20px system-ui;max-width:850px;margin:8vh auto;padding:30px}}h1{{color:#b49aff}}progress{{width:100%;height:24px}}pre{{white-space:pre-wrap;font:16px system-ui;color:#bac2d9}}a{{color:#b49aff}}</style>
<h1>Entraînement Robrun — {html.escape(stage.upper())}</h1><p>{html.escape(message)}</p>
<progress max="100" value="{100 if stage=='termine' else epoch}"></progress><p>{'Terminé après' if stage=='termine' else 'Époque'} {epoch}/100 {'époques maximum ; arrêt anticipé normal.' if stage=='termine' else 'maximum'} · {state['elapsed_minutes']} minutes</p>
<pre>{html.escape(json.dumps(extra,ensure_ascii=False,indent=2))}</pre>
<p>Cette page se recharge toutes les 10 secondes pendant le travail. Le PC doit rester allumé et éveillé. Une sonnerie et une notification Windows sont prévues à la fin.</p>
<p><a href="train.log">Journal détaillé</a> · <a href="RESULTATS.json">Résultats finaux</a></p></html>'''
    temporary=ROOT/'progression.tmp.html';temporary.write_text(page,encoding='utf8');os.replace(temporary,ROOT/'progression.html')

def notify(success):
    try:winsound.MessageBeep(winsound.MB_ICONASTERISK if success else winsound.MB_ICONHAND)
    except RuntimeError:pass
    script=PROJECT/'training/robrun/notify-training.ps1'
    subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(script),
                    '-Status','termine' if success else 'echec','-ResultPath',str(ROOT/'progression.html')],creationflags=subprocess.CREATE_NO_WINDOW,check=False)

def metrics(model,data,subset,name):
    result=model.val(data=str(data),split=subset,imgsz=960,batch=1,device=0,workers=0,plots=False,
                     project=str(ROOT/'comparison'),name=name,verbose=False)
    return {'aggregate':result.results_dict,'classes':[
        {'id':int(c),'ap50':float(a),'ap50_95':float(b),'precision':float(p),'recall':float(r)}
        for c,a,b,p,r in zip(result.box.ap_class_index,result.box.ap50,result.box.ap,result.box.p,result.box.r)]}

def main():
    ROOT.mkdir(exist_ok=True)
    resume=os.environ.get('NOLIMIT_RESUME','')
    if (ROOT/'started.json').exists() and not resume:raise RuntimeError('Run already started; use a new run directory')
    (ROOT/'started.json').write_text(json.dumps({'pid':os.getpid(),'start':START}))
    # Keep both the inference artifact and retrainable checkpoint outside Workshop.
    baseline=ROOT/'baseline';baseline.mkdir(exist_ok=True)
    if not resume:
        for suffix in ['onnx','pt']:shutil.copy2(PROJECT/f'models/robrun.{suffix}',baseline/f'robrun.{suffix}')
    manifest=json.loads((ROOT/'annotations.json').read_text())
    counts={s:len(list((ROOT/'dataset/images'/s).glob('*.jpg'))) for s in ['train','val','test']}
    write_state('entrainement','Entraînement indépendant sur GPU ; ancien modèle conservé.',
                images=counts,unique_local_frames=manifest['unique_local_frames'],zoom_views=manifest['counts'].get('zoom_views',0))
    if not resume:os.startfile(str(ROOT/'progression.html'))
    environment=os.environ.copy();environment.update(YOLO_CONFIG_DIR='D:/NoLimit-training/config',
        TEMP='D:/NoLimit-training/temp',TMP='D:/NoLimit-training/temp',PYTHONUNBUFFERED='1')
    command=[sys.executable,str(PROJECT/'training/robrun/train.py'),'--data',str(ROOT/'dataset/data.yaml'),
             '--weights',os.environ.get('NOLIMIT_START_WEIGHTS',str(baseline/'robrun.pt')),'--project',str(ROOT/'runs'),'--name','body-head-local',
             '--epochs','100','--batch','4','--freeze','0']
    if resume:
        command += ['--resume',resume]
    if os.environ.get('NOLIMIT_BOOST')=='1':
        command += ['--boost','--batch',os.environ.get('NOLIMIT_BATCH','6'),
                    '--workers','4','--cache',os.environ.get('NOLIMIT_CACHE','ram')]
    last_epoch=0
    with (ROOT/'train.log').open('a' if resume else 'w',encoding='utf8') as log:
        if resume:
            log.write('\n=== REPRISE : '+str(command)+' ===\n');log.flush()
        process=subprocess.Popen(command,cwd=ROOT,env=environment,stdout=log,stderr=subprocess.STDOUT,
                                 creationflags=subprocess.CREATE_NO_WINDOW)
        (ROOT/'training-child.pid').write_text(str(process.pid))
        while process.poll() is None:
            csv_path=ROOT/'runs/body-head-local/results.csv'
            if csv_path.exists():
                try:
                    rows=list(csv.DictReader(csv_path.open(encoding='utf8')))
                    if rows:
                        row={k.strip():v for k,v in rows[-1].items()};last_epoch=int(float(row['epoch']))
                        write_state('entrainement','Entraînement GPU en cours. Validation et export suivront.',last_epoch,
                                    images=counts,last_metrics=row)
                except (ValueError,KeyError):pass # CSV may be mid-write.
            time.sleep(5)
        if process.returncode:raise RuntimeError(f'Training failed: exit {process.returncode}; see train.log')
    write_state('validation','Comparaison avec le modèle actuel et vérification ONNX.',last_epoch,images=counts)
    candidate=ROOT/'runs/body-head-local/weights/best.pt'
    exported=candidate.with_suffix('.onnx')
    assert candidate.is_file() and exported.is_file(),'Missing trained artifacts'
    os.environ.update(YOLO_CONFIG_DIR='D:/NoLimit-training/config')
    from ultralytics import YOLO
    previous=YOLO(str(baseline/'robrun.pt'));trained=YOLO(str(candidate))
    comparison={}
    old_data=Path('D:/NoLimit-training/robrun-v1/dataset/data.yaml')
    for name,data in [('historique',old_data),('enrichi',ROOT/'dataset/data.yaml')]:
        comparison[name]={}
        for version,model in [('actuel',previous),('candidat',trained)]:
            comparison[name][version]={s:metrics(model,data,s,f'{name}-{version}-{s}') for s in ['val','test']}
    # Native runtime verification, independent from Torch/export validation.
    executable=PROJECT/'out/build/mingw-release/NoLimitBenchmark.exe'
    fixture=Path('D:/NoLimit-training/robrun/keyframes/0584.jpg')
    native={}
    for provider in ['gpu','cpu']:
        report=ROOT/f'native-{provider}.json'
        subprocess.run([str(executable),str(exported),str(fixture),str(report),'v8',provider,'10'],
                       cwd=executable.parent,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
        native[provider]=json.loads(report.read_text())
    # Do not overwrite a working model solely because training finished. Require
    # no per-class AP50 regression on either validation set and a mean gain.
    gates=[]
    for dataset in comparison.values():
        old=dataset['actuel']['val'];new=dataset['candidat']['val']
        old_classes={c['id']:c['ap50'] for c in old['classes']};new_classes={c['id']:c['ap50'] for c in new['classes']}
        gates.extend(new_classes.get(c,0)>=ap for c,ap in old_classes.items())
        gates.append(new['aggregate']['metrics/mAP50(B)']>old['aggregate']['metrics/mAP50(B)'])
    adopt=all(gates)
    summary={'published':adopt,'dataset_images':counts,'unique_local_frames':manifest['unique_local_frames'],
             'checkpoint':str(candidate),'onnx':str(exported),'comparison':comparison,'native':native,
             'limitation':manifest['limitation']}
    (ROOT/'RESULTATS.json').write_text(json.dumps(summary,indent=2),encoding='utf8')
    if adopt:
        for source,destination in [(exported,PROJECT/'models/robrun.onnx'),(candidate,PROJECT/'models/robrun.pt')]:
            temporary=destination.with_suffix(destination.suffix+'.tmp');shutil.copy2(source,temporary);os.replace(temporary,destination)
        # Publish only to the existing Robrun entry; retain exactly two models.
        path=PROJECT/'models/catalog.json';catalog=json.loads(path.read_text(encoding='utf8'))
        for entry in catalog['models']:
            if entry['id']=='robrun-v1':
                entry.update(version='0.3',description=f'Robrun local · {sum(counts.values())} images/vues. Corps 0, tête 1. Validation comparative réussie ; modèle encore expérimental.',experimental=True)
        temporary=path.with_suffix('.json.tmp');temporary.write_text(json.dumps(catalog,ensure_ascii=False,indent=2)+'\n',encoding='utf8');os.replace(temporary,path)
        build_models=PROJECT/'out/build/mingw-release/models'
        shutil.copy2(PROJECT/'models/robrun.onnx',build_models/'robrun.onnx');shutil.copy2(path,build_models/'catalog.json')
        subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(PROJECT/'scripts/package.ps1')],
                       cwd=PROJECT,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
    message=('Nouveau Robrun disponible : actualiser le Workshop puis recharger Robrun.' if adopt else
             'Entraînement terminé et candidat évalué. Critères de progression non atteints : modèle actuel conservé. Voir RESULTATS.json.')
    write_state('termine',message,last_epoch,images=counts,published=adopt,checkpoint=str(candidate))
    notify(True)

if __name__=='__main__':
    try:main()
    except Exception as error:
        (ROOT/'failure.txt').write_text(traceback.format_exc(),encoding='utf8')
        write_state('echec',str(error))
        notify(False)
        raise
