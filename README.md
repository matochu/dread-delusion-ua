# Dread Delusion Ukrainian localization

[English](#before-installing) · [Українською](#про-переклад)

An unofficial mod that adds Ukrainian to the role-playing game Dread Delusion: dialogue, quests, items, books and menus. Ukrainian becomes an extra option in the game's settings, and the original languages stay available.

**[Download](https://github.com/matochu/dread-delusion-ua/releases/latest)** · **[Завантажити](https://github.com/matochu/dread-delusion-ua/releases/latest)**

| | |
|---|---|
| ![The intro in Ukrainian](docs/pictures/intro.jpg) | ![The Ukrainian option in the settings](docs/pictures/options.jpg) |
| ![Attributes](docs/pictures/stats.jpg) | ![The quest journal](docs/pictures/quests.jpg) |

- **Game version:** 1.3.7, Steam build 25907859. Packages are built for Windows x64 and Steam Deck.
- **Checked in the game on Steam Deck:** installation, first start, settings, inventory, attributes, quests and removal, at 1280 × 800.
- **Not checked yet:** the game on a Windows PC, other resolutions and every line on screen. The installer itself was tested on Windows.
- **How it was made:** the translation was prepared with the help of AI, with the terms, voices and corrections decided by the author. If a line sounds wrong, [tell us](https://github.com/matochu/dread-delusion-ua/issues/new/choose).
- **Licence:** the code is under the [MIT License](LICENSE), the Ukrainian text under [CC BY-NC-SA 4.0](LICENSE-TRANSLATION.txt): share and change it with credit, without selling it, under the same licence. Neither covers the original game or its text. The font has its own licences. See [NOTICES.txt](NOTICES.txt).

## Про переклад

Це неофіційний український переклад рольової гри Dread Delusion. Перекладено діалоги, завдання, предмети, книжки й меню. Озвучення та назва гри лишаються оригінальними.

**[Завантажити останню версію](https://github.com/matochu/dread-delusion-ua/releases/latest)**

- **Версія гри:** 1.3.7, збірка Steam 25907859. Номер версії видно в головному меню вгорі ліворуч.
- **Перевірено в грі на Steam Deck:** встановлення, перший запуск, налаштування, речі, здібності, завдання й видалення.
- **Ще не перевірено:** гру на комп’ютері з Windows, інші роздільності екрана й кожен рядок тексту. Сам інсталятор у Windows перевірено.
- **Як зроблено:** переклад підготовлено за допомогою ШІ. Назви, голоси персонажів і правки визначає автор. Якщо рядок звучить не так, [напишіть нам](https://github.com/matochu/dread-delusion-ua/issues/new/choose).
- **Ліцензія:** український текст можна поширювати й змінювати за умовами [CC BY-NC-SA 4.0](LICENSE-TRANSLATION.txt): вказуйте авторство, не продавайте й лишайте ту саму ліцензію. Код відкрито за ліцензією MIT.

### Перед встановленням

Закрийте гру, дочекайтеся синхронізації Steam Cloud і зробіть резервні копії гри та збережень. Потрібні оригінальні файли гри, порожні параметри запуску й відсутність завантажувачів модів. Шлях до гри має бути коротким, лише із символами ASCII. Пробіли допустимі. Потрібні права запису.

### Встановлення

1. Завантажте архів для Windows або Steam Deck зі [сторінки випуску](https://github.com/matochu/dread-delusion-ua/releases/latest). За бажання звірте його SHA-256 з файлом `SHA256SUMS.txt` на тій самій сторінці. Розпакуйте весь архів в окрему теку поза грою. DLL, переклад і шрифт уже вбудовані в інсталятор.
2. У Windows відкрийте `DelusionUA.exe`. На Steam Deck перейдіть у режим робочого столу, відкрийте розпаковану теку в Dolphin і запустіть `DelusionUA`. Якщо потрібно, у властивостях файлу дозвольте виконання. Запускайте один інсталятор зі звичайними правами. Програма не має цифрового підпису, тому Windows може показати попередження SmartScreen. Якщо контрольна сума архіву збіглася, натисніть «Докладніше», а потім «Усе одно виконати».
3. Перевірте теку гри. Якщо потрібно, натисніть «Змінити теку…» та виберіть теку з `Dread Delusion.exe`. Натисніть «Встановити» й дочекайтеся підтвердження перевірки файлів. Якщо на Linux вікно не з’явилося, відкрийте термінал у розпакованій теці та виконайте `./DelusionUA --cli`.
4. Запустіть гру через Steam. Вона одразу буде українською. Щоб повернути попередню мову, зніміть позначку «Українська» внизу праворуч у налаштуваннях. Гра запам’ятає вибір.

### Видалення й проблеми

- **Видалити мод:** закрийте гру, відкрийте інсталятор і виберіть «Видалити», потім «Так, видалити». Зробіть це перед оновленням гри.
- **Українська зникла після оновлення чи перевірки файлів у Steam або після встановлення іншого мода:** відкрийте інсталятор і виберіть «Повернути». Вибір мови збережеться. Якщо ця версія гри не підтримується, інсталятор запропонує лише «Прибрати залишки».
- **Інші моди:** інсталятор додає у файл гри `globalgamemanagers` лише свій рядок, а під час видалення забирає тільки його. Зміни інших модів у налаштуваннях гри лишаються. Якщо інший мод змінив список плагінів або будову файлу, інсталятор відмовиться його змінювати. З модом [Extended LOD](https://www.nexusmods.com/dreaddelusion/mods/15) на Steam Deck перевірено запуск і меню. Інших модів не перевіряли.
- **Операцію перервано:** відкрийте той самий інсталятор і виберіть «Відновити». Не видаляйте файли мода вручну.
- **Помилка:** натисніть «Зберегти звіт». Файл з’явиться поруч з інсталятором або в домашній теці. Перегляньте його й додайте до повідомлення про проблему.

Докладніше про [оновлення й відновлення](#update-remove-or-recover) написано англійською.

Що важливо в самому перекладі:

- персонажі говорять по-різному: у деяких місцях гри чути українські говірки;
- текст не вказує, якої статі ваш персонаж;
- у грі є лайка, і в перекладі вона теж є.

У репозиторії, в теці `docs/translation`, є словник назв, принципи перекладу й пояснення, як запропонувати правку.

## Before installing

Use a short ASCII-only Steam library path. Spaces are fine. If the installer rejects the location, move the game through Steam. The font cannot be indexed reliably from a Cyrillic path. Use the original game resources, no mod loader and empty launch options. The installer checks the original UI resource and three game binaries. It warns about `winhttp.dll` or `version.dll` of a mod loader. Check the launch options and Steam Cloud yourself. A verified installation confirms files only.

## Quick install

1. Close the game and let Steam finish syncing. Back up your game and saves. If you need the game path, browse local files in Steam and locate the folder containing `Dread Delusion.exe`.
2. Download the archive for Windows or Steam Deck from the [release page](https://github.com/matochu/dread-delusion-ua/releases/latest) and check its SHA-256 against `SHA256SUMS.txt` there. Extract the whole archive into a new folder outside the game. The installer contains the DLL, translation and font. The game folder must be writable. Run one installer at a time as your normal user.
3. Open `DelusionUA.exe` on Windows. The program is not signed, so SmartScreen may warn about it. If the checksum matched, choose "More info" and then "Run anyway". On Steam Deck use Desktop Mode and run `DelusionUA` from Dolphin. Allow execution in file properties if necessary. Check the detected folder or click «Змінити теку…» to select the folder containing `Dread Delusion.exe`. Click «Встановити» to install and wait for file verification.
4. Start the game through Steam. It is in Ukrainian from the first start. To return to your original language, turn off «Українська» in the lower right of the game's Options. The choice persists after a restart.

The graphical dialogs are in Ukrainian. Windows uses native controls. Linux uses KDialog or Zenity when available in a graphical session. For text prompts, run `./DelusionUA --cli` in a terminal or `DelusionUA.exe --cli` on Windows. In text mode, `m` changes the folder, `y` confirms installation, update or recovery, `remove` confirms removal and an empty Enter cancels.

The installer backs up Unity's plugin registration file and registers the bundled plugin. It does not need a mod loader, a separate font install, changes to Steam launch options or a development environment. Remove the mod before updating the game.

The installer adds one line to `globalgamemanagers` and removes only that line. Changes that another mod made to other settings in this file stay. If the other mod replaces the whole file later, open the installer again and choose «Повернути». The installer refuses a file whose plugin list or layout was changed. With [Extended LOD](https://www.nexusmods.com/dreaddelusion/mods/15) the start and the menus were checked on Steam Deck. No other mod was tested.

## Update, remove or recover

Close the game first. Keep the original extracted package. Reopen the installer and check the folder and proposed action. Choose «Оновити» to update, «Відновити» for an interrupted operation, «Видалити» followed by «Так, видалити» to remove, «Повернути» to repair the localization after Steam or another mod replaced the settings file, or «Прибрати залишки» to delete its remaining files. On an error choose «Зберегти звіт» to save a report next to the installer, or in the home folder. Check it before sharing. The installer checks the result automatically. For explicit commands use the syntax in [the command guide](#if-an-assistant-is-helping-you).

- For an update, run `status` from the new package. Compare the receipt and incoming package IDs. Matching IDs mean the plugin, translation and font are identical. If status succeeded and the IDs differ, run `update` and check both IDs now match. Your language choice should persist after restarting the game.
- To uninstall, run `remove`, then `status`. Any version of the installer can remove an intact installation. Expect `Installed: false`. The settings file keeps the changes of other mods. Removal also deletes this mod's language choice.
- If interrupted, use `status`. After recovery from interrupted cleanup, confirm removal again only if you intend to delete the restored leftover files. When a pending operation is reported, run `recover` with the same package and check again. It normally rolls back the operation. If the game changed during removal, recovery completes verified removal instead. If an upgrade was interrupted and Steam changed the game, keep the game closed, preserve the journal and backup and request help. Never delete a pending journal manually. Temporary files reported without a pending operation are left alone. Retry only from a verified state.
- If `status` says that another program replaced `globalgamemanagers` and the build is supported, run `install` to repair the localization. It keeps the language choice. Run `remove` to delete the remaining files instead.
- If Steam changed the build, keep the game closed. Run `remove`: it deletes the verified files of the mod and leaves the settings file that Steam installed. Status can still report an unsupported build after removal. If files of the mod are modified, keep the backup and ask for help. Never force a restore.
- If the selector shows an error, exit without saving, verify the installation and report the game build and error.

## Contributing

[Development and release guide](https://github.com/matochu/dread-delusion-ua/blob/main/DEVELOPMENT.md)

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
| `install` | Absent and installation requested | Installed, Ukrainian initially on |
| `update` | Installed and update requested, using the new package | Installed, existing choice retained |
| `remove` | Installed and removal requested | Absent, original registration restored, local language choice removed |
| `recover` | Only for a known interrupted operation, with player approval | Check status for rollback or completed removal after a game update |

If already in the requested state, leave it alone. On a version mismatch, modified files, missing backup, pending operation or other error, stop and show the exact message. Keep the backup and pending files. Never force a replacement or restore files from another build.

Report the platform, action, before and after status, and any errors. Report launch, Ukrainian rendering and persistence separately, only when observed. Leave loading saves to the player.
