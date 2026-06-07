/*
 * Drisa Voice Assistant - C++ Win32 + WASAPI + Whisper + Hermes API + Kokoro TTS
 * 
 * Features:
 * - System tray with custom purple "D" icon
 * - Audio capture via WASAPI
 * - Speech-to-text via whisper-cli.exe
 * - Sends transcript to Hermes WebUI via HTTP API (localhost:8642)
 * - Receives response and speaks it via Kokoro TTS
 * - Numbers converted to spoken text (e.g. "42" -> "quarenta e dois")
 * - Auto-boot via registry
 * - "Entrar em Mundo Virtual" - fullscreen 3D FPS world
 *
 * Build (MSVC):
 *   cl /O2 /DUNICODE /D_UNICODE /EHsc /I. main.cpp /link user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib winmm.lib advapi32.lib Mmdevapi.lib Avrt.lib winhttp.lib ws2_32.lib /SUBSYSTEM:WINDOWS /Fe:drisa.exe
 */

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <time.h>
#include <math.h>

// HTTP
#include <winhttp.h>

// TTS
#include <sapi.h>

// Audio capture
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>

// Tray constants
#define WM_TRAYICON     (WM_USER + 1)
#define WM_AUDIO_EVENT  (WM_USER + 10)
#define ID_TRAY_ICON    1001
#define IDM_MIC         2001
#define IDM_WORLD       2002
#define IDM_AUTOSTART   2003
#define IDM_EXIT        2009

// Hermes API
#define HERMES_HOST     L"localhost"
#define HERMES_PORT     8642
#define HERMES_PATH     L"/v1/responses"

// Whisper path
#define WHISPER_EXE     L"C:\\Whisper.Cpp\\whisper-cli.exe"
#define WHISPER_MODEL   L"C:\\Whisper.Cpp\\models\\ggml-base.bin"

// Kokoro TTS script
#define KOKORO_SCRIPT   L"C:\\Users\\kjonh\\workspace\\drisa\\kokoro_tts.py"
#define PYTHON_EXE      L"C:\\Users\\kjonh\\AppData\\Local\\Programs\\Python\\Python312\\python.exe"

// Globals
static NOTIFYICONDATAW  g_nid;
static HWND             g_hwnd = NULL;
static HMENU            g_hMenu = NULL;
static bool             g_autoStart = false;
static bool             g_micActive = false;
static ISpVoice*        g_pVoice = NULL;

// Audio capture
static IAudioClient*    g_pAudioClient = NULL;
static IAudioCaptureClient* g_pCaptureClient = NULL;
static WAVEFORMATEX*    g_pWaveFormat = NULL;
static bool             g_isCapturing = false;
static HANDLE           g_hAudioThread = NULL;

// Recording buffer
static short*           g_pcmBuffer = NULL;
static int              g_pcmSize = 0;
static int              g_pcmCapacity = 0;
static bool             g_isRecording = false;
static int              g_silenceFrames = 0;
static int              g_voiceFrames = 0;
static float            g_energyThreshold = 0.005f;

// Chat log
static char g_chatLines[20][256];
static int g_chatCount = 0;

// Forward declarations
void AddChatLine(const char* text);
void SpeakText(const char* text);
HICON CreateDrisaIcon();
void CreateTrayIcon(HWND hwnd);
void RemoveTrayIcon();
void ShowTrayMenu(HWND hwnd);
void ToggleAutoStart();
bool IsAutoStartEnabled();
void ToggleMicrophone();
DWORD WINAPI AudioCaptureThread(LPVOID param);
void SaveWavFile(const char* filename, short* samples, int numSamples, int sampleRate, int channels);
void RunWhisper(const char* wavPath);
void SendToHermes(const char* text);
void ConvertNumbersToWords(const char* input, char* output, int outSize);
DWORD WINAPI WhisperThread(LPVOID param);
void LaunchVirtualWorld();
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

