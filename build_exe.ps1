$ErrorActionPreference = "Stop"
$env:Path = [Environment]::GetEnvironmentVariable('Path','User') + ';' + [Environment]::GetEnvironmentVariable('Path','Machine')
Set-Location $PSScriptRoot

$blood = Join-Path $PSScriptRoot "tools\blood\blood.exe"
if (!(Test-Path $blood)) {
    $blood = Join-Path $env:LOCALAPPDATA "Programs\Blood\bin\blood.exe"
}
if (!(Test-Path $blood)) { throw "blood.exe not found. Put it in tools\blood\blood.exe or install Blood." }

Write-Host "== blood check =="
& $blood check
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "== blood test (vm) =="
& $blood test --engine vm
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

New-Item -ItemType Directory -Force -Path .\dist | Out-Null
Write-Host "== blood build exe =="
& $blood build main.blood -o .\dist\MinecraftBlood.exe
if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "EXE link failed. Install toolchain then rerun:"
    Write-Host "  winget install LLVM.LLVM"
    Write-Host "  winget install Microsoft.VisualStudio.2022.BuildTools --override `"--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended`""
    Write-Host "Then open a new terminal and run: .\build_exe.ps1"
    exit $LASTEXITCODE
}

Write-Host "Built: $PSScriptRoot\dist\MinecraftBlood.exe"
