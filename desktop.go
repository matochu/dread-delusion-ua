package main

import (
	"errors"
	"fmt"
	"io/fs"
	"os"
	"os/user"
	"path/filepath"
	"regexp"
	"runtime"
	"strings"
	"syscall"
	"time"
)

// A dialog has one or two actions and a way out that never changes anything.
// The default button is the first one, or the last when closing is the safe
// answer. KDialog always uses the first, so it must not be a removal either.
type dialog struct {
	title, text                 string
	label, folder               string // Windows gives the folder a label always, the others only this one.
	detail                      string // Worth folding, not worth a line where nothing folds.
	problem                     error
	primary, secondary, dismiss string
	warning, closing            bool
}

// place returns the folder with a short home folder. It belongs right below the
// title, because it tells which game the dialog is about.
func (d dialog) place() string {
	home, err := os.UserHomeDir()
	if err == nil && runtime.GOOS != "windows" && strings.HasPrefix(d.folder, home+"/") {
		return "~" + d.folder[len(home):]
	}
	return d.folder
}

// reason returns the technical reason, which most players can ignore.
func (d dialog) reason() string {
	if d.problem == nil {
		return ""
	}
	return d.problem.Error()
}

// No UI writes game files directly.
type desktop interface {
	// prompt returns 1 or 2 for an action and 0 for a closed dialog.
	prompt(dialog) (int, error)
	folder(start string) (string, error)
	// notice shows a dialog with only the dismiss button.
	notice(dialog) error
	// busy names the work until the returned function is called.
	busy(work string) func()
}

func caption() string {
	return "Dread Delusion: неофіційний український переклад " + version
}

const (
	newFolder = "Змінити теку…"
	choose    = "Вибрати теку…" // Only when no game is found.
	cancel    = "Скасувати"
	shut      = "Закрити"
	sweep     = "Прибрати залишки"
	technical = "Подробиці"
	found     = "Гру знайдено й перевірено:"
	closeGame = "Спершу закрийте гру й дочекайтеся синхронізації Steam."
	adds      = "Інсталятор додасть файли локалізації та змінить один файл гри. Копію цього файлу він збереже, щоб локалізацію можна було видалити. Збереження гри лишаться як є."
	replaces  = "Інсталятор замінить лише файли локалізації. Вибір мови та збереження гри лишаться як є."
	removes   = "Гра працюватиме з оригінальними мовами, а вибір української скинеться. Збереження гри лишаться як є."
	keepShut  = "Не запускайте гру."
)

var notFound = dialog{title: "Покажіть, де встановлено гру",
	text: "Інсталятор не знайшов Dread Delusion сам. Виберіть теку, у якій лежить файл Dread Delusion.exe.\n\n" +
		"Щоб побачити її, у Steam клацніть гру правою кнопкою й виберіть «Керування», а потім «Переглянути локальні файли».",
	primary: choose, dismiss: cancel}

var working = map[string]string{
	"install": "Встановлюємо локалізацію",
	"update":  "Оновлюємо локалізацію",
	"remove":  "Видаляємо локалізацію",
	"recover": "Відновлюємо файли",
}

var success = map[string]dialog{
	"install": {title: "Локалізацію встановлено", text: "Запустіть гру через Steam: вона вже буде українською.\n\n" +
		"Щоб повернути попередню мову, відкрийте в грі «Налаштування» й унизу праворуч зніміть позначку «Українська»."},
	"update": {title: "Локалізацію оновлено", text: "Вибір мови збережено."},
	"remove": {title: "Локалізацію видалено", text: "Гра знову працює з оригінальними мовами."},
}