void AddChatLine(const char* text) {
    if (g_chatCount >= 20) {
        for (int i = 0; i < 19; i++) {
            strcpy_s(g_chatLines[i], sizeof(g_chatLines[i]), g_chatLines[i + 1]);
        }
        g_chatCount = 19;
    }
    strncpy_s(g_chatLines[g_chatCount], sizeof(g_chatLines[g_chatCount]), text, 255);
    g_chatLines[g_chatCount][255] = '\0';
    g_chatCount++;
}

// --- Number to words (Portuguese) ---

static const char* g_ones[] = {"zero","um","dois","três","quatro","cinco","seis","sete","oito","nove"};
static const char* g_teens[] = {"dez","onze","doze","treze","catorze","quinze","dezasseis","dezassete","dezoito","dezanove"};
static const char* g_tens[] = {"","","vinte","trinta","quarenta","cinquenta","sessenta","setenta","oitenta","noventa"};
static const char* g_hundreds[] = {"","cento","duzentos","trezentos","quatrocentos","quinhentos","seiscentos","setecentos","oitocentos","novecentos"};

static void NumberToWordsPT(int n, char* buf, int bufSize) {
    if (n == 0) { strncpy_s(buf, bufSize, "zero", _TRUNCATE); return; }
    if (n < 0) { strncpy_s(buf, bufSize, "menos ", _TRUNCATE); buf += 6; bufSize -= 6; n = -n; }
    if (n < 10) {
        strncpy_s(buf, bufSize, g_ones[n], _TRUNCATE);
    } else if (n < 20) {
        strncpy_s(buf, bufSize, g_teens[n - 10], _TRUNCATE);
    } else if (n < 100) {
        int t = n / 10, o = n % 10;
        if (o == 0) strncpy_s(buf, bufSize, g_tens[t], _TRUNCATE);
        else sprintf_s(buf, bufSize, "%s e %s", g_tens[t], g_ones[o]);
    } else if (n < 1000) {
        int h = n / 100, rest = n % 100;
        if (h == 1 && rest == 0) strncpy_s(buf, bufSize, "cem", _TRUNCATE);
        else if (rest == 0) strncpy_s(buf, bufSize, g_hundreds[h], _TRUNCATE);
        else { sprintf_s(buf, bufSize, "%s e %s", g_hundreds[h], ""); char restBuf[256]; NumberToWordsPT(rest, restBuf, sizeof(restBuf)); strcat_s(buf, bufSize, restBuf); }
    } else if (n < 1000000) {
        int thousands = n / 1000, rest = n % 1000;
        if (thousands == 1) strncpy_s(buf, bufSize, "mil", _TRUNCATE);
        else { char thBuf[256]; NumberToWordsPT(thousands, thBuf, sizeof(thBuf)); sprintf_s(buf, bufSize, "%s mil", thBuf); }
        if (rest > 0) { strcat_s(buf, bufSize, " e "); char restBuf[256]; NumberToWordsPT(rest, restBuf, sizeof(restBuf)); strcat_s(buf, bufSize, restBuf); }
    } else {
        sprintf_s(buf, bufSize, "%d", n);
    }
}

void ConvertNumbersToWords(const char* input, char* output, int outSize) {
    int j = 0;
    int len = (int)strlen(input);
    for (int i = 0; i < len && j < outSize - 1; ) {
        if (isdigit(input[i]) || (input[i] == '-' && i + 1 < len && isdigit(input[i + 1]))) {
            int start = i;
            if (input[i] == '-') i++;
            while (i < len && isdigit(input[i])) i++;
            char numStr[64];
            int numLen = i - start;
            if (numLen >= sizeof(numStr)) numLen = sizeof(numStr) - 1;
            strncpy_s(numStr, sizeof(numStr), input + start, numLen);
            numStr[numLen] = '\0';
            int num = atoi(numStr);
            char words[512];
            NumberToWordsPT(num, words, sizeof(words));
            int wlen = (int)strlen(words);
            if (j + wlen < outSize - 1) { memcpy(output + j, words, wlen); j += wlen; }
        } else {
            output[j++] = input[i++];
        }
    }
    output[j] = '\0';
}

