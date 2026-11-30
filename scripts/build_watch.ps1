# build_watch.ps1 — Surveillance et build automatique
# Lancez dans PowerShell : .\scripts\build_watch.ps1
# Ctrl+C pour arrêter

$projectRoot = Split-Path -Parent $PSScriptRoot
$watchDirs = @(
    "$projectRoot\src\native",
    "$projectRoot\src\web",
    "$projectRoot\CMakeLists.txt",
    "$projectRoot\CMakePresets.json"
)

$preset = "mingw-release"
if ($args.Count -gt 0) { $preset = $args[0] }

Write-Host "=== Tiger Bot — Build automatique ===" -ForegroundColor Cyan
Write-Host "Surveillance des fichiers dans :" -ForegroundColor Gray
$watchDirs | ForEach-Object { Write-Host "  $_" -ForegroundColor DarkGray }
Write-Host "Preset CMake : $preset" -ForegroundColor Yellow
Write-Host ""
Write-Host "En attente de modifications... (Ctrl+C pour arrêter)" -ForegroundColor Green

$watcher = New-Object System.IO.FileSystemWatcher
$watcher.Path = "$projectRoot\src"
$watcher.IncludeSubdirectories = $true
$watcher.EnableRaisingEvents = $true
$watcher.NotifyFilter = [System.IO.NotifyFilters]::LastWrite -bor [System.IO.NotifyFilters]::FileName

$lastBuild = Get-Date
$debounceMs = 800
$buildLock = $false

# Surveiller aussi les .txt .cmake à la racine
$rootWatcher = New-Object System.IO.FileSystemWatcher
$rootWatcher.Path = $projectRoot
$rootWatcher.Filter = "CMakeLists.txt"
$rootWatcher.EnableRaisingEvents = $true
$rootWatcher.NotifyFilter = [System.IO.NotifyFilters]::LastWrite

$action = {
    $now = Get-Date
    $elapsed = ($now - $lastBuild).TotalMilliseconds
    if ($elapsed -lt $debounceMs -or $buildLock) { return }
    $buildLock = $true
    $lastBuild = $now

    $changed = $Event.SourceEventArgs.FullPath
    $changeType = $Event.SourceEventArgs.ChangeType
    $relative = $changed.Replace("$projectRoot\", "")
    Write-Host ""
    Write-Host "[$(Get-Date -Format 'HH:mm:ss')] Modifié : $relative ($changeType)" -ForegroundColor Magenta
    Write-Host "===== Compilation... =====" -ForegroundColor Yellow

    try {
        $output = & cmake --build "$projectRoot\out\build\$preset" 2>&1
        $exitCode = $LASTEXITCODE
        if ($exitCode -eq 0) {
            Write-Host "✔ Build réussi !" -ForegroundColor Green
            # Copier les fichiers web
            Copy-Item "$projectRoot\src\web\*" "$projectRoot\out\build\$preset\web\" -Recurse -Force -ErrorAction SilentlyContinue
        } else {
            Write-Host "✖ Échec du build (code $exitCode)" -ForegroundColor Red
            $output | Select-Object -Last 20 | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
        }
    } catch {
        Write-Host "✖ Erreur : $_" -ForegroundColor Red
    }

    $buildLock = $false
    Write-Host "En attente de modifications..." -ForegroundColor Green
}

Register-ObjectEvent $watcher "Changed" -Action $action | Out-Null
Register-ObjectEvent $watcher "Created" -Action $action | Out-Null
Register-ObjectEvent $rootWatcher "Changed" -Action $action | Out-Null

# Build initial
Write-Host "=== Build initial... ===" -ForegroundColor Cyan
try {
    $output = & cmake --build "$projectRoot\out\build\$preset" 2>&1
    if ($LASTEXITCODE -eq 0) {
        Write-Host "✔ Build initial réussi !" -ForegroundColor Green
    } else {
        Write-Host "✖ Le build initial a échoué, je surveille quand même les changements." -ForegroundColor Yellow
    }
} catch {}

# Boucle d'attente
try {
    while ($true) {
        Wait-Event -Timeout 1 | Out-Null
    }
} finally {
    Get-EventSubscriber | Unregister-Event
    $watcher.Dispose()
    $rootWatcher.Dispose()
    Write-Host "Watcher arrêté." -ForegroundColor Yellow
}