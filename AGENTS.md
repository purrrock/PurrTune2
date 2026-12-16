# AGENTS.md

## Repository and Access
- Repository: https://github.com/purrrock/PurrTune2 (STM32F411CEU6 Black Pill + PCM5102A, E-Piano engine from PurrMidi).
- Source projects (read-only references): https://github.com/purrrock/purrmidi (synthesizer engines, audio scheme) and https://github.com/purrrock/purrtune (composer). Never propose changes to them from this repository.
- Always read the up-to-date files in the local workspace (or from the repository if running without a local checkout) before proposing changes.
- Do not push changes to remote; provide changes as a unified diff (`git diff` patch) or as a complete modified file.
- Follow `Plan.md`: one step per request, do not skip ahead, state which step is being done and how it was verified (host test, build, measurement on the board).

## Architecture and Constraints
- Target: Cortex-M4F, 100 MHz, 128 KB RAM, 512 KB Flash, single-precision FPU only. No `double`, no `malloc`/`new` in firmware paths.
- Account for CPU budget: the audio render must stay below about 70% of one DMA half-buffer period in the worst case.
- The composer is platform independent (plain C, no HAL) and must also build and be tested on the PC (`Host/`).
- The composer does not know about the synthesizer; notes reach the synthesizer only through `Synth/synth_adapter`.
- Copies of PurrMidi sources in `Synth/PurrMidi/` and `Audio/audio_halves.*` stay unchanged. Any deliberate change goes into `PORTING.md`.
- Audio path: the DMA interrupt only calls `AudioHalves_Request` and pends PendSV (priority 15); rendering and the sequencer run in PendSV; the composer runs in the main loop. Never call the synthesizer or heavy code from the DMA interrupt.
- Hot audio sources are compiled with `-O2 -fno-math-errno` in both Debug and Release.

## Build and Verification
- Firmware is built via CMake presets (`Debug`, `Release`); see `CMakePresets.json` and `CMakeLists.txt`.
- Host tests live in `Host/tests`; run them before proposing changes to audio or composer code.

## CubeMX
- Do not edit `PurrTune2.ioc` or regenerate code. If STM32CubeMX configuration (pins, clocks, DMA, peripherals, NVIC) needs changes, list the exact required settings; the owner will apply them and regenerate the code.
- In CubeMX-generated files, place user code strictly inside `USER CODE BEGIN` / `USER CODE END` blocks or move logic into separate modules.
