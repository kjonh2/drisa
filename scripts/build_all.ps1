$vsPath = "C:\Program Files\Microsoft Visual Studio\18\Community"
$vcvarsall = Join-Path $vsPath "VC\Auxiliary\Build\vcvarsall.bat"
$srcDir = "C:\Users\kjonh\workspace\drisa\cpp_src"
$raylibDir = "$srcDir\deps\raylib-5.0_win64_msvc16"

cmd.exe /c "call `"$vcvarsall`" x64 && set" | ForEach-Object {
    if ($_ -match "^(.*?)=(.*)$") {
        [Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
    }
}

Set-Location $srcDir

$env:INCLUDE = "$raylibDir\include;$env:INCLUDE"
$env:LIB = "$raylibDir\lib;$env:LIB"

Write-Host "Building drisa.exe..."
& cl.exe /nologo /EHsc /O2 /W3 /DUNICODE /D_UNICODE /Fe:drisa.exe main.cpp /link user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib winmm.lib advapi32.lib Mmdevapi.lib Avrt.lib winhttp.lib ws2_32.lib /SUBSYSTEM:WINDOWS

if ($LASTEXITCODE -ne 0) { Write-Host "drisa.exe FAILED"; exit 1 }

Write-Host "Building drisa_world.exe..."
& cl.exe /nologo /EHsc /O2 /W3 /DUNICODE /D_UNICODE /Fe:drisa_world.exe drisa_world.cpp /link raylib.lib winmm.lib gdi32.lib opengl32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib user32.lib ws2_32.lib winhttp.lib Mmdevapi.lib Avrt.lib /SUBSYSTEM:WINDOWS

if ($LASTEXITCODE -ne 0) { Write-Host "drisa_world.exe FAILED"; exit 1 }

Copy-Item "$raylibDir\lib\raylib.dll" $srcDir -Force
Write-Host "BUILD SUCCESSFUL!"
