[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^\d+\.\d+\.\d+([-.][0-9A-Za-z.-]+)?$')]
    [string]$Version,

    [ValidateSet('Release')]
    [string]$Configuration = 'Release',

    [switch]$SelfContained
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$Artifacts = Join-Path $RepoRoot 'artifacts'
$PackageName = "WinChess-$Version-win-x64"
$Stage = Join-Path $Artifacts $PackageName
$ZipPath = Join-Path $Artifacts "$PackageName.zip"
$ZipChecksumPath = "$ZipPath.sha256"
$PublishDir = Join-Path $Artifacts 'publish-temp'

function Resolve-MSBuild {
    $command = Get-Command msbuild.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} `
        'Microsoft Visual Studio\Installer\vswhere.exe'

    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw @'
MSBuild.exe was not found.
Install Visual Studio or Visual Studio Build Tools with:
- MSBuild
- Desktop development with C++
- .NET desktop build tools
Then run this script again.
'@
    }

    $path = & $vswhere `
        -latest `
        -products * `
        -requires Microsoft.Component.MSBuild `
        -find 'MSBuild\**\Bin\MSBuild.exe' |
        Select-Object -First 1

    if (-not $path) {
        throw 'MSBuild.exe was not found in the installed Visual Studio instance.'
    }

    return $path
}

function Invoke-MSBuild {
    param(
        [Parameter(Mandatory = $true)]
        [string[]]$Arguments,

        [Parameter(Mandatory = $true)]
        [string]$FailureMessage
    )

    Write-Host "`nMSBuild $($Arguments -join ' ')" -ForegroundColor DarkGray
    & $script:MSBuild @Arguments

    if ($LASTEXITCODE -ne 0) {
        throw "$FailureMessage Exit code: $LASTEXITCODE."
    }
}

function Get-CompatibleRelativePath {
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string]$BasePath,

        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string]$TargetPath
    )

    $baseFullPath = [IO.Path]::GetFullPath($BasePath)
    $targetFullPath = [IO.Path]::GetFullPath($TargetPath)

    $separator = [IO.Path]::DirectorySeparatorChar
    $trimCharacters = [char[]]@(
        [IO.Path]::DirectorySeparatorChar,
        [IO.Path]::AltDirectorySeparatorChar
    )

    $basePrefix = $baseFullPath.TrimEnd($trimCharacters) + $separator

    if (-not $targetFullPath.StartsWith(
        $basePrefix,
        [StringComparison]::OrdinalIgnoreCase
    )) {
        throw "The target path is outside the package directory: $targetFullPath"
    }

    return $targetFullPath.Substring($basePrefix.Length)
}

function Resolve-ProjectAssemblyName {
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string]$ProjectPath
    )

    if (-not (Test-Path -LiteralPath $ProjectPath -PathType Leaf)) {
        throw "Project file was not found: $ProjectPath"
    }

    [xml]$projectXml = Get-Content `
        -LiteralPath $ProjectPath `
        -Raw

    $assemblyNameNode = $projectXml.SelectSingleNode(
        '/Project/PropertyGroup/AssemblyName'
    )

    if (
        $null -ne $assemblyNameNode -and
        -not [string]::IsNullOrWhiteSpace($assemblyNameNode.InnerText)
    ) {
        return $assemblyNameNode.InnerText.Trim()
    }

    return [IO.Path]::GetFileNameWithoutExtension($ProjectPath)
}

function Copy-RequiredFile {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Source,

        [Parameter(Mandatory = $true)]
        [string]$Destination
    )

    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) {
        throw "Required release file was not found: $Source"
    }

    Copy-Item `
        -LiteralPath $Source `
        -Destination $Destination `
        -Force
}

function Copy-OptionalFile {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Source,

        [Parameter(Mandatory = $true)]
        [string]$Destination
    )

    if (Test-Path -LiteralPath $Source -PathType Leaf) {
        Copy-Item `
            -LiteralPath $Source `
            -Destination $Destination `
            -Force
    }
}

