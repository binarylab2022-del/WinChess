# Building WinChess

## Windows desktop build

### Prerequisites

Install Visual Studio 2026 with:

- Desktop development with C++;
- .NET desktop development;
- MSVC v145 x64/x86 build tools;
- Windows SDK;
- .NET 10 SDK.

### Visual Studio

1. Clone the repository.
2. Open `ChessProject.slnx`.
3. Select `Release` and `x64`.
4. Build the solution.
5. Start `ChessGUI` for the desktop application, or run `bin/x64/Release/WinChessUCI.exe` for UCI mode.

The WPF process is forced to x64 because it loads the native x64 DLL.

### Command line

From a Visual Studio Developer PowerShell:

```powershell
msbuild ChessProject.slnx /restore /m /p:Configuration=Release /p:Platform=x64
```

Run tests:

```powershell
./scripts/Test-Core.ps1 -Configuration Release
```

Create a distributable ZIP:

```powershell
./scripts/Publish-Release.ps1 -Version 0.1.0
```

## Native tests on Linux, WSL, or macOS

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Or:

```bash
./scripts/test-core.sh
```

The WPF application and native DLL are Windows-specific. The CMake build intentionally targets the portable native test translation unit rather than producing the Windows front ends.

## Common problems

### `ChessDLL.dll` not found

Build `ChessDLL` first in the same `x64` configuration. The project copies the DLL to the WPF output directory, and the release script also copies it explicitly.

### `BadImageFormatException`

Ensure the WPF application and native DLL are both x64. Do not mix Win32 and x64 outputs.

### `std::min` or `std::max` macro errors

The projects define `NOMINMAX` and `WIN32_LEAN_AND_MEAN`. Do not remove these definitions or include Windows headers before the protection in the UCI host.

### Missing SharpVectors package

Run restore again:

```powershell
dotnet restore ChessGUI/ChessGUI.csproj
```
