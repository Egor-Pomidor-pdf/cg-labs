# 🌋 Vulkan Starter App

## Getting started

You need C++ compiler, Vulkan SDK and CMake installed before you can build this project.

This project uses C++20 standard and thus requires either of those compilers:
- GCC 10.X
- Clang 10
- Microsoft Visual Studio 2019

This is officially tested on *Windows* and *GNU/Linux platforms*, no *macOS* support yet.
If you have a working macOS solution of this code, consider submitting a PR so others
can build this example code without a hassle!

<ins>**1. Downloading the repository**</ins>

Start by cloning the repository with `git clone --depth 1 https://github.com/vladeemerr/vulkan-starter-app`

This repository does not contain any submodules, it utilizes CMake's `FetchContent` feature instead.

<ins>**2. Configuring the project**</ins>

Run either one of the CMake lines to download dependencies and configure the project:

```bash
cmake --preset debug       # for GNU/Linux (GCC/Clang)
cmake --preset msvc-debug  # for Windows (Visual Studio 2019)
cmake --preset mingw-debug # for Windows (MinGW)
```

If you wish to build in `release` mode, change `debug` to `release`.

If changes are made (added/removed files), or if you want to regenerate project files, rerun the command above.

<ins>**3. Building**</ins>

To build the project, use the line below. You are most likely using `debug` preset, so
the directory that will eventually contain your build files is named `build-debug`.

Likewise for `release` that directory will be named `build-release`

Run one those commands, depending on which preset you chose:

```bash
cmake --build build-debug --parallel # for debug
cmake --build build-release --parallel # for release
```

### Running

`build-*` directory will contain the executable in one of the subdirectories after successful build.

For `msvc-{debug|release}` builds output subdirectory is set to `Debug` or `Release` respectively.
For other configurations output subdirectory is set to `vulkan-starter-app`.

**Make sure your working directory is set to the project root!**
Project root is where this README file resides. Otherwise, the
code responsible for loading shaders or other resources from files will fail,
because relative paths are used.

### Compiling shaders

`CMakeLists.txt` has a build recipe for compiling shader files
along with an application. Look for a comment in this file to see
how to compile your shaders.

---

# Лабораторная работа №1 — Основы 3D-графики

**Вариант 11: правильный икосаэдр.**

Выполнена базовая часть задания (на оценку 3): построение 3D-объекта,
проекция на 2D-плоскость, работа с матрицами перспективной и ортографической
проекции и аффинными преобразованиями в реальном времени.

## Что сделано

* Правильный икосаэдр: 12 вершин, 30 рёбер, 20 треугольных граней.
  Координаты вершин — это вершины трёх взаимно перпендикулярных «золотых»
  прямоугольников со сторонами `2 × 2φ`, где `φ = (1 + √5) / 2`.
  Все рёбра получаются равными `2`, после нормировки фигура вписана в единичную
  сферу.
* Каждой грани в вершинном буфере соответствуют свои три вершины (20 × 3 = 60),
  чтобы задать грани собственный цвет. Цвет назначается процедурно — по
  направлению на центр грани в локальной системе координат фигуры.
* Отрисовка в реальном времени с тестом глубины (`VK_COMPARE_OP_LESS`).
* Матрица `MVP = P · V · M` пересчитывается каждый кадр на CPU и передаётся в
  вершинный шейдер через push-константы (64 байта из гарантированных 128).
* Интерфейс на ImGUI позволяет на лету:
  * переключать проекцию — перспективная / ортографическая;
  * менять угол обзора (или размер области видимости) и расстояние до камеры;
  * задавать аффинные преобразования фигуры — перенос, поворот вокруг трёх
    осей и растяжение;
  * включать и выключать автоматическое вращение и менять его скорость.

## Структура кода

| Файл | Назначение |
| --- | --- |
| `source/linalg.hpp` | Вектора и матрицы 4×4: аффинные преобразования, `lookAt`, перспективная и ортографическая проекции |
| `source/graphics.hpp/.cpp` | Обёртки над повторяющимся кодом Vulkan: буферы (VMA) и загрузка шейдерных модулей |
| `source/application.cpp` | Геометрия икосаэдра, графический конвейер, интерфейс и запись команд отрисовки |
| `shaders/object.vert`, `shaders/object.frag` | Вершинный и фрагментный шейдеры |

Файлы `source/main.cpp` и `source/graphics_internal.*` оставлены без изменений
относительно стартового кода.

## Замечания по реализации

* Матрицы проекции написаны сразу под систему координат Vulkan: глубина
  отображается в диапазон `[0, 1]`, ось Y направлена вниз (поэтому вторая
  строка матрицы проекции домножена на −1).
* Отсечение задних граней выключено (`VK_CULL_MODE_NONE`): фигуру можно
  растянуть отрицательным масштабом, что меняет направление обхода
  треугольников, а видимость выпуклого тела корректно решает буфер глубины.
* Вершинный буфер создаётся в памяти, видимой и CPU, и GPU. Для такого объёма
  геометрии этого достаточно; для больших моделей потребовался бы
  промежуточный (staging) буфер и копирование в память устройства.
* Подписи в интерфейсе на латинице: шрифт ImGUI по умолчанию не содержит
  глифов кириллицы.

## Сборка и запуск

```bash
cmake --preset debug
cmake --build build-debug --parallel
./build-debug/vulkan-starter-app
```

Рабочий каталог при запуске должен быть корнем проекта — шейдеры загружаются
по относительному пути `shaders/*.spv`. Шейдеры компилируются автоматически
через `glslc` на этапе сборки.

---