$MSBuild = Resolve-MSBuild
$GuiProjectPath = Join-Path $RepoRoot 'ChessGUI\ChessGUI.csproj'
$GuiAssemblyName = Resolve-ProjectAssemblyName `
    -ProjectPath $GuiProjectPath
$GuiExecutableName = "$GuiAssemblyName.exe"
$GuiAssemblyFileName = "$GuiAssemblyName.dll"

Write-Host "GUI assembly name: $GuiAssemblyName" -ForegroundColor DarkGray

New-Item `
    -ItemType Directory `
    -Path $Artifacts `
    -Force |
    Out-Null

Remove-Item $Stage `
    -Recurse `
    -Force `
    -ErrorAction SilentlyContinue

Remove-Item $PublishDir `
    -Recurse `
    -Force `
    -ErrorAction SilentlyContinue

Remove-Item $ZipPath `
    -Force `
    -ErrorAction SilentlyContinue

Remove-Item $ZipChecksumPath `
    -Force `
    -ErrorAction SilentlyContinue

New-Item `
    -ItemType Directory `
    -Path $Stage `
    -Force |
    Out-Null

New-Item `
    -ItemType Directory `
    -Path $PublishDir `
    -Force |
    Out-Null

Push-Location $RepoRoot

try {
    Write-Host "`n=== Building WinChess solution ===" -ForegroundColor Cyan

    Invoke-MSBuild `
        -Arguments @(
            'ChessProject.slnx',
            '/restore',
            '/t:Rebuild',
            '/m:1',
            '/nr:false',
            "/p:Configuration=$Configuration",
            '/p:Platform=x64',
            "/p:Version=$Version",
            '/verbosity:minimal'
        ) `
        -FailureMessage 'Solution build failed.'

    Write-Host "`n=== Building native correctness tests ===" -ForegroundColor Cyan

    Invoke-MSBuild `
        -Arguments @(
            'ChessTests\ChessCoreTests.vcxproj',
            '/t:Rebuild',
            '/m:1',
            '/nr:false',
            "/p:Configuration=$Configuration",
            '/p:Platform=x64',
            '/verbosity:minimal'
        ) `
        -FailureMessage 'Test build failed.'

    $NativeOutput = Join-Path $RepoRoot "bin\x64\$Configuration"
    $TestExe = Join-Path $NativeOutput 'WinChessCoreTests.exe'

    if (-not (Test-Path -LiteralPath $TestExe -PathType Leaf)) {
        throw "Native test executable was not found: $TestExe"
    }

    Write-Host "`n=== Running native correctness tests ===" -ForegroundColor Cyan
    & $TestExe

    if ($LASTEXITCODE -ne 0) {
        throw "Native tests failed with exit code $LASTEXITCODE."
    }

    $UciExe = Join-Path $NativeOutput 'WinChessUCI.exe'

    if (-not (Test-Path -LiteralPath $UciExe -PathType Leaf)) {
        throw "UCI executable was not found: $UciExe"
    }

    Write-Host "`n=== Running UCI smoke test ===" -ForegroundColor Cyan

    $uciOutput = @"
uci
isready
quit
"@ | & $UciExe

    $uciOutput | ForEach-Object { Write-Host $_ }

    if (-not ($uciOutput -contains 'uciok')) {
        throw 'UCI smoke test failed: uciok was not returned.'
    }

    if (-not ($uciOutput -contains 'readyok')) {
        throw 'UCI smoke test failed: readyok was not returned.'
    }

    Write-Host "`n=== Publishing WPF application ===" -ForegroundColor Cyan

    $selfContainedValue = if ($SelfContained) { 'true' } else { 'false' }

    Invoke-MSBuild `
        -Arguments @(
            $GuiProjectPath,
            '/restore',
            '/t:Publish',
            '/m:1',
            '/nr:false',
            "/p:Configuration=$Configuration",
            '/p:Platform=x64',
            '/p:RuntimeIdentifier=win-x64',
            "/p:SelfContained=$selfContainedValue",
            '/p:PublishSingleFile=false',
            '/p:BuildProjectReferences=false',
            "/p:Version=$Version",
            "/p:PublishDir=$PublishDir\",
            '/verbosity:minimal'
        ) `
        -FailureMessage 'WPF publication failed.'

    $PublishedGui = Join-Path $PublishDir $GuiExecutableName

    if (-not (Test-Path -LiteralPath $PublishedGui -PathType Leaf)) {
        throw "Published GUI executable was not found: $PublishedGui"
    }

    Write-Host "`n=== Staging release package ===" -ForegroundColor Cyan

    Copy-Item `
        -Path (Join-Path $PublishDir '*') `
        -Destination $Stage `
        -Recurse `
        -Force

    Copy-RequiredFile `
        -Source (Join-Path $NativeOutput 'ChessDLL.dll') `
        -Destination $Stage

    Copy-RequiredFile `
        -Source $UciExe `
        -Destination $Stage

    Copy-RequiredFile `
        -Source (Join-Path $RepoRoot 'LICENSE') `
        -Destination $Stage

    Copy-OptionalFile `
        -Source (Join-Path $RepoRoot 'THIRD_PARTY_NOTICES.md') `
        -Destination $Stage

    Copy-OptionalFile `
        -Source (Join-Path $RepoRoot 'RELEASE_NOTES.md') `
        -Destination $Stage

    Copy-OptionalFile `
        -Source (Join-Path $RepoRoot 'README.md') `
        -Destination $Stage

    Copy-OptionalFile `
        -Source (Join-Path $RepoRoot 'AUTHORS.md') `
        -Destination $Stage

    Set-Content `
        -LiteralPath (Join-Path $Stage 'VERSION.txt') `
        -Value $Version `
        -Encoding ascii

    $requiredPackageFiles = @(
        $GuiExecutableName,
        $GuiAssemblyFileName,
        'ChessDLL.dll',
        'WinChessUCI.exe',
        'LICENSE',
        'VERSION.txt'
    )

    foreach ($fileName in $requiredPackageFiles) {
        $requiredPath = Join-Path $Stage $fileName

        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "Required file is missing from the staged package: $requiredPath"
        }
    }

    Write-Host "`n=== Generating package checksums ===" -ForegroundColor Cyan

    $checksumLines = Get-ChildItem `
        -LiteralPath $Stage `
        -File `
        -Recurse |
        Sort-Object FullName |
        ForEach-Object {
            $hash = Get-FileHash `
                -LiteralPath $_.FullName `
                -Algorithm SHA256

            $relative = Get-CompatibleRelativePath `
                -BasePath $Stage `
                -TargetPath $_.FullName

            '{0} *{1}' -f $hash.Hash.ToLowerInvariant(), $relative
        }

    $checksumLines |
        Set-Content `
            -LiteralPath (Join-Path $Stage 'SHA256SUMS.txt') `
            -Encoding ascii

    Write-Host "`n=== Creating ZIP package ===" -ForegroundColor Cyan

    Compress-Archive `
        -Path (Join-Path $Stage '*') `
        -DestinationPath $ZipPath `
        -CompressionLevel Optimal `
        -Force

    if (-not (Test-Path -LiteralPath $ZipPath -PathType Leaf)) {
        throw "Release ZIP was not created: $ZipPath"
    }

    $zipHash = Get-FileHash `
        -LiteralPath $ZipPath `
        -Algorithm SHA256

    '{0} *{1}' -f `
        $zipHash.Hash.ToLowerInvariant(), `
        [IO.Path]::GetFileName($ZipPath) |
        Set-Content `
            -LiteralPath $ZipChecksumPath `
            -Encoding ascii

    Write-Host "`nRelease package created successfully." -ForegroundColor Green
    Write-Host "Package directory : $Stage"
    Write-Host "ZIP file          : $ZipPath"
    Write-Host "ZIP checksum      : $ZipChecksumPath"
}
finally {
    Pop-Location

    Remove-Item $PublishDir `
        -Recurse `
        -Force `
        -ErrorAction SilentlyContinue
}