// --- TTS with Kokoro ---

void SpeakText(const char* text) {
    if (!text || strlen(text) == 0) return;
    
    // Convert numbers to words for TTS
    char spoken[4096];
    ConvertNumbersToWords(text, spoken, sizeof(spoken));
    
    // Build command: python kokoro_tts.py "text"
    // Escape quotes for command line
    char escaped[8192];
    int e = 0;
    for (int i = 0; spoken[i] && e < sizeof(escaped) - 2; i++) {
        if (spoken[i] == '"') { escaped[e++] = '\\'; escaped[e++] = '"'; }
        else escaped[e++] = spoken[i];
    }
    escaped[e] = '\0';
    
    char cmd[16384];
    sprintf_s(cmd, sizeof(cmd), "\"%S\" \"%S\" \"%s\"", PYTHON_EXE, KOKORO_SCRIPT, escaped);
    
    // Run kokoro in background
    STARTUPINFOA si = {0};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {0};
    
    if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    } else {
        // Fallback to SAPI
        if (g_pVoice) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, spoken, -1, NULL, 0);
            wchar_t* wtext = (wchar_t*)malloc(wlen * sizeof(wchar_t));
            if (wtext) {
                MultiByteToWideChar(CP_UTF8, 0, spoken, -1, wtext, wlen);
                g_pVoice->Speak(wtext, SPF_ASYNC, NULL);
                free(wtext);
            }
        }
    }
}

// --- Icon ---

HICON CreateDrisaIcon() {
    HDC hdc = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdc);
    
    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 32;
    bmi.bmiHeader.biHeight = -32;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    
    void* pBits = NULL;
    HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, hbm);
    
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int idx = (y * 32 + x) * 4;
            ((BYTE*)pBits)[idx + 0] = 147; ((BYTE*)pBits)[idx + 1] = 51;
            ((BYTE*)pBits)[idx + 2] = 234; ((BYTE*)pBits)[idx + 3] = 255;
        }
    
    SetBkMode(hdcMem, TRANSPARENT);
    SetTextColor(hdcMem, RGB(255, 255, 255));
    HFONT hFont = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Arial");
    HFONT hFontOld = (HFONT)SelectObject(hdcMem, hFont);
    RECT rc = {0, 0, 32, 32};
    DrawTextW(hdcMem, L"D", -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdcMem, hFontOld);
    DeleteObject(hFont);
    
    BITMAPINFO bmiMask = {0};
    bmiMask.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmiMask.bmiHeader.biWidth = 32; bmiMask.bmiHeader.biHeight = -32;
    bmiMask.bmiHeader.biPlanes = 1; bmiMask.bmiHeader.biBitCount = 1;
    bmiMask.bmiHeader.biCompression = BI_RGB;
    void* pMaskBits = NULL;
    HBITMAP hbmMask = CreateDIBSection(hdc, &bmiMask, DIB_RGB_COLORS, &pMaskBits, NULL, 0);
    memset(pMaskBits, 0, 32 * 4);
    
    ICONINFO ii = {0};
    ii.fIcon = TRUE; ii.hbmMask = hbmMask; ii.hbmColor = hbm;
    HICON hIcon = CreateIconIndirect(&ii);
    
    SelectObject(hdcMem, hbmOld); DeleteObject(hbm); DeleteObject(hbmMask);
    DeleteDC(hdcMem); ReleaseDC(NULL, hdc);
    return hIcon;
}

// --- Tray ---

