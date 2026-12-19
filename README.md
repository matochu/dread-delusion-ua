# Dread Delusion Ukrainian localization

Private test build. Do not redistribute. For the Steam Windows build 25907859 only. The new installer and packaged DLL still require runtime testing. Back up your game and close it before testing. Do not run as administrator. No game files are included.

## Installation

Extract the complete archive to a separate, writable folder. Keep the payload folder beside the installer. Use Steam's Browse local files command and locate the folder containing Dread Delusion.exe. On Windows run DelusionUA.exe. In Steam Deck Desktop Mode open a terminal in the extracted directory and run `./DelusionUA`. Enter one action and the game folder when prompted. The same arguments work on the command line.

- `status` checks the game build and existing installation.
- `install` backs up Unity's plugin registration file and registers the plugin locally. Launch through Steam, then enable Ukrainian in the lower right of Options.
- `update` uses the new package and keeps your current selection.
- `remove` restores the verified backup and removes the managed files including your language selection.
- `recover` rolls an interrupted operation back to its previous state. If recovery fails, preserve the files and report the error. Never replace a different game version with an old backup.

Remove the mod before updating the game. If files differ or another mod already changed the registration, stop and investigate. The installer requires a writable filesystem with hard links. Run one instance at a time and keep the game closed until verification finishes. It does not change saves, Steam settings or system fonts.

## Local build

From a clean private source checkout run `go test ./...` and `go run ./cmd/bundle`. This requires Go 1.25 or newer, clang++ with the Windows x64 target and lld-link on PATH. Alternatively set LLD to the absolute path of rust-lld. The output directory dist must not already exist. Check the two archives against SHA256SUMS.txt. The Windows plugin is shared by both packages. No game installation, network access or hosted CI is needed for the build.

No permission to publish this project is implied. See [NOTICES.txt](NOTICES.txt).
