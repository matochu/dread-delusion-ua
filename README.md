# Dread Delusion Ukrainian localization

[English](#quick-install) · [Українською](#про-переклад)

An unofficial mod that adds Ukrainian to the role-playing game Dread Delusion: dialogue, quests, items, books and menus. Ukrainian becomes an extra option in the game's settings, and the original languages stay available.

- **Supported game:** Steam build 25907859 on Windows x64 or Steam Deck.
- **Tested:** earlier builds of this mod on Steam Deck at 1280 × 800, covering switching with a pointer, restart and removal.
- **Not tested yet:** native Windows, controller input in the menu, other resolutions and every translated line on screen.
- **Status:** not released yet. Please do not share the packages: permission for the translated text of the game is pending.
- **Licence:** the project's own work is under the MIT License. It does not cover the original game or its text. The font has its own licences. See [NOTICES.txt](NOTICES.txt).

## Про переклад

Це неофіційний український переклад рольової гри Dread Delusion. Перекладено діалоги, завдання, предмети, книжки й меню. Озвучення та назва гри лишаються оригінальними.

Коротко про встановлення: закрийте гру, розпакуйте архів в окрему теку й запустіть `DelusionUA`. Введіть `status` і шлях до теки гри, потім так само `install`. Перед оновленням гри видаліть переклад командою `remove`. Докладно все описано нижче англійською.

Після встановлення відкрийте налаштування гри й увімкніть українську внизу праворуч. Там само можна повернутися до попередньої мови.

Що важливо в самому перекладі:

- персонажі говорять по-різному: у деяких місцях гри чути українські говірки;
- текст не вказує, якої статі ваш персонаж;
- у грі є лайка, і в перекладі вона теж є.

У репозиторії, в теці `docs/translation`, є словник назв, принципи перекладу й пояснення, як запропонувати правку.

## Quick install

1. Close the game and let Steam finish syncing. Back up your game and saves. In Steam, browse the local files for Dread Delusion. Use the folder containing `Dread Delusion.exe`, not the data folder.
2. Check the archive SHA-256 against the checksum from the trusted provider. Extract the whole archive into a new folder outside the game. Keep the payload folder beside the installer. Use a writable game filesystem that supports hard links. Run one installer at a time as your normal user.
3. On Windows open `DelusionUA.exe`. On Steam Deck use Desktop Mode, open a terminal in the extracted folder and run `./DelusionUA`. Enter `status` and the game folder. If it says `Installed: false` and `Verified.`, run it again with `install` and the same folder. Repeat `status` and expect `Installed: true` and `Verified.`.
4. Start the game through Steam. Open Options and enable Ukrainian in the lower right. Check the menu, then restart and check that the choice persists. Turn the option off to return to your original language.

The installer backs up Unity's plugin registration file and registers the bundled plugin. It does not need a mod loader, a separate font install, changes to Steam launch options or a development environment. Remove the mod before updating the game.

## Before installing

Use a short ASCII-only Steam library path. Spaces are fine. If the installer rejects the location, move the game through Steam. The font cannot be indexed reliably from a Cyrillic path. Use the original game resources, no mod loader and empty launch options. The installer checks the original UI resource and three game binaries. Check the loader, launch options and Steam Cloud yourself. A verified installation confirms files only.

## Update, remove or recover

Close the game first. Use the same prompts and game folder as above. Keep the original extracted package.

- For an update, run `status` from the new package. Compare the receipt and incoming package IDs. Matching IDs mean the plugin, translation and font are identical. Otherwise run `update` and check both IDs now match. Your language choice should persist after restarting the game.
- To uninstall, run `remove` with the installed package, then `status`. Expect the original registration and `Installed: false`. Removal also deletes this mod's language choice.
- If interrupted, use `status`. When a pending operation is reported, run `recover` with the same package and check again. It normally rolls back the operation. If the game changed during removal, recovery completes verified removal instead. If an upgrade was interrupted and Steam changed the game, keep the game closed, preserve the journal and backup and request help. Never delete a pending journal manually. Temporary files reported without a pending operation are left alone. Retry only from a verified state.
- If Steam changed the build, keep the game closed. Use the matching installer to remove verified files even if Steam has restored the original registration. Status can still report an unsupported build after removal. If the registration is unfamiliar or files are modified, keep the backup and ask for help. Never force a restore.
- If the selector shows an error, exit without saving, verify the installation and report the game build and error.

## Contributing

In the repository, `docs/translation/corrections.md` explains how to suggest a correction of the text, and `BUILDING.md` how to build, test and commit.

## If an assistant is helping you

Give the assistant this README and the trusted package. For example, ask it to check compatibility, install the localization if absent and report what it verified. Specify whether it may launch the game.

**For the assistant:** follow only the action the player requested. Confirm the game folder through Steam if possible. If there are multiple copies, ask which to use. Check the archive before running code. If its origin or checksum cannot be established, stop. Do not elevate privileges, close the player's running game, change other mods, edit saves or change Steam settings.

Run from the extracted folder. Replace the example path with the actual game directory. Run each command separately and inspect its result before proceeding.

Windows PowerShell

```powershell
$Game = 'D:\SteamLibrary\steamapps\common\Dread Delusion'
.\DelusionUA.exe status "$Game"
```

Steam Deck Desktop Mode

```sh
game="/path/to/Dread Delusion"
./DelusionUA status "$game"
```

Replace only the action word in the command above. Require exit code 0 and `Verified.` on success. Always repeat `status` after a change.

| Requested action | When to run | Expected result |
|---|---|---|
| `status` | First, and after each operation | `Installed: false` or `Installed: true` |
| `install` | Absent and installation requested | Installed, Ukrainian initially off |
| `update` | Installed and update requested, using the new package | Installed, existing choice retained |
| `remove` | Installed and removal requested | Absent, original registration restored, local language choice removed |
| `recover` | Only for a known interrupted operation, with player approval | Check status for rollback or completed removal after a game update |

If already in the requested state, leave it alone. On a version mismatch, modified files, missing backup, pending operation or other error, stop and show the exact message. Keep the backup and pending files. Never force a replacement or restore files from another build.

Report the platform, action, before and after status, and any errors. Report launch, Ukrainian rendering and persistence separately, only when observed. Leave loading saves to the player.
