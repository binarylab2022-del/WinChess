[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^\d+\.\d+\.\d+([-.][0-9A-Za-z.-]+)?$')]
    [string]$Version,

    [ValidateSet('Release')]
    [string]$Configuration = 'Release',

    [switch]$SelfContained
)

$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent $PSScriptRoot
$Artifacts = Join-Path $RepoRoot 'artifacts'
$PackageName = "WinChess-$Version-win-x64"
$Stage = Join-Path $Artifacts $PackageName
$ZipPath = Join-Path $Artifacts "$PackageName.zip"

function Resolve-MSBuild {
    $command = Get-Command msbuild -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        throw 'MSBuild was not found. Run this script from a Visual Studio Developer PowerShell.'
    }

    $path = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    if (-not $path) { throw 'MSBuild was not found in the installed Visual Studio instance.' }
    return $path
}

$MSBuild = Resolve-MSBuild

Remove-Item $Stage -Recurse -Force -ErrorAction SilentlyContinue
Remove-Item $ZipPath -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $Stage -Force | Out-Null

Push-Location $RepoRoot
try {
    & $MSBuild 'ChessProject.slnx' '/restore' '/m' "/p:Configuration=$Configuration" '/p:Platform=x64' "/p:Version=$Version"
    if ($LASTEXITCODE -ne 0) { throw "MSBuild failed with exit code $LASTEXITCODE." }

    & $MSBuild 'ChessTests\ChessCoreTests.vcxproj' '/m' "/p:Configuration=$Configuration" '/p:Platform=x64'
    if ($LASTEXITCODE -ne 0) { throw "Test build failed with exit code $LASTEXITCODE." }

    $TestExe = Join-Path $RepoRoot "bin\x64\$Configuration\WinChessCoreTests.exe"
    & $TestExe
    if ($LASTEXITCODE -ne 0) { throw "Native tests failed with exit code $LASTEXITCODE." }

    $PublishDir = Join-Path $Artifacts 'publish-temp'
    Remove-Item $PublishDir -Recurse -Force -ErrorAction SilentlyContinue

    $publishArgs = @(
        'publish', 'ChessGUI\ChessGUI.csproj',
        '-c', $Configuration,
        '-r', 'win-x64',
        '-p:BuildProjectReferences=false',
        "-p:Version=$Version",
        '-o', $PublishDir
    )
    if ($SelfContained) {
        $publishArgs += '--self-contained'
        $publishArgs += 'true'
    } else {
        $publishArgs += '--self-contained'
        $publishArgs += 'false'
    }

    & dotnet @publishArgs
    if ($LASTEXITCODE -ne 0) { throw "dotnet publish failed with exit code $LASTEXITCODE." }

    Copy-Item (Join-Path $PublishDir '*') $Stage -Recurse -Force
    Copy-Item (Join-Path $RepoRoot "bin\x64\$Configuration\ChessDLL.dll") $Stage -Force
    Copy-Item (Join-Path $RepoRoot "bin\x64\$Configuration\WinChessUCI.exe") $Stage -Force
    Copy-Item (Join-Path $RepoRoot 'LICENSE') $Stage -Force
    Copy-Item (Join-Path $RepoRoot 'THIRD_PARTY_NOTICES.md') $Stage -Force
    Copy-Item (Join-Path $RepoRoot 'RELEASE_NOTES.md') $Stage -Force

    Get-ChildItem $Stage -File -Recurse |
        Sort-Object FullName |
        Get-FileHash -Algorithm SHA256 |
        ForEach-Object {
            $relative = [IO.Path]::GetRelativePath($Stage, $_.Path)
            "{0} *{1}" -f $_.Hash.ToLowerInvariant(), $relative
        } | Set-Content (Join-Path $Stage 'SHA256SUMS.txt') -Encoding ascii

    Compress-Archive -Path (Join-Path $Stage '*') -DestinationPath $ZipPath -CompressionLevel Optimal
    Write-Host "Created $ZipPath"
}
finally {
    Pop-Location
}