void CreateTrayIcon(HWND hwnd) {
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = hwnd; g_nid.uID = ID_TRAY_ICON;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = CreateDrisaIcon();
    if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wcscpy_s(g_nid.szTip, L"Drisa - Assistente de Voz");
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void RemoveTrayIcon() { Shell_NotifyIconW(NIM_DELETE, &g_nid); }

void ShowTrayMenu(HWND hwnd) {
    if (!g_hMenu) {
        g_hMenu = CreatePopupMenu();
        AppendMenuW(g_hMenu, MF_STRING | (g_micActive ? MF_CHECKED : 0), IDM_MIC,
                   g_micActive ? L"Microfone: ON" : L"Microfone: OFF");
        AppendMenuW(g_hMenu, MF_STRING, IDM_WORLD, L"Entrar em Mundo Virtual");
        AppendMenuW(g_hMenu, MF_SEPARATOR, 0, NULL);
        g_autoStart = IsAutoStartEnabled();
        AppendMenuW(g_hMenu, MF_STRING | (g_autoStart ? MF_CHECKED : 0), IDM_AUTOSTART, L"Arrancar com Windows");
        AppendMenuW(g_hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(g_hMenu, MF_STRING, IDM_EXIT, L"Sair");
    } else {
        ModifyMenuW(g_hMenu, IDM_MIC, MF_STRING | (g_micActive ? MF_CHECKED : 0), IDM_MIC,
                   g_micActive ? L"Microfone: ON" : L"Microfone: OFF");
        ModifyMenuW(g_hMenu, IDM_AUTOSTART, MF_STRING | (g_autoStart ? MF_CHECKED : 0), IDM_AUTOSTART, L"Arrancar com Windows");
    }
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(g_hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
}

// --- Auto-start ---

void ToggleAutoStart() {
    HKEY hKey; char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE | KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        if (IsAutoStartEnabled()) { RegDeleteValueA(hKey, "Drisa"); g_autoStart = false; }
        else { RegSetValueExA(hKey, "Drisa", 0, REG_SZ, (BYTE*)exePath, (DWORD)strlen(exePath) + 1); g_autoStart = true; }
        RegCloseKey(hKey);
    }
}

bool IsAutoStartEnabled() {
    HKEY hKey; char exePath[MAX_PATH]; DWORD size = sizeof(exePath);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        LONG result = RegQueryValueExA(hKey, "Drisa", NULL, NULL, (BYTE*)exePath, &size);
        RegCloseKey(hKey);
        return (result == ERROR_SUCCESS);
    }
    return false;
}

// --- WAV file ---

#pragma pack(push, 1)
typedef struct {
    char riff[4]; DWORD fileSize; char wave[4]; char fmt[4]; DWORD fmtSize;
    WORD audioFormat; WORD numChannels; DWORD sampleRate; DWORD byteRate;
    WORD blockAlign; WORD bitsPerSample; char data[4]; DWORD dataSize;
} WavHeader;
#pragma pack(pop)

void SaveWavFile(const char* filename, short* samples, int numSamples, int sampleRate, int channels) {
    FILE* f = NULL; fopen_s(&f, filename, "wb"); if (!f) return;
    WavHeader hdr = {0};
    memcpy(hdr.riff, "RIFF", 4); memcpy(hdr.wave, "WAVE", 4);
    memcpy(hdr.fmt, "fmt ", 4); memcpy(hdr.data, "data", 4);
    hdr.fmtSize = 16; hdr.audioFormat = 1; hdr.numChannels = (WORD)channels;
    hdr.sampleRate = (DWORD)sampleRate; hdr.bitsPerSample = 16;
    hdr.byteRate = hdr.sampleRate * hdr.numChannels * 2;
    hdr.blockAlign = hdr.numChannels * 2;
    hdr.dataSize = numSamples * sizeof(short);
    hdr.fileSize = sizeof(WavHeader) - 8 + hdr.dataSize;
    fwrite(&hdr, sizeof(hdr), 1, f);
    fwrite(samples, sizeof(short), numSamples, f);
    fclose(f);
}

// --- Whisper ---

void RunWhisper(const char* wavPath) {
    char cmd[1024];
    sprintf_s(cmd, sizeof(cmd),
              "\"C:\\Whisper.Cpp\\whisper-cli.exe\" -l pt -m \"C:\\Whisper.Cpp\\models\\ggml-base.bin\" --no-timestamps -f \"%s\"", wavPath);
    
    AddChatLine("[Whisper] A transcrever...");
    
    SECURITY_ATTRIBUTES sa = {0}; sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE hReadPipe = NULL, hWritePipe = NULL;
    CreatePipe(&hReadPipe, &hWritePipe, &sa, 0);
    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);
    
    STARTUPINFOA si = {0}; si.cb = sizeof(si); si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWritePipe; si.hStdError = hWritePipe;
    PROCESS_INFORMATION pi = {0};
    
    if (CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hWritePipe);
        char output[4096] = {0}; DWORD bytesRead = 0, totalRead = 0;
        while (ReadFile(hReadPipe, output + totalRead, sizeof(output) - totalRead - 1, &bytesRead, NULL) && bytesRead > 0)
            totalRead += bytesRead;
        output[totalRead] = '\0';
        WaitForSingleObject(pi.hProcess, 30000);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(hReadPipe);
        
        // Clean output
        char cleaned[4096] = {0}; int j = 0;
        for (int i = 0; output[i] && j < sizeof(cleaned) - 1; i++) {
            if (output[i] != '\r' && output[i] != '\n') cleaned[j++] = output[i];
            else if (j > 0 && cleaned[j-1] != ' ') cleaned[j++] = ' ';
        }
        char* start = cleaned; while (*start == ' ') start++;
        char* end = start + strlen(start) - 1; while (end > start && *end == ' ') *end-- = '\0';
        
        if (strlen(start) > 0) {
            char msg[512]; sprintf_s(msg, sizeof(msg), "[Tu] %s", start); AddChatLine(msg);
            SendToHermes(start);
        } else {
            AddChatLine("[Whisper] Nao entendi.");
        }
    } else {
        AddChatLine("[Erro] Falha ao executar Whisper.");
        if (hWritePipe) CloseHandle(hWritePipe);
        if (hReadPipe) CloseHandle(hReadPipe);
    }
}