# Лабораторная работа №3 — Текстурирование

**Вариант 11: правильный икосаэдр. Базовая часть, на оценку 3.**

Ветка `lab3-base` начинается от тега `lab2-grade3`, результат отмечен тегом
`lab3-grade3`. Камера, преобразования и освещение Блинн-Фонга сохранены из
базовой второй лабораторной.

* Вместо сплошного альбедо используется одна текстура `textures/tiles.png`.
  PNG загружается с диска библиотекой `stb_image`, включённой в репозиторий.
  Изображение создано для этой работы: бирюзовые и золотистые плитки.
* Каждая вершина содержит позицию, нормаль и UV. Каждой треугольной грани
  соответствует треугольник `(0, 1)`, `(1, 1)`, `(0.5, 0)` на текстуре.
  Рисунок повторяется на гранях; это отдельная развёртка каждой грани,
  а не бесшовное покрытие всего тела.
* Текстура размещена в оптимальном изображении `R8G8B8A8_SRGB` с памятью
  `DEVICE_LOCAL`. Загрузка идёт через staging-буфер, переходы layout и
  `vkCmdCopyBufferToImage`. Сэмплер использует линейную фильтрацию.
* Вершинный буфер также находится в `DEVICE_LOCAL` и загружается через
  staging-буфер и `vkCmdCopyBuffer`. Индексного буфера, как и в исходной
  базовой версии, нет: рисуются 60 вершин с отдельными нормалями и UV граней.
  На GPU с общей памятью `DEVICE_LOCAL` не означает отдельную физическую VRAM.
* Один набор дескрипторов содержит динамический uniform-буфер (binding 0)
  и пару изображение-сэмплер (binding 1). Шаг массива свойств моделей
  учитывает `minUniformBufferOffsetAlignment`; диапазон дескриптора равен
  размеру одной структуры. Сдвиг передаётся в `vkCmdBindDescriptorSets`.
* Флажок `second icosahedron` показывает уменьшенную копию справа, использующую
  второй элемент того же uniform-буфера и тот же набор дескрипторов. При
  необходимости отдалите камеру, чтобы обе фигуры полностью вошли в кадр.
* Push-констант, переключения текстур, анимированного сэмплирования,
  specular- и emissive-карт в этой версии нет.

Сборка и запуск остаются прежними. Рабочая директория — корень репозитория:
оттуда читаются `shaders/*.spv` и `textures/tiles.png`.

```bash
cmake --preset debug
cmake --build build-debug --parallel
./build-debug/vulkan-starter-app
```

---

# Лабораторная работа №3 — Полная версия, на оценку 5

Ветка `lab3-full` начинается от `lab3-grade3`, результат отмечен тегом
`lab3-grade5`. Описание базовой версии выше относится к тегу `lab3-grade3`.

## Дополнительные задания

1. Для каждого из двух икосаэдров можно выбрать материал в выпадающем списке:
   `Tiles`, `Lava` или `Matte fabric`. Материал содержит альбедо, маску блика
   и карту свечения. Каждый материал имеет собственный набор дескрипторов,
   а динамический uniform-буфер остаётся общим для всех объектов.
2. Флажок `animated sampling` задаётся отдельно для каждого объекта.
   Шейдер искажает UV волной, смешивает две выборки альбедо с разными
   координатами и модулирует цвет во времени. `effect speed` управляет скоростью,
   `effect strength` — силой эффекта. При нулевой силе результат совпадает
   с обычным сэмплированием; при нулевой скорости время эффекта остановлено.
   Флаг, время, сила эффекта и интенсивность свечения передаются через
   16-байтовый блок push-констант перед каждой отрисовкой, отдельно от UBO.
3. Specular-карта умножает зеркальную составляющую Блинн-Фонга, а emissive-карта
   добавляется после расчёта освещения. Альбедо и свечение загружаются как
   sRGB, маска блика — как линейный `UNORM`. Если дополнительной карты нет,
   на её binding привязывается общая текстура `black.png` размером 1×1:
   чёрный цвет обнуляет блик или свечение без специальных ветвлений в шейдере.

| Материал | Альбедо | Specular | Emissive |
| --- | --- | --- | --- |
| Tiles | Бирюзовые и золотистые плитки | Только золотистые плитки | Чёрный пиксель |
| Lava | Тёмная порода с трещинами | Маска породы | Огненные трещины из шума Перлина |
| Matte fabric | Тканый узор | Чёрный пиксель | Чёрный пиксель |

Все изображения входят в репозиторий и читаются с диска при запуске.
Дополнительные карты созданы скриптом `tools/generate_textures.py`:
он использует только стандартную библиотеку Python 3 и воспроизводит PNG
командой `python3 tools/generate_textures.py`. При обычной сборке Python не нужен.

## Проверка эффектов

* При запуске видны два объекта: плитка с анимацией и лава без анимации.
  Выпадающие списки меняют их материалы независимо.
* Отключите `spin`, чтобы отличить движение текстуры от вращения геометрии.
  Переключите `animated sampling`, измените скорость и силу эффекта.
* Выберите `Tiles`, выключите анимацию и поверните объект к источнику:
  золотистые плитки дают блик, бирюзовые плитки и швы — нет.
* Включите `lights off (emission only)`: видны только светящиеся участки `Lava`.
  Параметр `emission` регулирует их яркость; при нуле они тоже гаснут.
* `Matte fabric` не имеет бликов и свечения. Два объекта могут использовать
  один материал: набор дескрипторов общий, сдвиги в UBO разные.

Команды сборки и запуска те же, что в базовой версии. Отчёт в эту ветку
пока не добавлен.
