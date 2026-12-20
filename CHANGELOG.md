# Changelog

Versions before 0.2.0 were test builds and are not available for download.

## 0.2.1

For the game 1.3.7 (Steam build 25907859). The plugin and the font are the same as in 0.2.0. Run the new installer over 0.2.0 and press «Оновити». The language choice is kept.

- 88 lines of the translation are clearer or closer to the original: dialogue, the quest journal, items, books and one faction description.

## 0.2.0

The first public version, for the game 1.3.7 (Steam build 25907859). The plugin, translation and font are the same as in the last test build.

- The Ukrainian text is under CC BY-NC-SA 4.0, the code under the MIT License.
- Each release lists the lines of the translation that changed since the previous one.

## 0.1.6

Test build for Steam build 25907859. The plugin, translation and font are the same as in 0.1.3, 0.1.4 and 0.1.5.

- The installer accepts `globalgamemanagers` with the changes of another mod, adds only its own line and removes only that line. It still refuses a changed plugin list or layout.
- When Steam or another mod has replaced this file, the installer offers «Повернути». It repairs the localization in one step and keeps the language choice.

## 0.1.5

Test build for Steam build 25907859. The plugin, translation and font are the same as in 0.1.3 and 0.1.4.

- A new installation starts the game in Ukrainian. The option in the settings still turns it off, and an update keeps the choice.

## 0.1.4

Test build for Steam build 25907859. The plugin, translation and font are the same as in 0.1.3.

- The dialogs ask in the heading and answer with the button. The game folder stands right below the heading.
- After an installation the installer lists the steps that turn Ukrainian on. Advice on a game changed by another mod is a list of steps too.
- File names and technical reasons moved out of the main text. On Windows they are folded under «Подробиці».

## 0.1.3

Test build for Steam build 25907859. The plugin changed, the translation and the font did not.

- Ukrainian no longer switches off with «Помилка UA» when a long session shows very many interface labels.
- Before an installation the installer says which files it adds and changes.
- When another mod changed the game, the installer says so and leaves everything as it is.

## 0.1.2

Test build for Steam build 25907859. The plugin, translation and font are the same as in 0.1.1.

- The installer finds the game on Steam Deck, where Steam keeps it in `windows_content`. The folder above it can be selected too.
- The mod can be removed after Steam updated or repaired the game, and by any version of the installer. The settings file from Steam stays as it is.
- An installed version is reported as installed. Pressing Enter no longer removes it.
- Each dialog has a short heading, and the game folder is shown small below the text.
- Windows uses its current system dialogs, shows progress and opens the folder selection in the Steam library.
- Problems are explained in Ukrainian. A running game can be closed without starting again, and a report can be saved.
- The installer warns about another mod loader and works on drives without hard links, such as exFAT.

## 0.1.1

Test build for Steam build 25907859.

- Both installers include the plugin, translation and font. No separate payload directory is needed.
- Ukrainian desktop dialogs guide setup on Windows and Linux. Use `--cli` for terminal prompts.
- After recovering an interrupted cleanup, the installer asks before retrying removal.
- Existing 0.1.0 installations with matching game files need no reinstall. A changed package can update the verified previous build without resetting the language choice.

## 0.1.0

Test builds for Steam build 25907859.

- Ukrainian text for dialogue, quests, items, books and menus.
- An «Українська» option in the game's settings. The choice is kept after a restart.
- An installer for Steam Deck and Windows that can update, remove and recover the mod.
- Automatic Steam library discovery, folder selection and a guided check before and after each operation.
