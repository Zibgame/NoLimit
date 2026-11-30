"""Queue a head-focused fine-tune after the current local-player training."""
import csv
import json
import msvcrt
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import traceback
import run_local_player as supervisor

ROOT=Path('D:/NoLimit-training/robrun-v5-heads')
PREVIOUS=Path('D:/NoLimit-training/robrun-v4-local')
PROJECT=Path(__file__).resolve().parents[2]
RUN=ROOT/'runs/head-focus'

def main():
    import psutil
    ROOT.mkdir(exist_ok=True)
    lock=(ROOT/'supervisor.lock').open('a+b')
    lock.seek(0);lock.write(b'0');lock.flush();lock.seek(0)
    msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
    if RUN.exists():raise RuntimeError('Head run already exists; refusing duplicate training')
    supervisor.ROOT=ROOT;supervisor.RUN=RUN
    (ROOT/'supervisor.pid').write_text(str(os.getpid()))
    success=False
    try:
        while True:
            status=json.loads((PREVIOUS/'status.json').read_text())
            phase=status['phase']
            if phase=='failed':raise RuntimeError('Previous training failed; see robrun-v4-local/error.txt. No competing GPU run started.')
            if phase=='finished':break
            if time.time()-(PREVIOUS/'status.json').stat().st_mtime>120:
                previous_pid=int((PREVIOUS/'supervisor.pid').read_text())
                if not psutil.pid_exists(previous_pid):raise RuntimeError('Previous supervisor stopped; queue requires recovery.')
            supervisor.state('waiting','Passe têtes préparée : démarrage automatique après l’étape joueur local.',
                previous_epoch=status.get('epoch'),previous_maximum_epochs=100,
                images={'train':1084,'closeup_views':271,'unique_source_frames':813,'val':173,'test':121})
            time.sleep(10)
        source=PREVIOUS/'runs/body-head-local-player/weights/best.pt'
        shutil.copy2(source,ROOT/'previous-stage.pt')
        (ROOT/'baseline').mkdir(exist_ok=True)
        for suffix in ('pt','onnx'):
            shutil.copy2(PROJECT/f'models/robrun.{suffix}',ROOT/f'baseline/robrun.{suffix}')
        shutil.copytree(PREVIOUS/'role_holdout',ROOT/'role_holdout',dirs_exist_ok=True)
        env=os.environ.copy();env.update(YOLO_CONFIG_DIR='D:/NoLimit-training/config',OMP_NUM_THREADS='4')
        command=[sys.executable,'-u',str(PROJECT/'training/robrun/train.py'),
            '--data',str(ROOT/'dataset/data.yaml'),'--weights',str(ROOT/'previous-stage.pt'),
            '--project',str(ROOT/'runs'),'--name','head-focus','--epochs','60','--patience','20',
            '--imgsz','960','--batch','6','--freeze','0','--workers','2','--cache','ram',
            '--boost','--local-player','--lr0','0.0002']
        with (ROOT/'train.log').open('w',encoding='utf8') as log:
            child=subprocess.Popen(command,cwd=PROJECT,env=env,stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
            (ROOT/'trainer.pid').write_text(str(child.pid))
            while child.poll() is None:
                epoch=0;csv_path=RUN/'results.csv'
                if csv_path.exists():
                    try:
                        with csv_path.open() as handle:rows=list(csv.DictReader(handle))
                        if rows:epoch=int(float({k.strip():v for k,v in rows[-1].items()}['epoch']))
                    except (ValueError,KeyError):pass
                supervisor.state('training','Entraînement spécialisé sur les têtes en cours.',epoch=epoch,maximum_epochs=60,
                    images={'train':1084,'closeup_views':271,'unique_source_frames':813,'val':173,'test':121},pid=child.pid)
                time.sleep(5)
            if child.returncode:raise RuntimeError(f'Head training failed ({child.returncode}); see train.log')
        supervisor.state('validation','Comparaison des têtes avec le checkpoint précédent et vérification du joueur local.')
        result=supervisor.evaluate(version='0.5',head_source=ROOT/'previous-stage.pt')
        supervisor.state('finished','Modèle 0.5 publié : recharge Robrun dans le Workshop.' if result['published'] else
            'Passe têtes terminée : gain insuffisant ou régression ; candidat conservé, modèle actif inchangé.',result=result)
        success=True
    except Exception:
        (ROOT/'error.txt').write_text(traceback.format_exc())
        supervisor.state('failed','Passe têtes arrêtée : voir error.txt. Le modèle actif reste disponible.')
        raise
    finally:
        lock.close()
        import winsound
        winsound.MessageBeep(winsound.MB_ICONASTERISK if success else winsound.MB_ICONHAND)
        subprocess.Popen(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(PROJECT/'training/robrun/notify-training.ps1'),
            '-Status','termine' if success else 'echec','-ResultPath',str(ROOT/'progression.html')],creationflags=subprocess.CREATE_NO_WINDOW)

if __name__=='__main__':main()
