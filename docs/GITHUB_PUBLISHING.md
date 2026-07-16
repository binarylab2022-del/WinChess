# Publishing to GitHub

The target repository is:

```text
https://github.com/binarylab2022-del/WinChess
```

## First upload from PowerShell

Extract the prepared archive, open PowerShell in the extracted `WinChess` folder, and run:

```powershell
git init
git branch -M main
git add .
git commit -m "Initial open-source release of WinChess"
git remote add origin https://github.com/binarylab2022-del/WinChess.git
git push -u origin main
```

If `origin` already exists:

```powershell
git remote set-url origin https://github.com/binarylab2022-del/WinChess.git
git push -u origin main
```

## Create the first tagged release

After the GitHub Actions build succeeds:

```powershell
git tag -a v0.1.0 -m "WinChess 0.1.0"
git push origin v0.1.0
```

The tag triggers `.github/workflows/release.yml`, which builds, tests, packages, and attaches the Windows x64 ZIP to a GitHub Release.

## Recommended repository settings

- Set `main` as the default branch.
- Enable Issues and Discussions if community feedback is desired.
- Enable private vulnerability reporting.
- Protect `main` after CI is confirmed working.
- Require the `Build and test` workflow before merging pull requests.
- Add repository topics such as `chess`, `chess-engine`, `uci`, `wpf`, `cpp`, and `dotnet`.
