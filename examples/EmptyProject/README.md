# EmptyProject

Минимальный проект для INDIVolp Runtime с небольшим примером CSS-подобного оформления.

Структура проекта:

- `project.json` — имя проекта и стартовая сцена.
- `settings.json` — размер окна и настройки управления.
- `scenes/` — файлы сцен.
- `styles/theme.ivstyle` — пример CSS-подобного оформления.
- `assets/` — ресурсы проекта.
- `scripts/` — скрипты Indivo.

В `styles/theme.ivstyle` показаны CSS-переменные `:root`, селекторы класса и ID, цветовые функции, фон, рамка и тень. Сцена подключает таблицу через массив `styles`.

Запуск из командной строки:

```powershell
.\indivolp-runtime.exe .\examples\EmptyProject
```
