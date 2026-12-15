# Racing Game — 3D-гоночный симулятор в духе NFS Porsche Unleashed (1999)

Одна машина, одна трасса на выбор, один круг на время. Low-poly эстетика
late-90s, аркадная но физически честная модель машины (bicycle model, tires
slip, weight transfer, ABS, gearbox).

## Сборка

Требуется: CMake ≥ 3.16 и любой C++20-компилятор (clang / GCC / MSVC).
Raylib 5.5 подтягивается автоматически через FetchContent (нужен интернет
при первой сборке).

### macOS / Linux
```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/racing
```

### Windows
```bat
cmake -B build
cmake --build build --config Release
build\Release\racing.exe
```

## Управление

### Клавиатура
| Клавиша | Действие |
|---|---|
| W / ↑ | газ |
| S / ↓ | тормоз / задний ход |
| A, D / ←, → | руль |
| Space | ручной тормоз |
| 1 / 2 | передача вверх / вниз (ручной режим) |
| C | смена камеры (chase / cockpit / hood) |
| T | в меню: следующая трасса из `assets/tracks/` |
| Esc | выход |

Клавиатурный руль — аналоговый: угол уменьшается со скоростью
(steering speed-sensitivity), возврат в нейтрапь плавный.

### Геймпад (подключается автоматически)
| Элемент | Действие |
|---|---|
| Левый стик | руль |
| Триггеры | газ / тормоз (аналоговые) |
| A | ручной тормоз / подтверждение |
| X, Y | передача вниз / вверх |
| B | в меню: следующая трасса |
| Start | пауза / выход в меню |

## Трассы и машины — данные

- Трассы: `assets/tracks/*.track` (текстовый формат: контрольные точки
  Catmull-Rom, ширина, стартовая точка). **Чтобы добавить трассу — положите
  новый .track файл, компилировать ничего не нужно.**
- Машины: `assets/cars/*.car` (масса, распределение, torque curve, mu, ABS и т.д.).

## Рекорды

Лучший круг на трассу хранится в локальном файле:
- macOS/Linux: `~/.racing/records.txt`
- Windows: `%APPDATA%\RacingGame\records.txt`

## Тесты

Headless-тест игровой логики (состояния, storage, загрузка трасс):
```sh
cmake --build build && bash tests/run_tests.sh
```

Подробности принятых решений — в [DECISIONS.md](DECISIONS.md).