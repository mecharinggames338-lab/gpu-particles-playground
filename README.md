# GPU Particles Playground

Площадка графических экспериментов: реалтайм-симуляции частиц на GPU (OpenGL и Vulkan)
и веб-демо интернет-магазина гаджетов одним файлом.

![Скриншот GPU-частиц](cpp/docs/screenshot.jpg)

## Что внутри

| Компонент | Стек | Описание |
| --- | --- | --- |
| [`cpp/`](cpp/README.md) | C++20 · OpenGL 4.5 · GLFW · Dear ImGui · miniaudio | **1 000 000 частиц**: физика целиком в compute-шейдерах (SSBO), HDR Bloom с тонмаппингом ACES, аудио-реактивность, чёрные дыры с N-Body-динамикой |
| [`vulkan/`](vulkan/README.md) | C++20 · Vulkan 1.3 · VMA · GLFW · Dear ImGui · miniaudio · shaderc | Порт той же системы на Vulkan: dynamic rendering, Synchronization2, компиляция GLSL → SPIR-V на этапе сборки |
| [`index.html`](index.html) + [`server.py`](server.py) | Vanilla JS · Python | **TechStore** — демо интернет-магазина гаджетов одним HTML-файлом: каталог, поиск, категории, корзина, добавление товаров, оформление заказа, сохранение в localStorage |
| [`particles.html`](particles.html) | Three.js · WebGL2 | **Веб-демо GPU-частиц**: 50 000 частиц в браузере (упрощённая версия C++-симуляции), живое демо на GitHub Pages |

## GPU-частицы

Обе версии (OpenGL и Vulkan) считают физику полностью на GPU — CPU не участвует в расчёте на кадр:

- **Compute-шейдер**: позиция и скорость частиц в SSBO, один `dispatch` на кадр;
- **Силы**: центральная гравитация, турбулентность, демпфирование, ограничение скорости;
- **Взаимодействие мышью**: притяжение частиц и ударная волна;
- **Чёрные дыры**: до 16 гравитационных центров с процедурными аккреционными дисками
  и N-Body-динамикой орбит (Velocity Verlet);
- **Пресеты**: галактика, сфера, куб, тор, большой взрыв;
- **HDR-конвейер**: шлейфы (motion trails), bloom (bright pass + разделимое Гаусс-размытие),
  экспозиция, тонмаппинг ACES, гамма-коррекция;
- **Аудио-реактивность**: системный звук (WASAPI loopback), микрофон или аудиофайл —
  FFT-полосы (бас / середина / верх) управляют силами и визуалом;
- **Dear ImGui**: русскоязычная панель управления с графиком FPS и горячими клавишами.

### Сборка и запуск

Требования: CMake 3.20+ (OpenGL) / 3.22+ (Vulkan), компилятор с поддержкой C++20
(MSVC 2019/2022, GCC 10+, Clang 10+), интернет для подтягивания зависимостей
(FetchContent), GPU с поддержкой OpenGL 4.5 или Vulkan 1.3.

```bash
# Версия на OpenGL 4.5
cmake -S cpp -B cpp/build
cmake --build cpp/build --config Release
cd cpp/build/Release
./gpu_particles.exe

# Версия на Vulkan 1.3
cmake -S vulkan -B vulkan/build
cmake --build vulkan/build --config Release
cd vulkan/build/Release
./vulkan_particles.exe
```

Подробности — в [README OpenGL-версии](cpp/README.md) и [README Vulkan-версии](vulkan/README.md).

## TechStore

Одностраничное демо интернет-магазина: весь сайт (разметка, стили, логика) — в одном
`index.html`, без сборки и зависимостей. Состояние (товары, корзина) сохраняется
в localStorage.

```bash
python server.py
# откройте http://localhost:8765
```

## Живое демо (GitHub Pages)

- **TechStore**: <https://mecharinggames338-lab.github.io/gpu-particles-playground/>
- **GPU-частицы в браузере** (Three.js/WebGL2): <https://mecharinggames338-lab.github.io/gpu-particles-playground/particles.html>

## Структура репозитория

```
.
├── index.html              # TechStore — демо магазина одним файлом
├── particles.html          # веб-демо GPU-частиц (Three.js/WebGL2) для GitHub Pages
├── server.py               # локальный сервер TechStore (порт 8765, no-cache)
├── cpp/                    # GPU-частицы на OpenGL 4.5
│   ├── src/main.cpp        # окно, шейдеры, камера, ImGui
│   ├── src/audio.h/.cpp    # miniaudio, FFT-анализ полос
│   └── shaders/            # particle.comp, bloom, шлейфы, композитинг
├── vulkan/                 # GPU-частицы на Vulkan 1.3
│   ├── src/engine/         # Engine, Renderer, ImGuiLayer
│   ├── src/particles/      # GpuParticleSystem
│   ├── src/audio/          # аудио-модуль
│   └── shaders/            # particles/, post/ (GLSL → SPIR-V через shaderc)
└── README.md
```