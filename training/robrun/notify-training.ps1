param([ValidateSet('termine','echec')][string]$Status='termine',[string]$ResultPath='D:\NoLimit-training\robrun-v2\progression.html')
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$notification=New-Object System.Windows.Forms.NotifyIcon
try {
    $notification.Icon=[System.Drawing.SystemIcons]::Information
    $notification.Visible=$true
    $notification.BalloonTipTitle="NoLimit : entrainement $Status"
    $notification.BalloonTipText="Resultats : $ResultPath"
    $notification.ShowBalloonTip(10000)
    $deadline=[DateTime]::UtcNow.AddSeconds(12)
    while([DateTime]::UtcNow -lt $deadline){[System.Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 100}
} finally {$notification.Dispose()}
