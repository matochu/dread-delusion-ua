# Working on the Ukrainian localization

Read [README](README.md), [BUILDING](BUILDING.md) and [NOTICES.txt](NOTICES.txt) first. Write development notes in English and the translation in Ukrainian. Preserve unrelated work. Keep this file and its Claude counterpart identical.

Do not configure remotes, push, publish, send messages or upload builds without explicit owner approval.

## Translation text

- `content/uk.tsv` is synchronized from the development project by its tool. Do not edit it by hand: the next synchronization rejects or replaces the edit. Describe a correction as [corrections](docs/translation/corrections.md) explains.
- Keep the 12,353 rows, their keys and order, and all 23 literal lookups. Keep placeholders, markup and special tokens in every line.
- Follow the [glossary](docs/translation/glossary.md) and the [principles](docs/translation/principles.md).

## Code

- Support only Steam build 25907859. Preserve the hash checks of the game files in [main.go](main.go). Stop on an unknown build.
- Keep Ukrainian optional and independent of the four original languages. Preserve the option in the bottom right, the saved choice, the original layout and automatic font fitting.
- Do not add a mod loader, change Steam settings or require a system font. Keep the bundled font and its notices together.
- [native/plugin.cpp](native/plugin.cpp) lists the parts of the plugin. Edit them here: this is their source. The plugin has no C runtime and one thread. Never keep a managed pointer between timer callbacks.

## Never commit

Game files, the original text of the game, backups, logs, saves, credentials or private paths.

## Before a commit

Follow the commit rules in [BUILDING](BUILDING.md). Commit only when the person you work for asks.

Run `go vet ./...`, `go test ./...` and `go run ./cmd/uatool check`. After a change to the plugin, installer or packaging, also build as BUILDING describes. These checks do not start the game: report game behaviour as tested only when it was observed.
