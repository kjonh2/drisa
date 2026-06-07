$vsPath = "C:\Program Files\Microsoft Visual Studio\18\Community"
$vcvarsall = Join-Path $vsPath "VC\Auxiliary\Build\vcvarsall.bat"

Write-Host "Setting up VS environment..."
cmd.exe /c "call `"$vcvarsall`" x64 && set" | ForEach-Object {
    if ($_ -match "^(.*?)=(.*)$") {
        [Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
    }
}

$srcDir = "C:\Users\kjonh\workspace\drisa\cpp_src"
Set-Location $srcDir

Write-Host ""
Write-Host "========================================"
Write-Host "Building Drisa v4 (Whisper + Hermes API)"
Write-Host "========================================"
Write-Host ""

$compileArgs = @(
    "/nologo",
    "/EHsc",
    "/O2",
    "/W3",
    "/DUNICODE",
    "/D_UNICODE",
    "/Fe:drisa.exe",
    "main.cpp",
    "/link",
    "user32.lib",
    "gdi32.lib",
    "shell32.lib",
    "ole32.lib",
    "oleaut32.lib",
    "uuid.lib",
    "winmm.lib",
    "advapi32.lib",
    "Mmdevapi.lib",
    "Avrt.lib",
    "winhttp.lib",
    "ws2_32.lib",
    "/SUBSYSTEM:WINDOWS"
)

& cl.exe @compileArgs

if ($LASTEXITCODE -eq 0) {
    Write-Host ""
    Write-Host "========================================"
    Write-Host "BUILD SUCCESSFUL!"
    Write-Host "========================================"
    Write-Host "Executable: $srcDir\drisa.exe"
} else {
    Write-Host ""
    Write-Host "========================================"
    Write-Host "BUILD FAILED!"
    Write-Host "========================================"
}