// explain turns a known problem into advice for the player.
func explain(err error) string {
	switch {
	case errors.Is(err, errNoGame):
		return "У цій теці немає гри. Виберіть теку, у якій лежить Dread Delusion.exe."
	case errors.Is(err, errAnother):
		return "Найімовірніше, це зробив інший мод або переклад. Щоб його не пошкодити, інсталятор нічого не змінив.\n\n" +
			"1. Видаліть інший мод за його інструкцією.\n2. Відкрийте у Steam властивості гри та перевірте цілісність файлів.\n3. Відкрийте цей інсталятор знову."
	case errors.Is(err, errBuild):
		return "Ця версія гри не підтримується або її файли змінено. Локалізація працює лише зі збіркою Steam 25907859.\n\n" +
			"Якщо у вас саме ця збірка, відкрийте у Steam властивості гри та перевірте цілісність файлів."
	case errors.Is(err, errLocation):
		return "Шлях до гри задовгий або містить нелатинські літери. Перемістіть гру через Steam в іншу бібліотеку з коротким шляхом латиницею."
	case errors.Is(err, errRunning):
		return "Гру запущено, тому інсталятор не може змінити файли. Закрийте її, дочекайтеся синхронізації Steam і спробуйте ще раз."
	case errors.Is(err, errJournal):
		return "Операцію почав інший інсталятор або її журнал пошкоджено. Скористайтеся тим інсталятором, яким її починали."
	case errors.Is(err, errPackage):
		return "Інсталятор пошкоджено. Завантажте архів ще раз."
	case errors.Is(err, errOther):
		return "Цей інсталятор не може оновити встановлену версію, але може її видалити."
	case errors.Is(err, errForeign), errors.Is(err, errModified):
		return "Файли локалізації змінено, або в теці лежать чужі файли з такими самими назвами. Інсталятор їх не чіпатиме. " +
			"Збережіть звіт і зверніться по допомогу."
	case errors.Is(err, fs.ErrPermission):
		return "Немає дозволу на читання або запис у теці гри."
	case errors.Is(err, syscall.ENOSPC):
		return "На диску бракує місця."
	}
	return "Сталася непередбачена помилка. Збережіть звіт і зверніться по допомогу."
}

// screen describes the state of one game folder.
func screen(action string, issue error, dir string) dialog {
	d := dialog{folder: dir, secondary: newFolder, dismiss: cancel}
	switch {
	case action == "install" && errors.Is(issue, errDetached):
		d.title, d.primary, d.secondary, d.warning = "Повернути українську?", "Повернути", sweep, true
		d.text = "Steam або інший мод замінив файл гри, потрібний для локалізації, тому вона не працює. " +
			"Інсталятор знову додасть до нього свій рядок. Зміни іншого мода, вибір мови та збереження гри лишаться як є.\n\n" + closeGame
		d.detail = "Змінений файл: " + manager
		return d
	case action == "install" || action == "update":
		d.title, d.primary, d.text = "Встановити українську локалізацію?", "Встановити", adds+"\n\n"+closeGame
		d.label, d.detail = found, "Змінений файл: "+manager
		if action == "update" {
			d.title, d.primary, d.text = "Оновити локалізацію?", "Оновити", replaces+"\n\n"+closeGame
			d.detail = ""
		}
		if name := loader(dir); name != "" {
			d.warning = true
			d.text += "\n\nУ теці гри є файл " + name + " від завантажувача модів. Разом із ним локалізацію не перевіряли."
		}
		return d
	case action == "recover":
		d.title, d.primary, d.warning = "Попередню операцію перервано", "Відновити", true
		d.text = "Минулого разу робота не закінчилася. Відновіть файли тим самим інсталятором, яким її починали.\n\n" + closeGame
		return d
	case action == "remove" && errors.Is(issue, errDetached):
		d.title, d.primary, d.warning = "Локалізація не працює", sweep, true
		d.text = "Steam замінив файл гри, потрібний для локалізації. Приберіть її залишки. " +
			"Якщо ця версія гри підтримується, потім локалізацію можна буде встановити знову.\n\n" + closeGame
		return d
	case action == "remove":
		d.primary, d.secondary, d.dismiss, d.closing = newFolder, "Видалити", shut, true
		switch {
		case errors.Is(issue, errOther):
			d.title, d.text = "Встановлено іншу версію", explain(issue)+" Після цього можна буде встановити нову."
		case issue != nil:
			d.title, d.text = "Версія гри не підходить", "Гру оновлено або змінено, тому локалізацію краще видалити."
			d.problem, d.warning = issue, true
		default:
			d.title, d.text = "Локалізацію вже встановлено", "Це та сама версія, що й у цьому інсталяторі. Якщо гра не українською, відкрийте налаштування (Options) і внизу праворуч увімкніть «Українська»."
		}
		return d
	}
	d = dialog{title: "Не вдалося перевірити гру", text: explain(issue) + "\n\nЗміни не внесено.", folder: dir, problem: issue,
		primary: newFolder, secondary: "Зберегти звіт", dismiss: shut, warning: true}
	if errors.Is(issue, errAnother) {
		d.title, d.text = "Файли гри вже змінено", explain(issue)
	}
	return d
}

