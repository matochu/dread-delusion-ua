# Building

The build makes two archives, one for Windows and one for Steam Deck. Both hold the same plugin, translation table and font. It needs no game files and no network access.

The plugin, the installer and the tools are edited in this repository. Only `content/uk.tsv` comes from the development project.

## Requirements

- Go 1.25 or newer.
- `clang++` that can target Windows x64. Apple Clang works.
- An LLD linker: `lld-link` on PATH, or `rust-lld` from a Rust toolchain named in the `LLD` variable.

The last verified build used Go 1.27.5, Apple Clang 21.0.0 and `rust-lld` from Rust nightly-2026-10-10 on macOS. Another compiler or linker may produce a different DLL, and the package ID changes with it.

## Test

```sh
go vet ./...
go test ./...
```

These tests check the translation table, the archives and parts of the installer. They do not start the game.

## Translation tools

```sh
go run ./cmd/uatool check
go run ./cmd/uatool find care44 2
```

`check` reports lost markup and placeholders, Russian letters, Latin letters inside Ukrainian words and characters the font lacks. `find` shows rows by key, literal token or part of the text, here with two rows on each side. For an interface label, copy the token after `UILIT *` and run `go run ./cmd/uatool find 0f9e4393bf029c7a` with that token.

`content/markup.tsv` records the markup each row must have. After a reviewed change of markup, update it with `go run ./cmd/uatool baseline` and check the difference in Git.

## Build

```sh
go run ./cmd/bundle
```

With `rust-lld`, use its full path:

```sh
LLD=/path/to/rust-lld go run ./cmd/bundle
```

The archives and `SHA256SUMS.txt` appear in `dist`. The archive names hold the version. The command stops if `dist` already exists. Move the old folder away first.

To check that a build is reproducible, build again in a second clean clone with the same tools and compare both `SHA256SUMS.txt` files.

## Commits

Write `type(scope): what the commit does` in English, in lower case, as an instruction, without a full stop, up to 72 characters.

- Types: `feat`, `fix`, `docs`, `test`, `ci`, `refactor`. Scopes, when one fits: `plugin`, `installer`, `tools`, `translation`.
- Add a body of one or two sentences only when the reason is not clear from the subject.
- Do not add lines about the tool that wrote the commit, such as `Co-Authored-By` for an AI assistant.
- Put one finished change in a commit and stage only its files.
- Run the checks first and do not skip a failing one.
- Describe a change that players notice in `CHANGELOG.md`, in the same commit.

## Prepare a version

1. Set the new number in `VERSION` and describe the changes in a section of `CHANGELOG.md` with the same number. The build stops without it.
2. Add the package ID of the previous published version to `predecessors` in `main.go`. Without it players cannot update. The build prints the ID of each new package.
3. Test, build twice from clean clones and compare the checksums.
4. Check installing, updating and removing in the game before publishing.

## Continuous integration

Pushes and pull requests run the Go checks on Linux and Windows. Once both pass, Linux builds the Windows DLL and both archives, checks SHA-256 and compares their payloads. The workflow does not start the game.

On a private push to main, open Actions, choose the successful Check run for your commit and download the DelusionUA artifact under Artifacts within 14 days. Extract the outer ZIP to get both installers and SHA256SUMS.txt. Compare the archive hashes with the package job log before extracting the installer for your platform. Keep that installer for removal. A CI artifact is a test build, not a release.

## Supported game

The plugin and the installer work only with Steam build 25907859. They compare the hashes of the game files and refuse any other version. The plugin calls fixed addresses inside the game, so a new game version needs new research, not only new hashes.
