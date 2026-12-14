# Disposable, unelevated setup. Never use the real Startup folder, profile or task.
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
function Invoke-TestSetup([string]$Exe,[string]$Log) {
    $p = Start-Process -FilePath $Exe -ArgumentList "/VERYSILENT /NORESTART /SUPPRESSMSGBOXES /LOG=`"$Log`"" -Wait -WindowStyle Hidden -PassThru
    return $p.ExitCode
}
function Assert-SetupTest($Condition,[string]$Message) {
    if (!$Condition) { throw "$Message ($d)" }
}
try {
    $key = 'HKCU:\Software\CoShell.DisposableTest.4094B70B'
    $uninstall = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\CoShell.DisposableTest.4094B70B_is1'
    if ((Test-Path $key) -or (Test-Path $uninstall)) { throw 'A prior test installation still exists' }
    foreach ($case in 'clean','foreign','junction','collision','rollback') {
        $d = Join-Path (Resolve-Path build) ("pkg-test-" + [Guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory -Path "$d\Old" | Out-Null
        Set-Content "$d\Old\pins.txt" 'existing portable data'
        $ws = New-Object -ComObject WScript.Shell
        $link = $ws.CreateShortcut("$d\Startup.lnk")
        $link.TargetPath = "$d\Old\CoShell.exe"
        $link.Arguments = '--startup'
        $link.Save()
        $hash = (Get-FileHash "$d\Startup.lnk").Hash
        & build\inno673\tools\ISCC.exe /Q "/DTestRoot=$d" "/DTestCase=$case" installer\CoShell.iss
        if ($LASTEXITCODE) { throw 'Test build failed' }
        if ($case -eq 'collision') {
            New-Item -ItemType Directory "$d\App" | Out-Null
            Set-Content "$d\App\CoShell.exe" 'preexisting'
        }
        $code = Invoke-TestSetup 'build\inno673\CoShell-Setup-Test.exe' "$d\install.log"
        if ($case -eq 'collision') {
            Assert-SetupTest ($code -ne 0 -and (Get-Content "$d\App\CoShell.exe") -eq 'preexisting') 'Installation replaced existing content'
        } elseif ($case -eq 'rollback') {
            Assert-SetupTest ($code -ne 0) 'Failed install returned success'
        } else {
            Assert-SetupTest ($code -eq 0 -and (Test-Path "$d\Menu.lnk") -and !(Test-Path "$d\Startup.lnk")) 'Install failed'
            if ($case -eq 'foreign') {
                Set-Content "$d\Data\pins.txt" 'edited'
                Set-Content "$d\App\Everything.LICENSE.txt" 'replaced'
                Set-Content "$d\App\private.txt" 'unrelated'
                Set-Content "$d\Data\unrelated.tmp" 'keep'
                Set-Content "$d\Menu.lnk" 'custom'
                Set-Content "$d\Startup.lnk" 'different'
            }
            if ($case -eq 'junction') {
                Rename-Item -LiteralPath "$d\Data" -NewName 'Preserve'
                New-Item -ItemType Junction -Path "$d\Data" -Target "$d\Preserve" | Out-Null
            }
            $code = Invoke-TestSetup "$d\App\unins000.exe" "$d\remove.log"
            Assert-SetupTest ($code -eq 0) 'Uninstall failed'
        }
        Assert-SetupTest (!(Test-Path $key) -and !(Test-Path $uninstall)) 'Registry leftovers'
        Assert-SetupTest ((Get-Content "$d\Old\pins.txt") -eq 'existing portable data') 'Portable data changed'
        if ($case -in 'clean','rollback') {
            foreach ($name in 'App','Data','Menu.lnk') {Assert-SetupTest (!(Test-Path "$d\$name")) "Leftover $name"}
        }
        if ($case -in 'clean','rollback','collision') {
            Assert-SetupTest ((Get-FileHash "$d\Startup.lnk").Hash -eq $hash) 'Original shortcut lost'
        }
        if ($case -eq 'foreign') {
            foreach ($pair in @{'Data\pins.txt'='edited';'App\Everything.LICENSE.txt'='replaced';'App\private.txt'='unrelated';'Data\unrelated.tmp'='keep';'Menu.lnk'='custom';'Startup.lnk'='different'}.GetEnumerator()) {
                Assert-SetupTest ((Get-Content -LiteralPath "$d\$($pair.Key)") -eq $pair.Value) "Changed $($pair.Key)"
            }
            Assert-SetupTest ((Get-FileHash "$d\Data\PortableStartup.backup").Hash -eq $hash) 'Original link backup lost'
        }
        if ($case -eq 'junction') {Assert-SetupTest (Test-Path "$d\Preserve\pins.txt") 'Followed junction'}
        Write-Output "$case passed $d"
    }
} finally {Pop-Location}
