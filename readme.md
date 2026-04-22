

**Purpose:**
- Enables reflective DLL injection by identifying where the loader function resides in the DLL buffer.
- Used internally by the injector to create a remote thread at the correct entry point inside the injected DLL.
# windows_dll_injector

## Overview

This repository contains a Windows-only C++20 project built with CMake.

This document is intentionally neutral and covers:

- repository structure
- build prerequisites
- build and test commands
- contributor quality checks
- legal and authorized-use constraints

It does not provide process-targeting usage instructions.

## Repository Structure

Current top-level layout:

```text
.
|-- .github/
|   `-- workflows/
|       `-- ci.yml
|-- CMakeLists.txt
|-- Injector.cpp
|-- Injector.h
|-- main.cpp
|-- tests/
|   `-- InjectorAppTests.cpp
|-- spdlog/
|-- readme.md
`-- build/
```

File summary:

- `CMakeLists.txt`: build configuration, warnings policy, dependency checks, and test registration.
- `Injector.h`: public API and declarations.
- `Injector.cpp`: implementation details.
- `main.cpp`: CLI entry point.
- `tests/InjectorAppTests.cpp`: non-invasive argument parsing tests.
- `.github/workflows/ci.yml`: Windows CI build and test workflow.
- `spdlog/`: bundled logging dependency source.
- `build/`: generated artifacts.

## Prerequisites

Supported platform:

- Windows

Required tools:

- CMake 3.20+
- MSVC with C++20 support (Visual Studio or Build Tools)

Dependency policy:

- `spdlog` is vendored in the repository (`spdlog/`).
- Configure-time validation requires bundled `spdlog` major version `1` and minor `>= 17`.

## Build

Configure and build debug:

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

Build release:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Generated output is written under `build/`.

## Test

Build includes a small unit test binary for argument parsing logic.

Run tests:

```powershell
ctest --test-dir build --output-on-failure -C Debug
```

## Quality Settings

The project enables stricter compilation defaults:

- C++20 required
- high warning level (`/W4` on MSVC)
- optional warnings-as-errors via `WDI_WARNINGS_AS_ERRORS` (default `ON`)
- optional clang-tidy integration via `WDI_ENABLE_CLANG_TIDY`

Configure examples:

```powershell
cmake -S . -B build -DWDI_WARNINGS_AS_ERRORS=ON
cmake -S . -B build -DWDI_ENABLE_CLANG_TIDY=ON
```

## CI

GitHub Actions workflow at `.github/workflows/ci.yml` runs on Windows:

- configure
- build
- ctest

## Logging

Runtime logging uses `spdlog` with:

- console sink
- file sink at `logs/injector.log`

The implementation attempts to create the `logs/` directory before creating file sinks.

## Legal And Authorized Use

Only build, test, and evaluate this project in environments where you are explicitly authorized.

Minimum constraints:

- Use only on systems and assets you own or are authorized to assess.
- Comply with law, contracts, and organizational policy.
- Do not run this project against third-party systems or production assets without written approval.

## Contributor Notes

- Keep public declarations in headers and implementation in source files.
- Add tests for non-invasive logic changes when modifying parsing or utility behavior.
- Re-run configure/build/tests locally before committing:

```powershell
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build --output-on-failure -C Debug
```

## Usage Examples

Below are example command lines for using the injector (for educational and authorized testing only):

```
windows_dll_injector.exe -pid 1234 -dll C:\path\to\your.dll
```

Expected output (console and logs):
- Info about starting injection
- Target process ID and DLL path
- Success or error messages

**Note:** Only use on systems you own or are authorized to test. See Legal And Authorized Use section above.

# Function: LoadRemoteLibraryR
This function performs the core of reflective DLL injection. It allocates memory in the target process, writes the DLL image from the local buffer into that memory, locates the offset of the exported `ReflectiveLoader` function, and creates a remote thread in the target process to execute it. This allows the DLL to be loaded and executed in the target process without using standard Windows loader APIs.

**Purpose:**
- Allocates memory in the target process and writes the DLL image into it.
- Finds the entry point (`ReflectiveLoader`) inside the injected DLL.
- Starts a remote thread at the loader entry point, triggering the DLL's initialization code in the target process.

# Function: Rva2Offset
This function converts a Relative Virtual Address (RVA) from a PE (Portable Executable) file to a file offset within the DLL buffer. It parses the PE headers and section headers to determine which section contains the RVA, then calculates the corresponding offset in the file. This is essential for locating data or functions within the raw DLL data when performing reflective DLL injection.

**Purpose:**
- Translates an RVA (used in PE structures) to a file offset for direct memory access.
- Used by the injector to correctly interpret and access exported functions and data in the DLL buffer.

# Function: GetReflectiveLoaderOffset
This function locates the offset of the exported function named `ReflectiveLoader` within a DLL loaded in memory. It parses the DLL's PE headers to find the export directory, iterates through the exported function names, and returns the file offset of `ReflectiveLoader`. This offset is used to start the reflective DLL injection process in the target process.
