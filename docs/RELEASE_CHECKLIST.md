# Public Release Checklist

Before publishing a tagged release:

- [ ] Confirm that all contributors authorized publication under the chosen license.
- [ ] Confirm that no private data, credentials, local paths, or proprietary source files are included.
- [ ] Review `THIRD_PARTY_NOTICES.md` and preserve the chess-piece attribution.
- [ ] Run the native regression tests locally.
- [ ] Confirm the Windows CI build is green.
- [ ] Test `WinChess.exe` on a clean x64 Windows machine.
- [ ] Test `WinChessUCI.exe` in at least one independent UCI GUI.
- [ ] Verify FEN, PGN, perft, analysis, stop, undo, and benchmark operations.
- [ ] Update `CHANGELOG.md` and `RELEASE_NOTES.md`.
- [ ] Set the project version and create a `vX.Y.Z` tag.
- [ ] Verify ZIP contents and SHA-256 checksums.
- [ ] State clearly that binaries are unsigned when no code-signing certificate is used.
