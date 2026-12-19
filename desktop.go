package main

import (
	"errors"
	"fmt"
	"strings"
)

// The first button performs the named operation, the second changes folders.
// Dismissing a dialog always cancels. No UI writes game files directly.
type desktop interface {
	prompt(text, primary, secondary string) (int, error)
	folder() (string, error)
	notice(text string, failed bool) error
}

func caption() string { return "Dread Delusion  ·  Українська  " + version }

type operation struct {
	button, detail, success string
}

var operations = map[string]operation{
	"install": {"Встановити", "Гру перевірено. Українську локалізацію ще не встановлено.", "Локалізацію встановлено. Запустіть гру через Steam і ввімкніть українську мову внизу праворуч у налаштуваннях."},
	"update":  {"Оновити", "Знайдено попередню версію. Вибір мови збережеться.", "Локалізацію оновлено."},
	"remove":  {"Видалити", "Знайдено файли цієї версії. Видалення також скине вибір української мови.", "Локалізацію видалено."},
	"recover": {"Відновити", "Попередню операцію перервано. Відновіть попередній стан за допомогою того самого інсталятора.", "Відновлення завершено."},
}

func graphical(ui desktop, games []string, scan func(string) (string, error), execute func(string, string) error) error {
	dir := ""
	if len(games) == 1 {
		dir = games[0]
	} else if len(games) > 1 {
		for _, path := range games {
			answer, err := ui.prompt("Знайдено кілька копій гри. Використати цю теку?\n\n"+path, "Вибрати", "Інша тека")
			if err != nil || answer == 0 {
				return err
			}
			if answer == 1 {
				dir = path
				break
			}
		}
	}
	for {
		if dir == "" {
			path, err := ui.folder()
			if err != nil || path == "" {
				return err
			}
			dir = gameFolder(path)
		}
		action, issue := scan(dir)
		op, ok := operations[action]
		if !ok {
			op = operation{button: "Вибрати теку", detail: "Не вдалося перевірити гру. Зміни не внесено."}
		}
		info := []string{op.detail, dir}
		if errors.Is(issue, errDetached) {
			info = append(info, "Steam уже відновив оригінальні налаштування гри. Можна видалити перевірені залишки локалізації.")
		} else if issue != nil {
			info = append(info, issue.Error())
		}
		other := ""
		if ok {
			info = append(info, "Закрийте гру та дочекайтеся синхронізації Steam.")
			other = "Інша тека"
		}
		answer, err := ui.prompt(strings.Join(info, "\n\n"), op.button, other)
		if err != nil || answer == 0 {
			return err
		}
		if !ok || answer != 1 {
			dir = ""
			continue
		}
		if action == "remove" {
			yes, err := ui.prompt("Видалити українську локалізацію та її налаштування?\n\n"+dir, "Так, видалити", "")
			if err != nil || yes != 1 {
				return err
			}
		}
		if err := execute(action, dir); err != nil {
			return fmt.Errorf("Операцію не завершено. Збережіть журнал і резервну копію.\n\n%w", err)
		}
		next, err := scan(dir)
		if action == "recover" && next == "remove" && errors.Is(err, errDetached) {
			if err := ui.notice("Відновлення завершено. Щоб прибрати залишки локалізації, підтвердьте видалення ще раз.", false); err != nil {
				return err
			}
			continue
		}
		if err != nil {
			return fmt.Errorf("%s\n\nПовторна перевірка виявила проблему.\n%w", op.success, err)
		}
		if err := verifyTransition(action, next); err != nil {
			return err
		}
		return ui.notice(op.success+"\n\nФайли перевірено.", false)
	}
}

func verifyTransition(action, next string) error {
	if ((action == "install" || action == "update") && next != "remove") ||
		(action == "remove" && next != "install") ||
		(action == "recover" && next != "install" && next != "remove" && next != "update") {
		return fmt.Errorf("unexpected installation state after %s", action)
	}
	return nil
}
