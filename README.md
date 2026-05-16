# neural-knowledge

A research-grade C++20 simulator for a novel, unsupervised, spatial neural
architecture. Neurons live in a fixed 2D grid (arena), connect to nearby
neighbors, strengthen or weaken those connections through Hebbian-like
dynamics, move around to find better neighborhoods, die when isolated, and
spawn from saturated parents. Any byte stream — text, image, raw data — is
fed into a sensory band and drives the activation cascade.

The hypothesis: **knowledge is a lossy graph isomorphism of external
information**. Co-activation patterns from the input should induce
co-activation patterns in the neuron graph; communities and superstructures
that emerge are the network's "concepts".

A GLFW + OpenGL 3.3 + Dear ImGui viewer renders the population live so you
can watch communities form.

## Prerequisites (Windows 11)

- Visual Studio 2022 Build Tools (MSVC v143) — full IDE optional
- CMake ≥ 3.25 (bundled with VS 2022; otherwise [download](https://cmake.org/download/))
- Ninja (bundled with VS 2022)
- Git
- [vcpkg](https://github.com/microsoft/vcpkg)

## Quick start

```powershell
# One-time: bootstrap vcpkg
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
[Environment]::SetEnvironmentVariable("VCPKG_ROOT", "C:\vcpkg", "User")
$env:VCPKG_ROOT = "C:\vcpkg"

# Per-clone
git clone <repo-url> neural-knowledge
cd neural-knowledge

# Configure + build (Release)
cmake --preset msvc-x64-release
cmake --build --preset msvc-x64-release

# Run
.\build\msvc-x64-release\src\app\neural_knowledge.exe
```

The first configure will fetch and build all dependencies via vcpkg (≈ 8–15
minutes on a clean machine). Subsequent configures are seconds thanks to the
vcpkg binary cache.

## Controls

| Input | Action |
|---|---|
| Middle / right mouse drag | Pan |
| Mouse wheel | Zoom (anchors on cursor) |
| Space | Reset camera to fit |
| `P` | Pause / resume |
| `.` | Single-step (while paused) |
| Esc | Exit |

The right-hand panel exposes: live stats, play/pause/step buttons, a tick-rate
slider (1–10,000 ticks/sec, log scale), `Load input bytes…` (any file),
`Reset sim`, render toggles, and history plots.

## Configuration

Live tuning happens through
[`config/sim_config.json`](config/sim_config.json) — the app auto-loads it
on startup. Five preset profiles live in
[`config/profiles/`](config/profiles/) covering balanced, dense, frugal,
chaotic, and stable dynamics; switch with `--profile <name>` instead of
hand-editing:

```powershell
.\build\msvc-x64-release\src\app\neural_knowledge.exe --profile dense
.\build\msvc-x64-release\src\app\neural_knowledge.exe --profile frugal
.\build\msvc-x64-release\src\app\neural_knowledge.exe --config C:\my-experiments\fast.json
```

Any field in a JSON can be omitted; missing fields fall back to the
defaults in
[`include/neural_knowledge/sim_config.hpp`](include/neural_knowledge/sim_config.hpp).
Every field — its meaning, sensible ranges, and what happens at extremes
— is documented in [`config/README.md`](config/README.md).

### Input and output

Bytes flow into a **sensory band** at the top-left of the grid (slots
`[0, sensory_band_size)`). Bytes flow out of an **output band** at the
bottom-right: each output neuron maps to one fixed printable character,
and when its activation crosses `output_fire_threshold` it emits that
character into a scrolling text buffer (eight lines, oldest scrolls off).
The text appears live in the "Output stream" panel.

## Project layout

```
neural-knowledge/
├── include/neural_knowledge/     shared public types (config, snapshot, command)
├── src/core/                     simulation engine, no graphics deps
├── src/io/                       byte/file loading
├── src/viz/                      GLFW + OpenGL + ImGui rendering and UI
├── src/app/                      executable entry point
├── tests/                        Catch2 unit + property tests
├── data/samples/                 bundled byte streams (auto-loaded)
├── cmake/                        warnings + project options
├── CMakeLists.txt                build root
├── CMakePresets.json             MSVC / clang-cl presets
└── vcpkg.json                    dependencies
```

## Building Debug + running tests

```powershell
cmake --preset msvc-x64-debug
cmake --build --preset msvc-x64-debug
ctest --preset msvc-x64-debug
```

`ctest` runs all Catch2 tests (handle, arena, rng, input bus, propagation,
plasticity, determinism, knowledge formation). The "knowledge-formation"
property test is tagged `.slow` and runs 4,000 ticks against a structured
input pattern; expect it to take a few seconds.

## clang-cl

```powershell
cmake --preset clang-cl-x64-release
cmake --build --preset clang-cl-x64-release
```

## Troubleshooting

- **`Could not find <package>`** — Ensure `$env:VCPKG_ROOT` is set. Re-run
  `cmake --preset msvc-x64-release`; the preset wires in the vcpkg toolchain.
- **`fatal error LNK1104: cannot open file '*-d.lib'`** — Debug/Release vcpkg
  triplet mismatch. Use `x64-windows` consistently.
- **`C1189: STL requires C++17 or newer`** — A target is being built with
  the wrong language standard. Confirm `CMAKE_CXX_STANDARD = 20` is being
  applied; check that MSVC v143 (or newer) is the selected toolset.
- **GL debug context unavailable** — Some Intel iGPUs lack 3.3 debug
  contexts. Remove the `GLFW_OPENGL_DEBUG_CONTEXT` hint in `src/viz/app.cpp`
  if startup fails on your hardware.
- **`Failed to open NFD`** — `nativefiledialog-extended` couldn't initialize.
  The app still runs; the `Load input bytes…` button just won't open a dialog.

## Hypothesis & theory

See [the project plan](../.claude/plans/you-re-an-agent-that-floofy-map.md)
(if you have it locally) or the docstring at the top of
[`src/core/simulator.hpp`](src/core/simulator.hpp) for a one-paragraph
summary. The short version: external information has graph-theoretic
structure, the Hebbian + structural-plasticity dynamics in this simulator
are a candidate substrate for embedding a *lossy isomorphism* of that
structure in the neuron tissue. The
[`test_knowledge_formation`](tests/test_knowledge_formation.cpp) test is the
falsifier — feed a structured byte pattern, assert a non-trivial connected
component forms.

## License

TBD.
