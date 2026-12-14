# Run from a normal PowerShell session. The compiler stays under build/.
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $repo 'build\inno673'
function Get-VerifiedInput([string]$Url,[string]$Path,[string]$Hash) {
    if (!(Test-Path -LiteralPath $Path)) {
        Invoke-WebRequest -UseBasicParsing -Uri $Url -OutFile $Path
    }
    if ((Get-FileHash -LiteralPath $Path).Hash -ne $Hash) { throw "Unexpected SHA-256 for $Path" }
}
Push-Location $repo
try {
    & .\build.ps1
    New-Item -ItemType Directory -Path $tool -Force | Out-Null
    Get-VerifiedInput 'https://api.nuget.org/v3-flatcontainer/tools.innosetup/6.7.3/tools.innosetup.6.7.3.nupkg' "$tool\tools.zip" 'F780898E402FF80612CC8D9FCB8C6E02932BD1CB4C900FFDAA31F9341CFB49F4'
    Get-VerifiedInput 'https://raw.githubusercontent.com/jrsoftware/issrc/6ef32198ef1f7b7b375cd4b6b90896c2a58eb4c2/Files/Languages/ChineseSimplified.isl' "$tool\ChineseSimplified.isl" 'E0B0B350E2245F3C5E65586DFE43D574F6E7F06F2261149ABA284954B3FC9A8D'
    Expand-Archive -LiteralPath "$tool\tools.zip" -DestinationPath $tool -Force
    & "$tool\tools\ISCC.exe" /Q installer\CoShell.iss
    if ($LASTEXITCODE) { throw 'Inno Setup compilation failed' }
    Get-FileHash -LiteralPath 'out\Installer\CoShell-Setup-x64.exe' | Format-List
} finally {
    Pop-Location
}
