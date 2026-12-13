$ErrorActionPreference = 'Stop'
cmake -S $PSScriptRoot -B "$PSScriptRoot/build" -A x64
if ($LASTEXITCODE) { throw 'Configure failed' }
cmake --build "$PSScriptRoot/build" --config Release --parallel
if ($LASTEXITCODE) { throw 'Compile failed' }
