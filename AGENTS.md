# AGENTS.md

## Repository and Access
- Repository: https://github.com/purrrock/purrtune
- Always read the up-to-date files in the local workspace (or from the repository if running without a local checkout) before proposing changes.
- Do not push changes to remote; Provide changes as a unified diff (`git diff` patch) or as a complete modified file..

## Architecture and Constraints
- Account for MCU RAM, power consumption, and sleep-mode constraints, as well as peripheral behavior.
- Prefer static/bounded memory allocation; avoid unbounded dynamic allocation in firmware paths.

## Build and Verification
- Firmware is built via CMake presets; check `CMakePresets.json`, `CMakeLists.txt`, and `scripts/` for exact targets.

## CubeMX
- If STM32CubeMX configuration (pins, clocks, DMA, peripherals) needs changes, list the exact required settings — I will apply them and regenerate the code.
- In CubeMX-generated files, place user code strictly inside `USER CODE BEGIN` / `USER CODE END` blocks or move logic into separate modules.
