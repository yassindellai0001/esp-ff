name: build

on:
  push:
    branches: [main]
  workflow_dispatch:

env:
  BUILD_TYPE: Release
  CONFIGURATION: Release

jobs:
  build-windows:
    name: windows-x64-msvc-masm
    runs-on: windows-latest
    timeout-minutes: 30

    steps:
      - name: Checkout
        uses: actions/checkout@v4
        with:
          fetch-depth: 1

      - name: Setup MSVC x64 + MASM
        uses: ilammy/msvc-dev-cmd@v1
        with:
          arch: x64

      - name: Configure
        shell: pwsh
        run: |
          # لا تثبت الـ generator: إصدار Visual Studio على windows-latest
          # كيتبدل مع الوقت (كان VS 2022، دابا VS 2026). تثبيت -G "Visual Studio 17 2022"
          # كيخلي CMake يطيح بـ "could not find any instance of Visual Studio".
          # خلي CMake يختار VS المثبت، و -A x64 كافي للمعمارية.
          cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=$env:BUILD_TYPE
          if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

      - name: Build
        shell: pwsh
        run: |
          cmake --build build --config $env:CONFIGURATION --parallel
          if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

      - name: Verify binary
        shell: pwsh
        run: |
          $exe = "build/$env:CONFIGURATION/esp_ff.exe"
          if (-not (Test-Path $exe)) {
            Write-Error "binary not found: $exe"
            exit 1
          }
          $size = (Get-Item $exe).Length
          Write-Host "binary size: $size bytes"
          $bytes = [System.IO.File]::ReadAllBytes($exe)
          if ($bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) {
            Write-Error "not valid PE"
            exit 1
          }
          Write-Host "PE header OK"

      - name: Summary
        shell: pwsh
        if: always()
        run: |
          Write-Host "=== BUILD RESULT ==="
          Write-Host "status: ${{ job.status }}"
          Write-Host "config: $env:CONFIGURATION | x64 | MSVC + MASM"
          Write-Host "===================="