// --- Hermes API ---

void SendToHermes(const char* text) {
    AddChatLine("[Drisa] A enviar para Hermes...");
    
    char escaped[4096]; int e = 0;
    for (int i = 0; text[i] && e < sizeof(escaped) - 2; i++) {
        if (text[i] == '"') { escaped[e++] = '\\'; escaped[e++] = '"'; }
        else if (text[i] == '\\') { escaped[e++] = '\\'; escaped[e++] = '\\'; }
        else if (text[i] == '\n') { escaped[e++] = '\\'; escaped[e++] = 'n'; }
        else escaped[e++] = text[i];
    }
    escaped[e] = '\0';
    
    char jsonBody[8192];
    sprintf_s(jsonBody, sizeof(jsonBody),
              "{\"model\":\"auto\",\"input\":[{\"role\":\"user\",\"content\":\"%s\"}],\"stream\":false}", escaped);
    
    HINTERNET hSession = WinHttpOpen(L"Drisa/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hSession) { AddChatLine("[Erro] WinHTTP falhou."); return; }
    
    HINTERNET hConnect = WinHttpConnect(hSession, HERMES_HOST, HERMES_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); AddChatLine("[Erro] Nao conseguiu ligar ao Hermes."); return; }
    
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", HERMES_PATH, NULL, NULL, NULL, 0);
    if (!hRequest) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return; }
    
    WinHttpAddRequestHeaders(hRequest, L"Content-Type: application/json", -1, WINHTTP_ADDREQ_FLAG_ADD);
    
    if (WinHttpSendRequest(hRequest, NULL, 0, jsonBody, (DWORD)strlen(jsonBody), (DWORD)strlen(jsonBody), 0)) {
        WinHttpReceiveResponse(hRequest, NULL);
        DWORD bytesAvailable = 0; std::string response;
        do {
            bytesAvailable = 0;
            WinHttpQueryDataAvailable(hRequest, &bytesAvailable);
            if (bytesAvailable > 0) {
                char* buffer = new char[bytesAvailable + 1];
                DWORD bytesRead = 0;
                WinHttpReadData(hRequest, buffer, bytesAvailable, &bytesRead);
                buffer[bytesRead] = '\0';
                response += buffer;
                delete[] buffer;
            }
        } while (bytesAvailable > 0);
        
        // Parse JSON response
        const char* contentStart = strstr(response.c_str(), "\"content\":\"");
        if (!contentStart) contentStart = strstr(response.c_str(), "\"text\":\"");
        
        if (contentStart) {
            contentStart = strchr(contentStart, ':') + 1;
            while (*contentStart == ' ' || *contentStart == '"') contentStart++;
            char hermesResponse[4096] = {0}; int r = 0;
            while (*contentStart && *contentStart != '"' && r < sizeof(hermesResponse) - 1) {
                if (*contentStart == '\\' && *(contentStart + 1) == '"') { hermesResponse[r++] = '"'; contentStart += 2; }
                else if (*contentStart == '\\' && *(contentStart + 1) == 'n') { hermesResponse[r++] = ' '; contentStart += 2; }
                else hermesResponse[r++] = *contentStart++;
            }
            hermesResponse[r] = '\0';
            if (strlen(hermesResponse) > 0) {
                char msg[512]; sprintf_s(msg, sizeof(msg), "[Drisa] %s", hermesResponse); AddChatLine(msg);
                SpeakText(hermesResponse);
            }
        }
    } else {
        AddChatLine("[Erro] Falha ao enviar para Hermes.");
    }
    
    WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
}

