# Development and releases

## Everyday changes

Use [BUILDING](BUILDING.md) for the toolchain, offline builds and commit format. Keep unrelated installer, translation and documentation changes in separate commits. Leave [VERSION](VERSION) unchanged until a build is ready for private testing. The version belongs to the whole package.

Run these checks at the repository root before committing.

```sh
go vet ./...
go test ./...
go run ./cmd/uatool check
```

For changes to the plugin, installer or packaging, also follow the [build instructions](BUILDING.md#build). The tests use disposable fixtures. They do not prove in-game behavior.

## Installer interfaces

Both interfaces use the same inspection, transaction and verification code. Running without arguments opens Ukrainian dialogs on Windows and on Linux desktops with KDialog or Zenity. Use `--cli` for text prompts. Explicit commands and `verify` bypass the desktop code. Test cancellation, manual folder selection, an interrupted operation and removal confirmation after changes.

The first button of a dialog is the default in KDialog, so it must never remove the mod. Give each error a player can meet a name in [main.go](main.go) and its Ukrainian advice in `explain` in [desktop.go](desktop.go). The terminal output stays in English because scripts read it.

The Windows tests open the real dialogs and press their buttons. CI keeps their pictures in the `windows-dialogs` artifact of each run. Check them after a change of a text or a dialog. Linux tests simulate dialog responses. Test actual rendering separately. The bundle tests build an installer with synthetic embedded data on each host and run its verification command. The real DLL and translation are packaged only for version changes in CI.

## What triggers a release

The [workflow](.github/workflows/check.yml) runs checks on Linux and Windows for branch pushes and pull requests. Only a push to private `main` that changes the value of [VERSION](VERSION) between the previous and final commits builds release archives. A merge counts as a push. Editing the changelog alone, pushing a tag or reverting a version change within the same push does not release anything.

CI creates a private GitHub prerelease tagged `vX.Y.Z` at the tested commit. No manual job, tag or upload is needed. After publication, a Windows runner checks the actual ZIP checksum, runs the packaged installer with `verify` and compares its embedded manifest with the Linux result. Check this job before sharing a build. The workflow does not expire or replace release assets. Existing `ci-…` tags are historical test builds. For 0.1.0, [the guided installer](https://github.com/matochu/dread-delusion-ua/releases/tag/ci-50490333419-1) supersedes the earlier command-prompt build.

## Prepare a version

1. Review the changes, the supported Steam build and the installation and recovery instructions in [README](README.md). Check the notices and keep the repository private. Public distribution is a separate decision.
2. Check updates from the previous package. Find its `Package ID` in the previous package job log or the matching installer's `status` output. This ID identifies the DLL, translation and font together. The version, installer and archive hashes are separate. If the payload changes, review the prior ID for inclusion in `predecessors` in [main.go](main.go) and test the upgrade. The package job compares the new build with the latest `v…` release and stops if its ID is missing. A matching ID means the installed files already match. The installer skips the upgrade even if the ID is also in the compatibility list. Keep the matching old installer for recovery.
3. Choose an unused version written as three decimal components without a leading `v` or leading zeroes. Set [VERSION](VERSION) and rename the `## Unreleased` section of [CHANGELOG](CHANGELOG.md) to a matching `## X.Y.Z`, or add one with the player-facing changes. Commit these together. A missing section fails the tests.
4. Run the checks above. Build twice from clean copies with the same toolchain and compare checksums. Different compilers can produce different DLLs. Use the actual CI archives for final acceptance.
5. Deliver the version change to private `main` with the reviewed changes. Check the [Actions run](https://github.com/matochu/dread-delusion-ua/actions) for that commit. Both test jobs must pass. The package job builds the Windows DLL and two installers, checks their hashes and compares the payloads before creating the release.

## Verify the published files

Open [Releases](https://github.com/matochu/dread-delusion-ua/releases). Match the tag and commit to the CI run. Download the Windows ZIP, Steam Deck tar.gz and SHA256SUMS.txt into one empty folder. Ignore GitHub's generated source archives.

Run `shasum -a 256 -c SHA256SUMS.txt` on macOS or `sha256sum -c SHA256SUMS.txt` on Linux. On Windows run `Get-FileHash -Algorithm SHA256 -Path *.zip,*.tar.gz` in PowerShell. Compare both digests with the package log. Keep the tested archives.

Before promoting a build, check fresh installation, upgrade with the language choice preserved, restart, removal and interrupted-operation recovery on the intended platforms. Record what was actually tested. A successful CI run alone does not establish game compatibility.

## If a release is missing

- Check whether the push changed the final version on private main. A skipped package job is expected for ordinary changes.
- For a failed check, inspect the first failing step. A fix pushed with an unchanged version runs checks only. Use a fresh version for a new candidate.
- If the tag, draft or release already exists, inspect its commit and files before proceeding. Never overwrite an earlier build. If downloads disagree with the job log, stop using that package and keep the previous verified release available.
