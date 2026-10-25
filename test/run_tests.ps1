param(
    [ValidateSet('All', 'L1', 'L2', 'L3')][string]$Stage = 'All',
    [switch]$Build,
    [ValidateRange(0, 100000)][int]$Rounds = 100,
    [int]$Seed = 20261024,
    [string]$Python = '',
    [string]$Compiler = '',
    [string]$PublicZip = '',
    [switch]$Keep
)
$ErrorActionPreference = 'Stop'
$testRoot = $PSScriptRoot
$buildRoot = Join-Path $testRoot 'build'

# 优先使用用户指定的Python，跳过Windows商店占位程序
if (!$Python) {
    $candidates = @('python', 'python3', 'py')
    foreach ($candidate in $candidates) {
        $command = Get-Command $candidate -ErrorAction SilentlyContinue
        if ($command -and $command.Source -notlike '*WindowsApps*') {
            & $command.Source -c 'import sys; assert sys.version_info >= (3, 10)' 2>$null
            if ($LASTEXITCODE -eq 0) { $Python = $command.Source; break }
        }
    }
    if (!$Python) {
        $bundledPython = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
        if (Test-Path $bundledPython) { $Python = $bundledPython }
    }
    if (!$Python) { throw 'Python 3.10+ required. Use -Python <python.exe>.' }
}

if ($Build) {
    & cmake -S $testRoot -B $buildRoot
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
    & cmake --build $buildRoot --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw 'CMake build failed.' }
}

$arguments = @((Join-Path $testRoot 'run_tests.py'), '--stage', $Stage,
    '--rounds', $Rounds, '--seed', $Seed)
if ($Compiler) { $arguments += @('--compiler', $Compiler) }
if ($PublicZip) { $arguments += @('--public-zip', $PublicZip) }
if ($Keep) { $arguments += '--keep' }
& $Python @arguments
exit $LASTEXITCODE
