# Godot Engine

This fork applies security‑focused patches to reduce error‑log leakage and enforce symbol stripping in release builds.

## Engine changes

- **Release error logging disabled**: Non‑debug builds no longer emit `_err_print_error` output. Debug/editor builds behave as upstream.
- **Function/file redaction**: When error logging is enabled in debug/dev builds, function/file/line are printed as normal. In release builds they are blanked, preventing name leakage.
- **Release print_error blocked**: `print_error()` is a no‑op in non‑debug builds.
- **Default error print flag**: `CoreGlobals::print_error_enabled` defaults to `false` in non‑debug builds.

## Build pipeline: symbol stripping

A new SCons option controls symbol stripping:

- `strip_symbols` (bool): Strip symbols in non‑debug builds.
- Default: **enabled** for release (`template_release`), **disabled** for debug/editor.

### Example builds

- Release with stripping (default):
  - `scons target=template_release`
- Release without stripping:
  - `scons target=template_release strip_symbols=no`
- Debug/editor builds (no stripping by default):
  - `scons target=template_debug`
  - `scons target=editor`

## Files modified

- `core/core_globals.h` — default error print flag by build type.
- `core/error/error_macros.h` — redacts `FUNCTION_STR` in release builds.
- `core/error/error_macros.cpp` — redacts function/file/line in release builds.
- `core/io/logger.cpp` — suppresses error logging in release builds.
- `core/string/print_string.cpp` — disables `print_error()` in release builds.
- `SConstruct` — adds `strip_symbols` option and gates linker stripping.
