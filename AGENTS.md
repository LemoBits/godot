# AGENTS.md

This file guides automated agents working in this repo.

## Scope

- Applies to the entire repository.
- No additional AGENTS.md files were found.

## Build commands (SCons)

> Replace `platform` and `arch` to match your host/target.

- Editor build (typical local dev):
  - `scons platform=linuxbsd target=editor`
- Debug template (useful for tests):
  - `scons platform=linuxbsd target=template_debug tests=yes`
- Release template:
  - `scons platform=linuxbsd target=template_release`
- Release with stripped symbols (default on this fork):
  - `scons platform=linuxbsd target=template_release strip_symbols=yes`
- Release without stripping:
  - `scons platform=linuxbsd target=template_release strip_symbols=no`
- Enable debug symbols:
  - `scons platform=linuxbsd target=editor debug_symbols=yes`

## Test commands

Godot’s unit tests are built into the engine when `tests=yes` is enabled.

- Build tests:
  - `scons platform=linuxbsd target=template_debug tests=yes`
- Run all tests:
  - `./bin/godot.linuxbsd.template_debug.x86_64 --test`
- Run a single test case (doctest filter):
  - `./bin/godot.linuxbsd.template_debug.x86_64 --test --test-case="<TestName>"`
- Run a suite by substring (doctest filter):
  - `./bin/godot.linuxbsd.template_debug.x86_64 --test --test-suite="<SuiteName>"`

Notes:
- `tests/test_main.cpp` uses doctest; all doctest CLI flags are supported.
- The binary name varies by platform/arch. Use the matching `bin/godot.*`.

## Lint/format commands

There is no repo-wide lint runner. Formatting uses clang-format.

- Format a file:
  - `clang-format -i path/to/file.cpp`
- Repo style is governed by `.clang-format` at repo root.

## Code style guidelines

### General

- Indentation: tabs (equivalent to 4 spaces).
- Braces: K&R style (opening brace on the same line).
- Line length: keep reasonable; wrap long parameter lists when needed.
- Avoid one-letter names except for common loop indices.

### C++ headers and includes

- Prefer engine types over STL types (`String`, `Vector`, `HashMap`).
- Use `Ref<T>` and `ObjectID` for Godot object lifetimes.
- Include order (typical):
  1) Local header for the implementation file
  2) Other engine headers
  3) Module/platform headers
- Avoid unused includes; keep include lists minimal.

### Naming

- Classes/structs/enums: `PascalCase`.
- Methods/functions: `snake_case`.
- Local variables: `snake_case`.
- Constants/macros: `UPPER_SNAKE_CASE`.
- Files: `snake_case.cpp` / `snake_case.h`.

### Error handling

- Use Godot’s error macros (`ERR_FAIL_*`, `ERR_PRINT_*`).
- For recoverable errors, prefer `ERR_FAIL_COND` variants.
- For invalid parameters, prefer `ERR_FAIL_COND_MSG` with context.
- Avoid throwing exceptions in engine code.

### Memory and ownership

- Use `memnew` / `memdelete` for engine-managed objects.
- Use `Ref<T>` for reference-counted resources.
- Avoid raw `new`/`delete` unless required by third-party code.

### Logging

- Use `print_line`, `print_error`, `_err_print_error` as appropriate.
- In this fork, release builds suppress error logging and redact function names.

### Tests

- Add tests under `tests/` in the appropriate subsystem folder.
- Use doctest patterns already present in `tests/`.
- Keep tests deterministic and avoid global side effects.

## Repository-specific patch controls

- `strip_symbols` (SCons option): controls linker symbol stripping.
  - Default: enabled for release builds, disabled for debug/editor.
  - Override with `strip_symbols=yes|no`.

## Cursor/Copilot rules

- No `.cursor/rules/`, `.cursorrules`, or `.github/copilot-instructions.md` files were found.

## Suggested workflow for agents

1. Identify scope and relevant files; read before editing.
2. Keep patches small and focused on the request.
3. Run targeted tests when possible (`--test --test-case`).
4. Update documentation when behavior or build flags change.

## Quick reference

- Editor build: `scons platform=linuxbsd target=editor`
- Release build: `scons platform=linuxbsd target=template_release`
- Tests build: `scons platform=linuxbsd target=template_debug tests=yes`
- Run tests: `./bin/godot.linuxbsd.template_debug.x86_64 --test`
- Single test: `./bin/godot.linuxbsd.template_debug.x86_64 --test --test-case="<TestName>"`
