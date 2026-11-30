$ErrorActionPreference='Stop'
$taskRoot='D:\NoLimit-training\robrun-v1'
$project='C:\Users\faniz\Documents\Projects\NoLimit'
$env:YOLO_CONFIG_DIR='D:\NoLimit-training\config'
$env:TEMP='D:\NoLimit-training\temp'
$env:TMP=$env:TEMP
Set-Location $taskRoot
try {
    "EN COURS : entrainement Robrun v1 independant (100 epoques maximum, arret anticipe possible), puis validation et export. PID $PID" | Set-Content "$taskRoot\STATUT.txt"
    & 'D:\NoLimit-training\venv\Scripts\python.exe' "$project\training\robrun\train.py" --data "$taskRoot\dataset\data.yaml" --weights 'D:\NoLimit-training\robrun\yolov8n.pt' --project "$taskRoot\runs" --name 'body-head-v1' --epochs 100 --batch 4 --freeze 5 1> "$taskRoot\train.log" 2> "$taskRoot\errors.log"
    if($LASTEXITCODE -ne 0){throw "Training exited with code $LASTEXITCODE"}
    $report=Get-ChildItem "$taskRoot\runs" -Filter evaluation.json -Recurse -File | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if(!$report){throw 'Missing evaluation report'}
    $result=Get-Content -LiteralPath $report.FullName -Raw | ConvertFrom-Json
    if(!(Test-Path -LiteralPath $result.onnx)){throw 'Missing ONNX export'}
    Copy-Item -LiteralPath $result.onnx -Destination "$project\models\robrun.onnx" -Force
    Copy-Item -LiteralPath $result.checkpoint -Destination "$project\models\robrun.pt" -Force
    Copy-Item -LiteralPath $report.FullName -Destination "$taskRoot\RESULTATS.json" -Force
    $catalogPath="$project\models\catalog.json"
    $catalog=Get-Content $catalogPath -Raw -Encoding utf8 | ConvertFrom-Json
    $entries=@($catalog.models | Where-Object id -ne 'robrun-v1')
    $entries+=[pscustomobject]@{id='robrun-v1';name='Robrun';version='0.2 - experimental';path='models/robrun.onnx';format=0;headClass=1;description='YOLOv8n 960 x 960. Trois videos, 147 images annotees. Rapport de validation disponible sur D: ; fiabilite non certifiee.';experimental=$true}
    $json=@{models=$entries} | ConvertTo-Json -Depth 8
    [IO.File]::WriteAllText("$catalogPath.tmp",$json,[Text.UTF8Encoding]::new($false))
    Move-Item -LiteralPath "$catalogPath.tmp" -Destination $catalogPath -Force
    "TERMINE : robrun-v1.onnx et robrun-v1.pt disponibles dans models et le Workshop. Corps=0, tete=1. Ancien modele conserve ; aucune selection automatique. Resultats : $taskRoot\RESULTATS.json" | Set-Content "$taskRoot\STATUT.txt"
} catch {
    "ECHEC : $($_.Exception.Message). Consulter errors.log et train.log. Checkpoints conserves dans runs." | Set-Content "$taskRoot\STATUT.txt"
    exit 1
}
