# Building

The build makes two archives, one for Windows and one for Steam Deck. Both hold the same plugin, translation table and font. It needs no game files and no network access.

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

`check` reports lost markup and placeholders, Russian letters, Latin letters inside Ukrainian words and characters the font lacks. `find` shows rows by key or by a part of the text, here with two rows on each side.

`content/markup.tsv` records the markup each row must have. After a reviewed change of markup, update it with `go run ./cmd/uatool baseline` and check the difference in Git.

## Build

```sh
go run ./cmd/bundle
```

With `rust-lld`, use its full path:

```sh
LLD=/path/to/rust-lld go run ./cmd/bundle
```

The archives and `SHA256SUMS.txt` appear in `dist`. The command stops if `dist` already exists. Move the old folder away first.

To check that a build is reproducible, build again in a second clean clone with the same tools and compare both `SHA256SUMS.txt` files.

## Supported game

The plugin and the installer work only with Steam build 25907859. They compare the hashes of the game files and refuse any other version. The plugin calls fixed addresses inside the game, so a new game version needs new research, not only new hashes.
