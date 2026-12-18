param([int]$Port=17889, [int]$Lag=0, [int]$Loss=0)
$ErrorActionPreference="Stop"
if($Port -lt 1024 -or $Port -gt 65535 -or $Lag -lt 0 -or $Lag -gt 500 -or $Loss -lt 0 -or $Loss -gt 20){throw "Invalid network test parameters"}
$Game=Join-Path $PSScriptRoot 'Releases\Windows\Eternum.exe'
$Base=""
if(!(Test-Path $Game)){
 $Game='C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
 $Base='"'+$PSScriptRoot+'\Eternum.uproject" '
}
$Logs=Join-Path $PSScriptRoot 'Saved\Tests'
New-Item -ItemType Directory -Force $Logs | Out-Null
$TestId=Get-Date -Format "yyyyMMdd-HHmmss"
$HostLog=Join-Path $Logs "$TestId-Host.log"
$PeerLog=Join-Path $Logs "$TestId-Peer.log"
$Flags="-game -NoLiveCoding -NullRHI -nosound -unattended -nosplash -NoCrashDialog -EternumTest -QuickPlay -MULTIHOME=127.0.0.1"
$HostArgs=$Base+"/Engine/Maps/Entry?listen $Flags -port=$Port -TestSeconds=135 -abslog=`"$HostLog`""
$PeerArgs=$Base+"127.0.0.1:$Port $Flags -TestSeconds=25 -PktLag=$Lag -PktLoss=$Loss -abslog=`"$PeerLog`""
$HostProcess=Start-Process -FilePath $Game -ArgumentList $HostArgs -PassThru -WindowStyle Hidden
$Timeout=(Get-Date).AddMinutes(4)
while(!(Test-Path $HostLog) -or !(Select-String -Path $HostLog -Pattern "Eternum QA mode 2" -Quiet)){
 if((Get-Date) -gt $Timeout){throw "Server did not start. See $HostLog"}
 Start-Sleep -Seconds 2
}
$Peer=Start-Process -FilePath $Game -ArgumentList $PeerArgs -PassThru -WindowStyle Hidden
$Timeout=(Get-Date).AddSeconds(125)
while(!(Test-Path $PeerLog) -or !(Select-String -Path $PeerLog -Pattern "Eternum QA mode 3 teams 4/4 .* live 1" -Quiet)){
 if((Get-Date) -gt $Timeout){throw "No live 4v4 replication. See $PeerLog"}
 Start-Sleep -Seconds 2
}
Write-Output "Peer received both four-player rosters in a live match."
Write-Output $HostLog
Write-Output $PeerLog
