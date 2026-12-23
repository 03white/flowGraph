param(
    [string]$QtDir = "",
    [string]$Iscc = "",
    [string]$Preset = "windows-msvc-vs2022-release",
    [string]$VcRedistUrl = "https://aka.ms/vs/17/release/vc_redist.x64.exe",
    [switch]$SkipDeploy,
    [switch]$RequireInstaller,
    [switch]$IncludeVcRedist
)

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

$versionLine = Select-String -Path "CMakeLists.txt" -Pattern 'project\(FlowGraph VERSION ([0-9.]+)' | Select-Object -First 1
if (-not $versionLine) { throw "Cannot read project version from CMakeLists.txt" }
$version = $versionLine.Matches[0].Groups[1].Value

if (-not $QtDir) { $QtDir = $env:QT_DIR }
if (-not $QtDir) { $QtDir = $env:QT_ROOT_DIR }
if (-not $QtDir -and (Test-Path "D:\Qt\6.5.3-msvc-x64")) { $QtDir = "D:\Qt\6.5.3-msvc-x64" }

$config = if ($Preset.EndsWith("-debug")) { "Debug" } else { "Release" }
$configurePreset = $Preset -replace '-(release|debug)$', ''
$buildDir = Join-Path $repoRoot "build\$configurePreset"

$deployDir = Join-Path $repoRoot "build\deploy"
$distDir = Join-Path $repoRoot "dist"
$exeSource = Join-Path $buildDir "$config\FlowGraph.exe"
$exeDeploy = Join-Path $deployDir "FlowGraph.exe"

if (-not $SkipDeploy) {
    if (-not (Test-Path -LiteralPath $exeSource)) {
        throw "Missing $exeSource, run: cmake --preset $configurePreset; cmake --build --preset $Preset"
    }
    if (-not $QtDir) { throw "Specify Qt directory via -QtDir or QT_DIR / QT_ROOT_DIR" }
    $windeployqt = Join-Path $QtDir "bin\windeployqt.exe"
    if (-not (Test-Path -LiteralPath $windeployqt)) {
        throw "windeployqt not found: $windeployqt"
    }

    if (Test-Path -LiteralPath $deployDir) { Remove-Item -Recurse -Force -LiteralPath $deployDir }
    New-Item -ItemType Directory -Force -Path $deployDir | Out-Null
    Copy-Item -LiteralPath $exeSource -Destination $exeDeploy

    Write-Host "==> windeployqt"
    & $windeployqt --release --no-translations --compiler-runtime --dir $deployDir $exeDeploy
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed (exit code $LASTEXITCODE)" }
    if (-not (Test-Path -LiteralPath (Join-Path $deployDir "platforms\qwindows.dll"))) {
        throw "Incomplete deployment: platforms\qwindows.dll missing"
    }

    if ($IncludeVcRedist) {
        $vcRedist = Join-Path $deployDir "vc_redist.x64.exe"
        if (-not (Test-Path -LiteralPath $vcRedist)) {
            Write-Host "==> Downloading VC++ redistributable"
            try {
                Invoke-WebRequest -Uri $VcRedistUrl -OutFile $vcRedist -UseBasicParsing
            } catch {
                if ($RequireInstaller) { throw "Failed to download vc_redist.x64.exe: $_" }
                Write-Warning "Failed to download vc_redist.x64.exe: $_"
            }
        }
    }
}

if (-not (Test-Path -LiteralPath $exeDeploy)) {
    throw "Deployed exe not found: $exeDeploy"
}

New-Item -ItemType Directory -Force -Path $distDir | Out-Null

$portableZip = Join-Path $distDir "FlowGraph-$version-win64-portable.zip"
if (Test-Path -LiteralPath $portableZip) { Remove-Item -Force -LiteralPath $portableZip }
Write-Host "==> Creating portable zip: $portableZip"
Compress-Archive -Path (Join-Path $deployDir "*") -DestinationPath $portableZip -Force

$setupExe = Join-Path $distDir "FlowGraph-$version-win64-setup.exe"

if (-not $Iscc) {
    $candidates = @(
        (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
    )
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) { $Iscc = $candidate; break }
    }
    if (-not $Iscc) {
        $cmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
        if ($cmd) { $Iscc = $cmd.Source }
    }
}

if ($Iscc) {
    if (Test-Path -LiteralPath $setupExe) { Remove-Item -Force -LiteralPath $setupExe }
    Write-Host "==> Building installer with Inno Setup"
    & $Iscc (Join-Path $repoRoot "installer\windows\FlowGraph.iss")
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed (exit code $LASTEXITCODE)" }
    if (-not (Test-Path -LiteralPath $setupExe)) {
        throw "Installer not generated: $setupExe"
    }
} elseif ($RequireInstaller) {
    throw "ISCC.exe not found, cannot build installer"
} else {
    Write-Warning "ISCC.exe not found, skipping installer (portable zip only)"
}

$checksumFile = Join-Path $distDir "SHA256SUMS-windows.txt"
$artifacts = @($setupExe, $portableZip) | Where-Object { Test-Path -LiteralPath $_ }
$lines = foreach ($file in $artifacts) {
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash.ToLowerInvariant()
    "{0}  {1}" -f $hash, (Split-Path -Leaf $file)
}
Set-Content -LiteralPath $checksumFile -Value $lines -Encoding ASCII

Write-Host "Packaging done, artifacts in $distDir :"
Get-ChildItem -LiteralPath $distDir -Filter "FlowGraph-$version-win64-*" | ForEach-Object { Write-Host "  $($_.Name)" }
Get-Content -LiteralPath $checksumFile | ForEach-Object { Write-Host "  $_" }
