# Working on the Ukrainian localization

Read [README](README.md), [BUILDING](BUILDING.md) and [NOTICES.txt](NOTICES.txt) first. Write development notes in English and the translation in Ukrainian. Preserve unrelated work. Keep this file and its Claude counterpart identical.

Do not configure remotes, push, publish, send messages or upload builds without explicit owner approval.

## Translation text

- `content/uk.tsv` is synchronized from the development project by its tool. Do not edit it by hand: the next synchronization rejects or replaces the edit. Describe a correction as [corrections](docs/translation/corrections.md) explains.
- Keep the 12,353 rows, their keys and order, and all 23 literal lookups. Keep placeholders, markup and special tokens in every line.
- Follow the [glossary](docs/translation/glossary.md), the [principles](docs/translation/principles.md) and the [voices](docs/translation/dialects.md).
- Before proposing a line, read its scene: `go run ./cmd/uatool find KEY 5`. The English is not here. If the meaning is unclear, say so and do not guess.
- The player has no gender, also in lines said to the player: no past tense, adjective or participle that shows it. A character called "they" in English takes the plural and no gender.
- The player speaks plain modern Ukrainian in short sentences. Not in the player's lines: «щодо», «наразі», «вельми», «здійснити», «надати», «окей», «капець», «круто».
- Addresses with «душа» stay in the nominative: «смертна душа».
- Avoid calques such as «в порядку» and «я маю на увазі», participles in -учий and -ючий, and pronouns that point to the wrong noun.
- No dialect, joke or stronger swearing in lines about grief, famine or sacrifice. Propose a new dialect word, meme or swear word separately, with the reason.

## Code

- Support only Steam build 25907859. Preserve the hash checks of the game files in [main.go](main.go). Stop on an unknown build.
- `globalgamemanagers` is shared with other mods. [settings.go](settings.go) checks its layout and plugin list, adds one line and removes only that line. Never restore the whole file from the backup.
- Keep Ukrainian optional and independent of the four original languages. Preserve the option in the bottom right, the saved choice, the original layout and automatic font fitting.
- Do not add a mod loader, change Steam settings or require a system font. Keep the bundled font and its notices together.
- [native/plugin.cpp](native/plugin.cpp) lists the parts of the plugin. Edit them here: this is their source. The plugin has no C runtime and one thread. Never keep a managed pointer between timer callbacks.

## Never commit

Game files, the original text of the game, backups, logs, saves, credentials or private paths.

## Before a commit

Follow the commit rules in [BUILDING](BUILDING.md). Commit only when the person you work for asks.

Run `go vet ./...`, `go test ./...` and `go run ./cmd/uatool check`. After a change to the plugin, installer or packaging, also build as BUILDING describes. These checks do not start the game: report game behaviour as tested only when it was observed.
