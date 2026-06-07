# Drisa Voice Assistant

Drisa é um assistente de voz pessoal para Windows, construido em C++ com Raylib, Whisper.cpp e Kokoro TTS.

## Funcionalidades

- **System Tray Icon** - Icon roxo "D" no tray do Windows
- **Reconhecimento de Voz** - Whisper.cpp para transcrição (português)
- **Síntese de Voz** - Kokoro TTS para voz natural em português
- **Integração com Hermes** - Envia comandos para o Hermes WebUI
- **Números por Extenso** - Converte números para palavras (42 → "quarenta e dois")
- **Auto-boot** - Arranca automaticamente com o Windows
- **Mundo Virtual** - Mundo 3D FPS com Raylib onde pode falar com a Drisa

## Requisitos

- Windows 10/11
- Python 3.12+ (para Kokoro TTS)
- Visual Studio 2022 Build Tools (para compilar)
- Microfono

## Estrutura

```
C:\Drisa\
├── drisa.exe              # Aplicação principal (tray)
├── drisa_world.exe        # Mundo Virtual 3D
├── kokoro_tts.py          # Script TTS Kokoro
├── models/
│   ├── ggml-base.bin      # Modelo Whisper
│   ├── kokoro-v1_0.pth    # Modelo Kokoro
│   ├── whisper-cli.exe    # Whisper CLI
│   └── *.dll              # Dependências
├── src/
│   ├── cpp/
│   │   ├── main.cpp       # Código fonte tray app
│   │   ├── drisa_world.cpp # Código fonte mundo virtual
│   │   └── CMakeLists.txt # Build com CMake
│   └── python/
│       └── kokoro_tts.py
├── deps/
│   └── raylib/            # Raylib (3D graphics)
├── scripts/
│   ├── build_tray.ps1     # Compilar tray app
│   ├── build_world.ps1    # Compilar mundo virtual
│   └── build_all.ps1      # Compilar tudo
└── install/
    └── install.bat        # Instalador
```

## Compilar

```powershell
# Compilar tudo
.\scripts\build_all.ps1

# Ou individualmente
.\scripts\build_tray.ps1
.\scripts\build_world.ps1
```

## Instalar

Executar `install.bat` como Administrador.
