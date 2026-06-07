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

Write-Host "Building drisa_world.exe..."

$libs = "raylib.lib winmm.lib gdi32.lib opengl32.lib user32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib advapi32.lib ws2_32.lib winhttp.lib Mmdevapi.lib Avrt.lib kernel32.lib"

& cl.exe /nologo /EHsc /O2 /W3 /std:c++14 /DUNICODE /D_UNICODE /Fe:drisa_world.exe drisa_world.cpp /link $libs /SUBSYSTEM:WINDOWS /NODEFAULTLIB:libcmt.lib /DEFAULTLIB:ucrt.lib

if ($LASTEXITCODE -eq 0) {
    Copy-Item "$raylibDir\lib\raylib.dll" $srcDir -Force
    Write-Host "BUILD SUCCESSFUL!"
} else {
    Write-Host "BUILD FAILED - trying with full lib list..."
    # Try again with more explicit lib paths
    & cl.exe /nologo /EHsc /O2 /W3 /std:c++14 /DUNICODE /D_UNICODE /Fe:drisa_world.exe drisa_world.cpp /link "$raylibDir\lib\raylib.lib" winmm.lib gdi32.lib opengl32.lib user32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib advapi32.lib ws2_32.lib winhttp.lib Mmdevapi.lib Avrt.lib kernel32.lib /SUBSYSTEM:WINDOWS
}
