# Releases and packages

## A release

The program updates itself from the files of a release, so their names must be exactly these:

- `WinDjView-Extended-<version>-x64.zip` and `WinDjView-Extended-<version>-x86.zip`, with `WinDjView.exe` inside;
- `SHA256SUMS.txt` with the checksums of both archives. Without it the program does not offer the release;
- the tag of the release is `v<version>`, and it is the latest one, not a draft and not a pre-release.

How to make them:

1. Set the version in `WinDjView.rc`, `Languages\Russian\WinDjViewRU.rc` and `README.md`, describe it in `changes.txt`.
2. Run the tests: `tests\test.cmd`, `tests\test.cmd x64`, `tests\test.cmd asan`.
3. `pwsh packaging\make-release.ps1 -Build` builds the program, puts the three files into `dist` and
   writes the version and the checksums to the manifests below. It stops if the versions are different somewhere.
4. Commit, publish the release with the files from `dist` and do not build them again: the checksums would change.
5. Start the workflow *Check release* on GitHub: it downloads the release on a clean computer and starts the program.

## Packages

- `scoop/windjview-extended.json` for Scoop. Test: `scoop install .\packaging\scoop\windjview-extended.json`.
  To publish it, send a pull request to the `ScoopInstaller/Extras` bucket.
- `winget/` for winget (`sergiokapone.WinDjViewExtended`, 3 files). Test: `winget validate packaging\winget` and
  `winget install --manifest packaging\winget` (needs `winget settings --enable LocalManifestFiles`).
  To publish it, send the files as a pull request to `microsoft/winget-pkgs`, to the folder
  `manifests/s/sergiokapone/WinDjViewExtended/<version>/`.