// --- Whisper Thread ---

DWORD WINAPI WhisperThread(LPVOID param) {
    const char* path = (const char*)param;
    RunWhisper(path);
    free(param);
    return 0;
}

// --- Audio Capture ---

DWORD WINAPI AudioCaptureThread(LPVOID param) {
    HRESULT hr;
    IMMDeviceEnumerator* pEnumerator = NULL;
    IMMDevice* pDevice = NULL;
    
    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr)) return 1;
    
    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator);
    if (FAILED(hr)) { CoUninitialize(); return 1; }
    hr = pEnumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &pDevice);
    if (FAILED(hr)) { pEnumerator->Release(); CoUninitialize(); return 1; }
    hr = pDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&g_pAudioClient);
    if (FAILED(hr)) { pDevice->Release(); pEnumerator->Release(); CoUninitialize(); return 1; }
    hr = g_pAudioClient->GetMixFormat(&g_pWaveFormat);
    if (FAILED(hr)) { g_pAudioClient->Release(); pDevice->Release(); pEnumerator->Release(); CoUninitialize(); return 1; }
    hr = g_pAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 10000000, 0, g_pWaveFormat, NULL);
    if (FAILED(hr)) { CoTaskMemFree(g_pWaveFormat); g_pAudioClient->Release(); pDevice->Release(); pEnumerator->Release(); CoUninitialize(); return 1; }
    hr = g_pAudioClient->GetService(__uuidof(IAudioCaptureClient), (void**)&g_pCaptureClient);
    if (FAILED(hr)) { g_pAudioClient->Release(); pDevice->Release(); pEnumerator->Release(); CoUninitialize(); return 1; }
    hr = g_pAudioClient->Start();
    if (FAILED(hr)) { g_pCaptureClient->Release(); g_pAudioClient->Release(); pDevice->Release(); pEnumerator->Release(); CoUninitialize(); return 1; }
    
    g_isCapturing = true; g_pcmSize = 0; g_silenceFrames = 0; g_voiceFrames = 0; g_isRecording = false;
    int sampleRate = g_pWaveFormat->nSamplesPerSec;
    int channels = g_pWaveFormat->nChannels;
    AddChatLine("[Audio] Microfone ativo.");
    
    while (g_isCapturing) {
        UINT32 packetLength = 0; BYTE* pData = NULL; UINT32 numFramesAvailable = 0; DWORD flags = 0;
        hr = g_pCaptureClient->GetNextPacketSize(&packetLength);
        if (FAILED(hr)) break;
        while (packetLength != 0 && g_isCapturing) {
            hr = g_pCaptureClient->GetBuffer(&pData, &numFramesAvailable, &flags, NULL, NULL);
            if (FAILED(hr)) break;
            if (numFramesAvailable > 0 && pData && (flags & AUDCLNT_BUFFERFLAGS_SILENT) == 0) {
                float energy = 0.0f;
                short* samples = (short*)pData;
                int totalSamples = numFramesAvailable * channels;
                for (int i = 0; i < totalSamples; i++) { float s = samples[i] / 32768.0f; energy += s * s; }
                energy /= totalSamples;
                if (energy > g_energyThreshold) {
                    g_voiceFrames++; g_silenceFrames = 0;
                    if (!g_isRecording && g_voiceFrames > 5) { g_isRecording = true; g_pcmSize = 0; AddChatLine("[Audio] Voz detectada, a gravar..."); }
                    if (g_isRecording) {
                        int needed = g_pcmSize + totalSamples;
                        if (needed > g_pcmCapacity) { g_pcmCapacity = needed * 2; g_pcmBuffer = (short*)realloc(g_pcmBuffer, g_pcmCapacity * sizeof(short)); }
                        memcpy(g_pcmBuffer + g_pcmSize, samples, totalSamples * sizeof(short));
                        g_pcmSize += totalSamples;
                    }
                } else {
                    g_silenceFrames++;
                    if (g_isRecording && g_silenceFrames > sampleRate / 100) {
                        g_isRecording = false; g_voiceFrames = 0;
                        if (g_pcmSize > sampleRate / 2) PostMessageW((HWND)param, WM_AUDIO_EVENT, 0, 0);
                        else g_pcmSize = 0;
                    }
                }
            }
            g_pCaptureClient->ReleaseBuffer(numFramesAvailable);
            g_pCaptureClient->GetNextPacketSize(&packetLength);
        }
        Sleep(10);
    }
    g_pAudioClient->Stop();
    if (g_pCaptureClient) g_pCaptureClient->Release();
    if (g_pAudioClient) g_pAudioClient->Release();
    if (g_pWaveFormat) CoTaskMemFree(g_pWaveFormat);
    pDevice->Release(); pEnumerator->Release(); CoUninitialize();
    return 0;
}