func storeReport(ui desktop, dir string, cause error) error {
	path, err := writeReport(report(dir, cause))
	if err != nil {
		return ui.notice(dialog{title: "Не вдалося зберегти звіт", text: explain(err), problem: err, dismiss: shut, warning: true})
	}
	return ui.notice(dialog{title: "Звіт збережено", text: "Перегляньте його, перш ніж комусь надсилати.\n\n" + filepath.Base(path),
		label: "Тека звіту:", folder: filepath.Dir(path), dismiss: shut})
}

func pick(ui desktop, games []string) (string, error) {
	if len(games) == 1 {
		return games[0], nil
	}
	for _, path := range games {
		answer, err := ui.prompt(dialog{title: "Знайдено кілька копій гри", text: "Використати цю?", folder: path,
			primary: "Вибрати", secondary: "Інша тека", dismiss: cancel})
		if err != nil || answer == 0 {
			return "", err
		}
		if answer == 1 {
			return path, nil
		}
	}
	if len(games) == 0 {
		answer, err := ui.prompt(notFound)
		if err != nil || answer != 1 {
			return "", err
		}
	}
	return browse(ui, "")
}

// browse keeps the current folder when the player cancels the selection.
func browse(ui desktop, current string) (string, error) {
	path, err := ui.folder(libraryFolder(steamRoots()))
	if err != nil || path == "" {
		return current, err
	}
	return gameFolder(path), nil
}

func graphical(ui desktop, games []string, scan func(string) (string, error), execute func(string, string) error) error {
	dir, err := pick(ui, games)
	for err == nil && dir != "" {
		action, issue := scan(dir)
		answer, err := ui.prompt(screen(action, issue, dir))
		if err != nil || answer == 0 {
			return err
		}
		broken := errors.Is(issue, errDetached)
		installed := action == "remove" && !broken
		sweeping := action == "install" && broken && answer == 2
		switch {
		case sweeping:
			action = "remove"
		case action == "" && answer == 2:
			if err := storeReport(ui, dir, issue); err != nil {
				return err
			}
			continue
		case action == "", installed && answer == 1, !installed && answer == 2:
			if dir, err = browse(ui, dir); err != nil {
				return err
			}
			continue
		}
		if installed {
			answer, err := ui.prompt(dialog{title: "Видалити локалізацію?", text: removes + "\n\n" + closeGame,
				folder: dir, primary: "Назад", secondary: "Так, видалити", dismiss: shut, warning: true})
			if err != nil || answer == 0 {
				return err
			}
			if answer != 2 {
				continue
			}
		}
		next, finished, err := perform(ui, action, dir, scan, execute)
		if err != nil || !finished {
			return err
		}
		if action == "recover" {
			continue
		}
		done := success[action]
		done.dismiss = "Готово"
		if action == "install" && broken {
			done.title, done.text = "Українську повернуто", "Запустіть гру через Steam. Вибір мови збережено."
		}
		if action == "remove" && next == "install" && issue != nil && !sweeping {
			// The player came to repair or replace the mod, so go on to install.
			done.text, done.dismiss = "Тепер можна встановити локалізацію з цього інсталятора.", "Далі"
			if err := ui.notice(done); err != nil {
				return err
			}
			continue
		}
		return ui.notice(done)
	}
	return err
}

