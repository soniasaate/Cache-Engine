$ErrorActionPreference = 'Stop'
cmake -G 'MinGW Makefiles' -S $PSScriptRoot -B (Join-Path $PSScriptRoot 'build-mingw')
cmake --build (Join-Path $PSScriptRoot 'build-mingw')
ctest --test-dir (Join-Path $PSScriptRoot 'build-mingw') --output-on-failure
