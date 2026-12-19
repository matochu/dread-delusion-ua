# Working on the Ukrainian localization

Read [README](README.md) and [NOTICES.txt](NOTICES.txt) first. Use English for development notes and Ukrainian for the translation. Preserve unrelated work. Keep this checkout private. Do not configure remotes, publish, send messages or upload builds without explicit owner approval.

## Source and compatibility

- This export is prepared from the development project. Make durable changes upstream and regenerate into a fresh directory. Compare changes before replacing any local work. Keep this guide and its Claude counterpart identical.
- Target Steam build 25907859. Preserve the executable, player, assembly and registration hash checks in [main.go](main.go). Stop on an unknown build. Never distribute game files, original tables, backups, logs, saves, credentials or private paths.
- Keep Ukrainian optional and independent of all four stock languages. Preserve the bottom right control, saved selection, stock layout and automatic font fitting. Keep the bundled font and notices together. Do not add a loader, change Steam settings or require a system font.
- Preserve the 12,353 keyed rows, all 23 literal lookups, placeholders, markup and special tokens. The exported table omits the original column content. Review unchanged translations before distribution. Treat generated native code and content as outputs.

## Offline verification

1. Use a clean checkout with no dist directory, Go 1.25 or newer, clang++ targeting Windows x64 and lld-link on PATH. Alternatively set LLD to the absolute path of rust-lld. Run `GOPROXY=off GOWORK=off go test -count=1 ./...` and `GOPROXY=off GOWORK=off go run ./cmd/bundle`. Never delete an existing build to make room.
2. Compare SHA-256 for both archives with an independent clean build using the same toolchain. Inspect both archives for the same DLL, table and font. Keep developer instructions in this checkout. The README is the single guide for players and their assistants.
3. Run the development project's private fixture tests separately. Cover modified files, wrong version, interrupted writes, recovery, update with selection retained and exact uninstall. Standalone Go tests do not cover the installed game.

## Device acceptance

Use only the owner's released device procedure. Record the archive hash, platform, game version, original file hashes, sync state and backups before changes. Require clean stock resources and a stopped game for installation. Run the packaged installer itself. Do not substitute manual DLL placement or a diagnostic build.

Check normal Steam launch, Options with pointer and controller, original languages, Ukrainian glyphs and automatic scaling. Verify selection after restart and after update. Only load a verified test copy in slot three when authorized. Preserve screenshots and logs privately. Stop on uncertainty. Verify removal and restoration of every original hash including saves. Report failures and untested platforms separately. A Deck result cannot qualify native Windows.