// perform runs an operation, checks its result and returns the next available
// operation. It reports false when the player gives up while the game is running.
func perform(ui desktop, action, dir string, scan func(string) (string, error), execute func(string, string) error) (string, bool, error) {
	for {
		done := ui.busy(working[action])
		err := execute(action, dir)
		if errors.Is(err, errRunning) {
			done()
			answer, err := ui.prompt(dialog{title: "Закрийте гру", text: explain(errRunning), primary: "Спробувати ще раз", dismiss: cancel, warning: true})
			if err != nil || answer != 1 {
				return "", false, err
			}
			continue
		}
		next, issue := scan(dir)
		done()
		d := dialog{folder: dir, primary: "Зберегти звіт", dismiss: shut, warning: true}
		switch {
		case err != nil && next == "recover":
			d.title, d.text = "Операцію не завершено", "Не видаляйте файлів із теки гри. Відкрийте інсталятор знову й виберіть «Відновити»."
			if action == "recover" {
				d.title, d.text = "Не вдалося відновити файли", "Не видаляйте файлів із теки гри та не запускайте її."
			}
		case err != nil:
			d.title, d.text = "Операцію скасовано", "Файли гри лишилися такими, як були."
		case action == "recover" && next != "recover":
			return next, true, nil
		default:
			if err = completed(action, next, issue); err == nil {
				return next, true, nil
			}
			d.title, d.text = "Перевірка знайшла проблему", "Операцію виконано, але не запускайте гру."
		}
		d.text, d.problem = d.text+"\n\n"+explain(err), err
		answer, shown := ui.prompt(d)
		if shown == nil && answer == 1 {
			shown = storeReport(ui, dir, err)
		}
		if shown != nil {
			return "", false, shown
		}
		return "", false, err
	}
}

// report describes the state for a bug report. It holds no file contents.
func report(dir string, cause error) string {
	var b strings.Builder
	fmt.Fprintf(&b, "Platform: %s/%s\nFolder: %s\nProblem: %v\n", runtime.GOOS, runtime.GOARCH, dir, cause)
	if r, err := os.OpenRoot(dir); err != nil {
		fmt.Fprintln(&b, "Cannot open the folder:", err)
	} else {
		defer r.Close()
		build := checkBuild(r)
		action, issue := inspect(&b, r, build)
		fmt.Fprintf(&b, "Build check: %v\nAvailable action: %q\nState: %v\nMod loader: %q\n", build, action, issue, loader(dir))
		for _, path := range paths {
			content, err := read(r, path)
			switch {
			case err != nil:
				fmt.Fprintf(&b, "%s: %v\n", path, err)
			case content == nil:
				fmt.Fprintf(&b, "%s: absent\n", path)
			default:
				fmt.Fprintf(&b, "%s: %d bytes, %s\n", path, len(content), digest(content))
			}
		}
	}
	return anonymous(b.String())
}

// anonymous removes the home folder and the account name from paths.
func anonymous(text string) string {
	if home, err := os.UserHomeDir(); err == nil && len(home) > 1 {
		text = strings.ReplaceAll(text, home, "~")
	}
	if u, err := user.Current(); err == nil {
		name := u.Username[strings.LastIndexByte(u.Username, '\\')+1:]
		if name != "" {
			text = regexp.MustCompile(`(?i)([\\/])`+regexp.QuoteMeta(name)+`([\\/\s])`).ReplaceAllString(text, "${1}USER${2}")
		}
	}
	return text
}

// writeReport saves next to the installer, or in the home folder when the
// installer runs from a place without write access.
var writeReport = func(text string) (string, error) {
	var dirs []string
	if exe, err := os.Executable(); err == nil {
		dirs = append(dirs, filepath.Dir(exe))
	}
	if home, err := os.UserHomeDir(); err == nil {
		dirs = append(dirs, home)
	}
	err := errors.New("no folder for the report")
	for _, dir := range dirs {
		path := filepath.Join(dir, "DelusionUA-report-"+time.Now().Format("20060102-150405")+".txt")
		f, openErr := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if err = openErr; err != nil {
			continue
		}
		_, err = f.WriteString(text)
		if err = errors.Join(err, f.Close()); err == nil {
			return path, nil
		}
	}
	return "", err
}