void ToggleMicrophone() {
    if (g_isCapturing) {
        g_isCapturing = false; g_micActive = false;
        if (g_hAudioThread) { WaitForSingleObject(g_hAudioThread, 5000); CloseHandle(g_hAudioThread); g_hAudioThread = NULL; }
        if (g_pcmBuffer) { free(g_pcmBuffer); g_pcmBuffer = NULL; }
        g_pcmSize = 0; g_pcmCapacity = 0;
        AddChatLine("[Audio] Microfone desligado.");
    } else {
        g_micActive = true;
        g_pcmBuffer = (short*)malloc(16000 * sizeof(short)); g_pcmCapacity = 16000; g_pcmSize = 0;
        g_hAudioThread = CreateThread(NULL, 0, AudioCaptureThread, g_hwnd, 0, NULL);
        if (!g_hAudioThread) { g_micActive = false; AddChatLine("[Erro] Falha ao iniciar microfone."); }
    }
}

// --- Virtual World ---

void LaunchVirtualWorld() {
    // Launch the virtual world executable
    char exePath[MAX_PATH];
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    // Replace drisa.exe with drisa_world.exe in the same directory
    char* lastSlash = strrchr(exePath, '\\');
    if (lastSlash) {
        strcpy_s(lastSlash + 1, MAX_PATH - (lastSlash - exePath + 1), "drisa_world.exe");
    }
    
    STARTUPINFOA si = {0};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {0};
    
    if (CreateProcessA(NULL, exePath, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        AddChatLine("[Mundo Virtual] A abrir...");
    } else {
        AddChatLine("[Erro] Falha ao abrir Mundo Virtual.");
    }
}

// --- Window Procedure ---

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP || lParam == WM_LBUTTONUP) ShowTrayMenu(hwnd);
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDM_MIC: ToggleMicrophone(); if (g_hMenu) DestroyMenu(g_hMenu); g_hMenu = NULL; break;
                case IDM_WORLD: LaunchVirtualWorld(); break;
                case IDM_AUTOSTART: ToggleAutoStart(); if (g_hMenu) DestroyMenu(g_hMenu); g_hMenu = NULL; break;
                case IDM_EXIT: g_isCapturing = false; PostQuitMessage(0); break;
            }
            return 0;
        case WM_AUDIO_EVENT: {
            if (g_pcmBuffer && g_pcmSize > 0) {
                int targetRate = 16000;
                int srcRate = g_pWaveFormat ? g_pWaveFormat->nSamplesPerSec : 44100;
                int channels = g_pWaveFormat ? g_pWaveFormat->nChannels : 1;
                short* mono16k = NULL; int monoSize = 0;
                if (channels > 1) {
                    monoSize = g_pcmSize / channels;
                    mono16k = (short*)malloc(monoSize * sizeof(short));
                    for (int i = 0; i < monoSize; i++) { int sum = 0; for (int c = 0; c < channels; c++) sum += g_pcmBuffer[i * channels + c]; mono16k[i] = (short)(sum / channels); }
                } else { monoSize = g_pcmSize; mono16k = (short*)malloc(monoSize * sizeof(short)); memcpy(mono16k, g_pcmBuffer, monoSize * sizeof(short)); }
                short* finalSamples = NULL; int finalSize = 0;
                if (srcRate != targetRate) {
                    finalSize = (int)((double)monoSize * targetRate / srcRate);
                    finalSamples = (short*)malloc(finalSize * sizeof(short));
                    for (int i = 0; i < finalSize; i++) { int srcIdx = (int)((double)i * srcRate / targetRate); if (srcIdx >= monoSize) srcIdx = monoSize - 1; finalSamples[i] = mono16k[srcIdx]; }
                } else { finalSize = monoSize; finalSamples = mono16k; mono16k = NULL; }
                char tmpPath[MAX_PATH]; GetTempPathA(MAX_PATH, tmpPath); strcat_s(tmpPath, "drisa_audio.wav");
                SaveWavFile(tmpPath, finalSamples, finalSize, targetRate, 1);
                free(finalSamples); if (mono16k) free(mono16k);
                g_pcmSize = 0;
                char* pathCopy = _strdup(tmpPath);
                HANDLE hThread = CreateThread(NULL, 0, WhisperThread, pathCopy, 0, NULL);
                if (hThread) CloseHandle(hThread);
            }
            return 0;
        }
        case WM_DESTROY: RemoveTrayIcon(); PostQuitMessage(0); return 0;
        default: return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// --- Entry Point ---

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    CoCreateInstance(CLSID_SpVoice, NULL, CLSCTX_ALL, IID_ISpVoice, (void**)&g_pVoice);

    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXW); wc.lpfnWndProc = WndProc; wc.hInstance = hInstance;
    wc.lpszClassName = L"DrisaTrayClass"; wc.hIcon = CreateDrisaIcon();
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(0, L"DrisaTrayClass", L"Drisa", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, hInstance, NULL);
    CreateTrayIcon(g_hwnd);

    Sleep(500);
    SpeakText("Ola Kiko! Sou a Drisa. Ligue o microfone no tray para falar comigo.");
    AddChatLine("[Drisa] Ola! Ligue o microfone no tray.");

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

    g_isCapturing = false;
    if (g_hAudioThread) { WaitForSingleObject(g_hAudioThread, 5000); CloseHandle(g_hAudioThread); }
    if (g_pcmBuffer) free(g_pcmBuffer);
    RemoveTrayIcon();
    if (g_pVoice) { g_pVoice->Release(); g_pVoice = NULL; }
    if (g_hMenu) DestroyMenu(g_hMenu);
    CoUninitialize();
    return 0;
}
