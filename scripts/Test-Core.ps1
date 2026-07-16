[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RepoRoot 'build\native-tests'

cmake -S $RepoRoot -B $BuildDir
cmake --build $BuildDir --config $Configuration
ctest --test-dir $BuildDir -C $Configuration --output-on-failure
