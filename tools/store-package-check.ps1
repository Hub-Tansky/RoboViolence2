# CI (build.yml store-package): signs a copy of the Store package with a throwaway certificate, installs it, starts the
# game from the Start menu entry and checks that it runs on the packaged art and downloads nothing (ADR ROBO-496).
# Changes the PC it runs on (a trusted certificate, an installed package): for a CI runner, not your own PC.
# Usage: tools/store-package-check.ps1 <package.msix> <screenshot.png>
param([Parameter(Mandatory)][string]$Package, [Parameter(Mandatory)][string]$Screenshot)
$ErrorActionPreference = 'Stop'
if (-not $env:GITHUB_ACTIONS) { throw 'This check installs a certificate and a package: run it on a CI runner.' }

$identity = Get-Content "$PSScriptRoot/../packaging/windows/store.json" -Raw | ConvertFrom-Json
$copy = Join-Path $env:RUNNER_TEMP 'store-test-signed.msix'
Copy-Item $Package $copy
$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject $identity.publisher -CertStoreLocation Cert:\CurrentUser\My
$cer = Join-Path $env:RUNNER_TEMP 'store-test.cer'
Export-Certificate -Cert $cert -FilePath $cer | Out-Null
Import-Certificate -FilePath $cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople | Out-Null
$signtool = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin\10.*\x64\signtool.exe' |
    Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1
& $signtool.FullName sign /fd SHA256 /sha1 $cert.Thumbprint $copy
if ($LASTEXITCODE) { throw 'signtool failed' }

Import-Module Appx -UseWindowsPowerShell -WarningAction SilentlyContinue
Add-AppxPackage -Path $copy
$installed = Get-AppxPackage -Name $identity.name
if (-not $installed) { throw 'the package is not installed' }
Write-Host "installed $($installed.PackageFullName) in $($installed.InstallLocation)"

# Runners have no display mode to switch to. A settings file already in %APPDATA% is what a player who had the website
# version brings along.
$settings = Join-Path $env:APPDATA 'RoboViolence'
New-Item -ItemType Directory -Force $settings | Out-Null
'r_fullScreen false' | Set-Content -Encoding ascii (Join-Path $settings 'roboviolence.cfg')

# Windows may keep what a packaged game writes to AppData in the package's own folder; look in both
$private = Join-Path $env:LOCALAPPDATA "Packages\$($installed.PackageFamilyName)\LocalCache"
$art = "$env:LOCALAPPDATA\RoboViolence", "$private\Local\RoboViolence" | ForEach-Object { "$_\assets", "$_\assets.partial" }
$started = Get-Date
Start-Process "shell:AppsFolder\$($installed.PackageFamilyName)!RoboViolence2"
$game = $null
foreach ($i in 1..60) {
    Start-Sleep -Milliseconds 500
    $found = $art | Where-Object { Test-Path $_ }
    if ($found) { throw "the game downloads the art pack: $found" }
    if (-not $game) { $game = Get-Process roboviolence -ErrorAction SilentlyContinue }
    elseif ($game.HasExited) { throw "the game exited early" }
}
if (-not $game) { throw 'the game did not start' }
if (-not $game.Path.StartsWith($installed.InstallLocation)) { throw "another copy runs: $($game.Path)" }

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$picture = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
[System.Drawing.Graphics]::FromImage($picture).CopyFromScreen(0, 0, 0, 0, $picture.Size)
$picture.Save([IO.Path]::GetFullPath($Screenshot))

# console.log exists only after the client's init succeeded
$log = "$private\Roaming\RoboViolence\console.log", "$settings\console.log" |
    Where-Object { (Test-Path $_) -and (Get-Item $_).LastWriteTime -ge $started } | Select-Object -First 1
if (-not $log) { throw 'no console.log: the client did not finish starting' }
Write-Host "log: $log"
Get-Content $log

Stop-Process -Id $game.Id
$game.WaitForExit()
Remove-AppxPackage $installed.PackageFullName
if (Get-AppxPackage -Name $identity.name) { throw 'the package is still installed' }
Write-Host 'ok: the Store package installs, starts on its own art and uninstalls'
