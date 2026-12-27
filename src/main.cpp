// Pantallazos - capturas de pantalla para Windows 10/11
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellscalingapi.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <wincodec.h>
#include <objidl.h>
#include <algorithm>
using std::max;
using std::min;
#include <gdiplus.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <turbojpeg.h>
#include "resource.h"
#include "version.h"

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

typedef std::wstring str;

static const wchar_t* APP = L"Pantallazos";
static const wchar_t* CLS = L"PantallazosVentana";
static const wchar_t* CLS_POP = L"PantallazosAviso";
static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

enum { WM_TRAY = WM_APP + 1, WM_SAVED, WM_SHOWME, WM_QUITNOW, WM_ESTIM, WM_UPD };
enum { HK_MAIN = 1, HK_PRT = 10 };
enum { T_DELAY = 1, T_SHOT, T_POP, T_EST };
enum {
    ID_SHOT = 100, ID_KEY, ID_PATH, ID_BROWSE, ID_OPEN, ID_AREA, ID_FMT, ID_QUAL, ID_SIZE, ID_PREFIX,
    ID_DELAY, ID_NOTIFY, ID_SOUND, ID_CLIP, ID_CURSOR, ID_AUTO, ID_BG, ID_VIEW, ID_UPD, ID_CHIP, ID_TAB0, ID_TAB1,
    IDM_SHOT = 300, IDM_FOLDER, IDM_CONFIG, IDM_EXIT, IDM_UPD
};

static const COLORREF C_BG = RGB(12, 11, 10), C_CARD = RGB(20, 18, 16), C_CTL = RGB(28, 25, 23), C_CTLHOT = RGB(41, 37, 33),
    C_LINE = RGB(42, 37, 34), C_TRACK = RGB(67, 59, 53), C_OR = RGB(249, 115, 22), C_ORTOP = RGB(251, 146, 74), C_ONOR = RGB(22, 12, 5),
    C_TEXT = RGB(250, 250, 249), C_MUTED = RGB(168, 162, 158), C_WARN = RGB(251, 191, 36), C_ERR = RGB(239, 68, 68);
static const int NCMP = 5, CMPQ[NCMP] = {0, 100, 90, 70, 50}; // 0 es PNG

struct Config {
    str folder, prefix = L"Pantallazo";
    UINT mod = 0, vk = VK_F8;
    int area = 0;     // 0 todas, 1 principal, 2 donde esta el mouse
    int fmt = 0;      // 0 PNG, 1 JPG
    int quality = 90; // JPG
    int size = 0;     // 0 100%, 1 75%, 2 50%
    int delay = 0;    // indice
    bool notify = true, sound = true, clip = false, cursor = false, bg = true, bgTold = false, autoUpd = true;
} cfg;
static const int DELAYS[] = {0, 3, 5, 10};
static const int SIZES[] = {100, 75, 50};

struct Shot {
    int w = 0, h = 0;
    std::vector<BYTE> px;
    SYSTEMTIME t{};
    Config c;
    HMONITOR mon = nullptr;
};
struct Result {
    bool ok = false;
    str path, error;
    int w = 0, h = 0;
    ULONGLONG bytes = 0;
    HBITMAP thumb = nullptr;
    int tw = 0, th = 0;
    HMONITOR mon = nullptr;
    bool notify = true;
};

static HINSTANCE hInst;
static HWND hWnd, hPop;
static int dpi = 96;
static HFONT fBody, fBold, fSmall, fTiny, fHead, fHeadI, fLogo, fTab, fBig, fChip, fCard;
static HWND lastFocus = nullptr;
static ULONGLONG cmpBytes[NCMP];
static int cmpHot = -1;
static HBRUSH brCtl;
static bool capturing = false, hkOk = false;
static UINT capMods = 0;
static str heroMsg;
static bool heroErr = false;
static Result last;
static int countdown = 0;
static bool reshow = false;
static UINT msgTaskbar;
static str iniPath;

struct Popup { str title, sub; HBITMAP bmp = nullptr; int bw = 0, bh = 0; bool err = false; str open; } pop;

static int S(int v) { return MulDiv(v, dpi, 96); }

// ---------------------------------------------------------------- utilidades
static str knownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr; str r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &p)) && p) r = p;
    CoTaskMemFree(p);
    return r;
}
static str exePath() {
    wchar_t b[2048]; DWORD n = GetModuleFileNameW(nullptr, b, 2048);
    return str(b, n);
}
static str fmtNum(double v, int dec) {
    wchar_t b[64]; swprintf(b, 64, L"%.*f", dec, v);
    str s = b; for (auto& c : s) if (c == L'.') c = L',';
    return s;
}
static str humanSize(ULONGLONG b) {
    if (b >= 1024 * 1024) return fmtNum(b / 1048576.0, 1) + L" MB";
    return fmtNum(std::max(1.0, b / 1024.0), 0) + L" KB";
}
static str fileName(const str& p) { size_t i = p.find_last_of(L"\\/"); return i == str::npos ? p : p.substr(i + 1); }
static str cleanPrefix(str s) {
    str r;
    for (wchar_t c : s) if (c >= 32 && !wcschr(L"<>:\"/\\|?*", c)) r += c;
    while (!r.empty() && (r.back() == L' ' || r.back() == L'.')) r.pop_back();
    while (!r.empty() && r.front() == L' ') r.erase(r.begin());
    return r.substr(0, 60);
}

static str keyName(UINT vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1);
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return str(1, (wchar_t)vk);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return L"Num " + std::to_wstring(vk - VK_NUMPAD0);
    switch (vk) {
        case VK_SNAPSHOT: return L"ImprPant";
        case VK_PAUSE: case VK_CANCEL: return L"Pausa";
        case VK_SCROLL: return L"BloqDespl";
        case VK_INSERT: return L"Insert";
        case VK_DELETE: return L"Supr";
        case VK_HOME: return L"Inicio";
        case VK_END: return L"Fin";
        case VK_PRIOR: return L"RePág";
        case VK_NEXT: return L"AvPág";
        case VK_LEFT: return L"Izquierda";
        case VK_RIGHT: return L"Derecha";
        case VK_UP: return L"Arriba";
        case VK_DOWN: return L"Abajo";
        case VK_SPACE: return L"Espacio";
        case VK_RETURN: return L"Enter";
        case VK_BACK: return L"Retroceso";
        case VK_TAB: return L"Tab";
        case VK_MULTIPLY: return L"Num *";
        case VK_ADD: return L"Num +";
        case VK_SUBTRACT: return L"Num -";
        case VK_DECIMAL: return L"Num .";
        case VK_DIVIDE: return L"Num /";
    }
    wchar_t b[64] = L"";
    GetKeyNameTextW((LONG)(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16), b, 64);
    return b[0] ? str(b) : L"Tecla " + std::to_wstring(vk);
}
static std::vector<str> comboParts(UINT mod, UINT vk) {
    std::vector<str> p;
    if (mod & MOD_CONTROL) p.push_back(L"Ctrl");
    if (mod & MOD_ALT) p.push_back(L"Alt");
    if (mod & MOD_SHIFT) p.push_back(L"Mayús");
    if (vk) p.push_back(keyName(vk));
    return p;
}
static str comboText(UINT mod, UINT vk) {
    str s; for (auto& p : comboParts(mod, vk)) { if (!s.empty()) s += L" + "; s += p; }
    return s;
}
// Teclas que pueden usarse solas sin estorbar al escribir
static bool aloneOk(UINT vk) {
    return (vk >= VK_F1 && vk <= VK_F24) || vk == VK_SNAPSHOT || vk == VK_PAUSE || vk == VK_SCROLL || vk == VK_INSERT ||
           (vk >= VK_BROWSER_BACK && vk <= VK_LAUNCH_APP2);
}

// ---------------------------------------------------------------- configuracion
static void iniSet(const wchar_t* k, const str& v) { WritePrivateProfileStringW(L"Pantallazos", k, v.c_str(), iniPath.c_str()); }
static int iniInt(const wchar_t* k, int d, int lo, int hi) {
    int v = (int)GetPrivateProfileIntW(L"Pantallazos", k, d, iniPath.c_str());
    return v < lo || v > hi ? d : v;
}
static void saveCfg() {
    iniSet(L"Carpeta", cfg.folder); iniSet(L"Nombre", L"\"" + cfg.prefix + L"\"");
    iniSet(L"Mod", std::to_wstring(cfg.mod)); iniSet(L"Tecla", std::to_wstring(cfg.vk));
    iniSet(L"Pantalla", std::to_wstring(cfg.area)); iniSet(L"Formato", std::to_wstring(cfg.fmt));
    iniSet(L"Calidad", std::to_wstring(cfg.quality)); iniSet(L"Tamano", std::to_wstring(cfg.size));
    iniSet(L"Espera", std::to_wstring(cfg.delay)); iniSet(L"Aviso", cfg.notify ? L"1" : L"0");
    iniSet(L"Sonido", cfg.sound ? L"1" : L"0"); iniSet(L"Portapapeles", cfg.clip ? L"1" : L"0");
    iniSet(L"Puntero", cfg.cursor ? L"1" : L"0"); iniSet(L"SegundoPlano", cfg.bg ? L"1" : L"0");
    iniSet(L"Actualizar", cfg.autoUpd ? L"1" : L"0");
    iniSet(L"AvisoSegundoPlano", cfg.bgTold ? L"1" : L"0");
}
static void loadCfg() {
    str dir = knownFolder(FOLDERID_RoamingAppData) + L"\\Pantallazos";
    CreateDirectoryW(dir.c_str(), nullptr);
    iniPath = dir + L"\\config.ini";
    HANDLE h = CreateFileW(iniPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h != INVALID_HANDLE_VALUE) { // UTF-16 para que las tildes de la carpeta se guarden bien
        const wchar_t* s = L"\xFEFF[Pantallazos]\r\n"; DWORD n;
        WriteFile(h, s, (DWORD)(wcslen(s) * 2), &n, nullptr); CloseHandle(h);
    }
    wchar_t b[2048];
    GetPrivateProfileStringW(L"Pantallazos", L"Carpeta", L"", b, 2048, iniPath.c_str());
    cfg.folder = b;
    if (cfg.folder.empty()) cfg.folder = knownFolder(FOLDERID_Pictures) + L"\\Pantallazos";
    GetPrivateProfileStringW(L"Pantallazos", L"Nombre", L"Pantallazo", b, 2048, iniPath.c_str());
    cfg.prefix = cleanPrefix(b);
    cfg.mod = iniInt(L"Mod", 0, 0, 7); cfg.vk = iniInt(L"Tecla", VK_F8, 1, 254);
    cfg.area = iniInt(L"Pantalla", 0, 0, 2); cfg.fmt = iniInt(L"Formato", 0, 0, 1);
    cfg.quality = iniInt(L"Calidad", 90, 10, 100); cfg.size = iniInt(L"Tamano", 0, 0, 2);
    cfg.delay = iniInt(L"Espera", 0, 0, 3);
    cfg.notify = iniInt(L"Aviso", 1, 0, 1); cfg.sound = iniInt(L"Sonido", 1, 0, 1);
    cfg.clip = iniInt(L"Portapapeles", 0, 0, 1); cfg.cursor = iniInt(L"Puntero", 0, 0, 1);
    cfg.autoUpd = iniInt(L"Actualizar", 1, 0, 1);
    cfg.bg = iniInt(L"SegundoPlano", 1, 0, 1); cfg.bgTold = iniInt(L"AvisoSegundoPlano", 0, 0, 1);
}
static bool autoStart() {
    return RegGetValueW(HKEY_CURRENT_USER, RUNKEY, APP, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}
static void setAutoStart(bool on) {
    if (on) {
        str v = L"\"" + exePath() + L"\" --bandeja";
        RegSetKeyValueW(HKEY_CURRENT_USER, RUNKEY, APP, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * 2));
    } else RegDeleteKeyValueW(HKEY_CURRENT_USER, RUNKEY, APP);
}

// ---------------------------------------------------------------- guardar imagenes (hilo aparte)
static std::mutex qMx;
static std::condition_variable qCv;
static std::deque<Shot*> queue_;
static bool qStop = false;

template <class T> struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() { return p; }
};

static HRESULT writeJpeg(IWICBitmapSource* src, int w, int h, int quality, const str& path) {
    UINT row = (w * 3 + 3) & ~3u; std::vector<BYTE> px((size_t)row * h);
    HRESULT hr = src->CopyPixels(nullptr, row, (UINT)px.size(), px.data());
    if (FAILED(hr)) return hr;
    tjhandle t = tjInitCompress(); if (!t) return E_OUTOFMEMORY;
    unsigned char* out = nullptr; unsigned long n = 0;
    // desde 85% el color va a resolucion completa: el texto queda nitido
    int e = tjCompress2(t, px.data(), w, row, h, TJPF_BGR, &out, &n, quality >= 85 ? TJSAMP_444 : TJSAMP_420, quality, TJFLAG_ACCURATEDCT);
    tjDestroy(t);
    hr = e ? E_FAIL : S_OK;
    if (!e) {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD wr = 0;
        if (f == INVALID_HANDLE_VALUE) hr = HRESULT_FROM_WIN32(GetLastError());
        else {
            if (!WriteFile(f, out, n, &wr, nullptr)) hr = HRESULT_FROM_WIN32(GetLastError());
            else if (wr != n) hr = HRESULT_FROM_WIN32(ERROR_DISK_FULL);
            CloseHandle(f);
        }
    }
    tjFree(out);
    return hr;
}
static HRESULT encode(const Shot& s, const Config& c, const str& path, int& ow, int& oh) {
    Com<IWICImagingFactory> f; Com<IWICBitmap> bmp; Com<IWICBitmapScaler> sc; Com<IWICFormatConverter> cv;
    Com<IWICStream> st; Com<IWICBitmapEncoder> en; Com<IWICBitmapFrameEncode> fr; Com<IPropertyBag2> bag;
    HRESULT hr;
#define T(x) if (FAILED(hr = (x))) return hr
    T(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&f));
    T(f->CreateBitmapFromMemory(s.w, s.h, GUID_WICPixelFormat32bppBGR, s.w * 4, (UINT)s.px.size(), (BYTE*)s.px.data(), &bmp));
    IWICBitmapSource* src = bmp.p;
    ow = s.w; oh = s.h;
    int pct = SIZES[c.size];
    if (pct != 100) {
        ow = std::max(1, s.w * pct / 100); oh = std::max(1, s.h * pct / 100);
        T(f->CreateBitmapScaler(&sc));
        T(sc->Initialize(src, ow, oh, WICBitmapInterpolationModeFant));
        src = sc.p;
    }
    T(f->CreateFormatConverter(&cv));
    T(cv->Initialize(src, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
    if (c.fmt == 1) return writeJpeg(cv.p, ow, oh, c.quality, path);
    T(f->CreateStream(&st));
    T(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    T(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &en));
    T(en->Initialize(st.p, WICBitmapEncoderNoCache));
    T(en->CreateNewFrame(&fr, &bag));
    T(fr->Initialize(bag.p));
    T(fr->SetSize(ow, oh));
    T(fr->SetResolution(96, 96));
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
    T(fr->SetPixelFormat(&pf));
    T(fr->WriteSource(cv.p, nullptr));
    T(fr->Commit());
    T(en->Commit());
#undef T
    return S_OK;
}

static HBITMAP makeThumb(const Shot& s, int& tw, int& th) {
    double k = std::min(240.0 / s.w, 135.0 / s.h);
    tw = std::max(1, (int)(s.w * k)); th = std::max(1, (int)(s.h * k));
    HDC sd = GetDC(nullptr), dc = CreateCompatibleDC(sd);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), tw, -th, 1, 32, BI_RGB};
    void* bits; HBITMAP b = CreateDIBSection(sd, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ o = SelectObject(dc, b);
    SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
    BITMAPINFO si{}; si.bmiHeader = {sizeof(BITMAPINFOHEADER), s.w, -s.h, 1, 32, BI_RGB};
    StretchDIBits(dc, 0, 0, tw, th, 0, 0, s.w, s.h, s.px.data(), &si, DIB_RGB_COLORS, SRCCOPY);
    GdiFlush();
    SelectObject(dc, o); DeleteDC(dc); ReleaseDC(nullptr, sd);
    return b;
}

static Result* saveShot(Shot& s) {
    Result* r = new Result; r->mon = s.mon; r->notify = s.c.notify;
    int e = SHCreateDirectoryExW(nullptr, s.c.folder.c_str(), nullptr);
    DWORD at = GetFileAttributesW(s.c.folder.c_str());
    if (at == INVALID_FILE_ATTRIBUTES || !(at & FILE_ATTRIBUTE_DIRECTORY)) {
        (void)e; r->error = L"No se puede abrir la carpeta. Elige otra."; return r;
    }
    wchar_t ts[64];
    swprintf(ts, 64, L"%04d-%02d-%02d %02d.%02d.%02d", s.t.wYear, s.t.wMonth, s.t.wDay, s.t.wHour, s.t.wMinute, s.t.wSecond);
    str base = s.c.folder;
    if (base.back() != L'\\') base += L'\\';
    base += (s.c.prefix.empty() ? str() : s.c.prefix + L" ") + ts;
    str ext = s.c.fmt == 1 ? L".jpg" : L".png", path = base + ext;
    for (int i = 2; GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; i++) path = base + L" (" + std::to_wstring(i) + L")" + ext;
    str tmp = path + L".tmp";
    HRESULT hr = encode(s, s.c, tmp, r->w, r->h);
    if (SUCCEEDED(hr) && !MoveFileExW(tmp.c_str(), path.c_str(), 0)) hr = HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(hr)) {
        DeleteFileW(tmp.c_str());
        if (hr == HRESULT_FROM_WIN32(ERROR_DISK_FULL)) r->error = L"El disco está lleno.";
        else if (hr == E_ACCESSDENIED) r->error = L"Windows no deja guardar en esa carpeta. Elige otra.";
        else { wchar_t b[96]; swprintf(b, 96, L"No se pudo guardar (error %08lX).", (unsigned long)hr); r->error = b; }
        return r;
    }
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) r->bytes = ((ULONGLONG)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    r->ok = true; r->path = path; r->thumb = makeThumb(s, r->tw, r->th);
    return r;
}
static void worker() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        Shot* s;
        {
            std::unique_lock<std::mutex> l(qMx);
            qCv.wait(l, [] { return qStop || !queue_.empty(); });
            if (queue_.empty()) break;
            s = queue_.front(); queue_.pop_front();
        }
        Result* r = saveShot(*s);
        delete s;
        if (!PostMessageW(hWnd, WM_SAVED, 0, (LPARAM)r)) { if (r->thumb) DeleteObject(r->thumb); delete r; }
    }
    CoUninitialize();
}

// ---------------------------------------------------------------- calculo del peso de las fotos
// Guarda una muestra de la pantalla y la comprime de verdad con los ajustes elegidos.
static std::shared_ptr<Shot> sample;
static int sampleArea = -1;
static struct { std::shared_ptr<Shot> s; Config c; LONG gen = 0, tbl = 0; bool stop = false; } job;
static std::mutex eMx;
static std::condition_variable eCv;
static LONG estGen = 0, tblGen = 0;
static int tblSize = -1;
static ULONGLONG estBytes = 0;
static int estW = 0, estH = 0;
struct Estim { ULONGLONG bytes = 0; int w = 0, h = 0; LONG gen = 0; int idx = -1; };

static void estimator() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t);
    str tmp = str(t) + L"pantallazos_calculo.tmp";
    LONG doneGen = 0; int next = 0;
    for (;;) {
        std::shared_ptr<Shot> s; Config c; LONG g, tg;
        {
            std::unique_lock<std::mutex> l(eMx);
            eCv.wait(l, [] { return job.stop || job.s; });
            if (job.stop) break;
            s = std::move(job.s); job.s.reset(); c = job.c; g = job.gen; tg = job.tbl;
        }
        auto measure = [&](const Config& k, int idx, LONG gen) {
            Estim* e = new Estim; e->gen = gen; e->idx = idx; WIN32_FILE_ATTRIBUTE_DATA fa;
            if (SUCCEEDED(encode(*s, k, tmp, e->w, e->h)) && GetFileAttributesExW(tmp.c_str(), GetFileExInfoStandard, &fa)) e->bytes = fa.nFileSizeLow;
            DeleteFileW(tmp.c_str());
            if (!PostMessageW(hWnd, WM_ESTIM, 0, (LPARAM)e)) delete e;
        };
        measure(c, -1, g);
        if (doneGen != tg) { doneGen = tg; next = 0; }
        for (; next < NCMP; next++) { // tabla para comparar; se interrumpe si cambian los ajustes y luego sigue donde iba
            { std::lock_guard<std::mutex> l(eMx); if (job.stop || job.s) break; }
            Config k = c; k.fmt = CMPQ[next] ? 1 : 0; if (CMPQ[next]) k.quality = CMPQ[next];
            measure(k, next, tg);
        }
    }
    CoUninitialize();
}
static void askEstimate(bool fresh = false) {
    if (fresh) sample.reset();
    if (hWnd) SetTimer(hWnd, T_EST, 150, nullptr);
}

// ---------------------------------------------------------------- dibujo
using Gdiplus::RectF;
static Gdiplus::Color gc(COLORREF c, BYTE a = 255) { return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }
static const float SLANT = 0.2f;

// Rectangulo redondeado, con inclinacion opcional hacia la derecha
static void shapePath(Gdiplus::GraphicsPath& p, RECT r, float rad, float k) {
    float h = (float)(r.bottom - r.top), in = k * h / 2;
    float x = r.left + in, y = (float)r.top, w = r.right - r.left - 2 * in, d = rad * 2;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure();
    if (k != 0) { Gdiplus::Matrix m(1, 0, -k, 1, k * (y + h / 2), 0); p.Transform(&m); }
}
static void shape(HDC dc, RECT r, float rad, float k, COLORREF top, COLORREF bot) {
    if (r.right <= r.left || r.bottom <= r.top) return;
    Gdiplus::Graphics g(dc); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath p; shapePath(p, r, rad, k);
    if (top == bot) { Gdiplus::SolidBrush b(gc(top)); g.FillPath(&b, &p); }
    else {
        Gdiplus::LinearGradientBrush b(Gdiplus::PointF(0, r.top - 1.f), Gdiplus::PointF(0, r.bottom + 1.f), gc(top), gc(bot));
        g.FillPath(&b, &p);
    }
}
static void outlined(HDC dc, RECT r, float rad, float k, COLORREF line, COLORREF fillc, int t) {
    shape(dc, r, rad, k, line, line); InflateRect(&r, -t, -t); shape(dc, r, std::max(1.f, rad - t), k, fillc, fillc);
}
static void chevron(HDC dc, int cx, int cy, int s, bool right, COLORREF c, float w) {
    Gdiplus::Graphics g(dc); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen p(gc(c), w); p.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound); p.SetLineJoin(Gdiplus::LineJoinRound);
    float d = right ? s / 2.f : -s / 2.f;
    Gdiplus::PointF pt[] = {{cx - d, (float)cy - s}, {cx + d, (float)cy}, {cx - d, (float)cy + s}};
    g.DrawLines(&p, pt, 3);
}
enum Face { TXT, BOLD, HEAD, HEADI };
static HFONT mkFont(int px, Face f, int d) {
    return CreateFontW(-MulDiv(px, d, 96), 0, 0, 0, f == BOLD ? 700 : 400, f == HEADI, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                       f == HEAD || f == HEADI ? L"PzTitulo" : L"PzTexto");
}
static void text(HDC dc, HFONT f, COLORREF c, RECT r, const str& s, UINT fl) {
    HGDIOBJ o = SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s.c_str(), -1, &r, fl | DT_NOPREFIX); SelectObject(dc, o);
}
static int textW(HDC dc, HFONT f, const str& s) {
    HGDIOBJ o = SelectObject(dc, f); SIZE z; GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z); SelectObject(dc, o);
    return z.cx;
}
static RECT rc(int x, int y, int w, int h) { return RECT{S(x), S(y), S(x + w), S(y + h)}; }
static void fill(HDC dc, RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }

static const int W = 960, H = 612, HEADER = 72, ROWS = 172, STRIP = 528, PX = 624;
static int tab = 0; // 0 Foto, 1 Opciones
static bool kbNav = false;
static HWND ctl(int id) { return GetDlgItem(hWnd, id); }
static void inval(int x, int y, int w, int h) { RECT r = rc(x, y, w, h); InvalidateRect(hWnd, &r, FALSE); }
static void repaintHero() { inval(0, HEADER, W + 400, ROWS - HEADER - 4); }

static void drawThumb(HDC dc, HBITMAP b, int bw, int bh, RECT box) {
    fill(dc, box, C_CTL);
    if (!b) return;
    int w = box.right - box.left, h = box.bottom - box.top;
    double k = std::min((double)w / bw, (double)h / bh);
    int dw = std::max(1, (int)(bw * k)), dh = std::max(1, (int)(bh * k));
    HDC m = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(m, b);
    SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchBlt(dc, box.left + (w - dw) / 2, box.top + (h - dh) / 2, dw, dh, m, 0, 0, bw, bh, SRCCOPY);
    SelectObject(m, o); DeleteDC(m);
}
static void paintHero(HDC dc) {
    UINT f = DT_SINGLELINE | DT_VCENTER;
    str m = capturing ? L"Esc para cancelar. Las letras y números necesitan Ctrl, Alt o Mayús." : heroMsg;
    text(dc, fSmall, (heroErr || !hkOk) && !capturing ? C_WARN : C_MUTED, rc(32, 84, 896, 20), m, f | DT_END_ELLIPSIS);
    auto parts = capturing ? comboParts(capMods, 0) : comboParts(cfg.mod, cfg.vk);
    if (capturing) parts.push_back(L"…");
    int x = S(32), y = S(110), h = S(42), limit = S(768);
    str pre = capturing ? L"Tecla nueva:" : hkOk ? L"Presiona" : L"No disponible:";
    RECT r{x, y, limit, y + h}; text(dc, fHead, C_TEXT, r, pre, f); x += textW(dc, fHead, pre) + S(12);
    for (size_t i = 0; i < parts.size(); i++) {
        if (i) { RECT q{x, y, x + S(26), y + h}; text(dc, fHead, C_MUTED, q, L"+", f | DT_CENTER); x += S(26); }
        int w = std::max(S(66), textW(dc, fHeadI, parts[i]) + S(36));
        RECT k{x, y, x + w, y + h};
        if (capturing) outlined(dc, k, (float)S(7), SLANT, C_OR, C_BG, S(2)); else shape(dc, k, (float)S(7), SLANT, C_ORTOP, C_OR);
        text(dc, fHeadI, capturing ? C_OR : C_ONOR, k, parts[i], f | DT_CENTER);
        x += w;
    }
    if (!capturing && hkOk) {
        x += S(12); str post = L"para sacar un pantallazo";
        if (x + textW(dc, fHead, post) > limit) post = L"para capturar";
        RECT q{x, y, limit, y + h}; text(dc, fHead, C_TEXT, q, post, f | DT_END_ELLIPSIS);
    }
}
static RECT cmpRow(int i) { return rc(PX + 10, 324 + i * 32, 284, 32); }
static void paintMain(HDC dc) {
    RECT cr; GetClientRect(hWnd, &cr); fill(dc, cr, C_BG);
    UINT f = DT_SINGLELINE | DT_VCENTER;
    HICON ic = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, S(36), S(36), LR_SHARED);
    DrawIconEx(dc, S(32), S(18), ic, S(36), S(36), 0, nullptr, DI_NORMAL);
    text(dc, fLogo, C_TEXT, rc(78, 14, 250, 44), L"PANTALLAZOS", f);
    int ln = std::max(1, S(1));
    fill(dc, RECT{0, S(HEADER), cr.right, S(HEADER) + ln}, C_LINE);
    paintHero(dc);
    if (tab == 0) {
        const wchar_t* lab[] = {L"Guardar en", L"Nombre", L"Pantalla", L"Formato", L"Calidad", L"Tamaño"};
        for (int i = 0; i < 6; i++) text(dc, fBody, C_TEXT, rc(32, ROWS + i * 54, 250, 40), lab[i], f);
        shape(dc, rc(150, ROWS, 326, 40), (float)S(7), 0, C_CTL, C_CTL);
        text(dc, fBody, C_TEXT, rc(164, ROWS, 300, 40), cfg.folder, f | DT_PATH_ELLIPSIS);
        shape(dc, rc(300, ROWS + 54, 300, 40), (float)S(7), 0, C_CTL, C_CTL);
    } else text(dc, fBody, C_TEXT, rc(32, ROWS, 250, 40), L"Esperar antes de sacarlo", f);
    // peso por foto
    outlined(dc, rc(PX, ROWS, 304, 98), (float)S(9), 0, C_LINE, C_CARD, ln);
    text(dc, fBold, C_TEXT, rc(PX + 20, ROWS + 12, 150, 26), L"Peso por foto", f);
    text(dc, fBold, estBytes ? C_TEXT : C_MUTED, rc(PX + 130, ROWS + 12, 154, 26), estBytes ? humanSize(estBytes) : L"Calculando…", f | DT_RIGHT);
    shape(dc, rc(PX + 20, ROWS + 47, 264, 7), S(3) + 0.5f, 0, C_TRACK, C_TRACK);
    ULONGLONG mx = 0; for (auto b : cmpBytes) mx = std::max(mx, b);
    if (estBytes && mx) {
        RECT b = rc(PX + 20, ROWS + 47, 264, 7); int full = b.right - b.left;
        b.right = b.left + std::max((int)S(8), (int)(full * std::min(1.0, (double)estBytes / mx)));
        shape(dc, b, S(3) + 0.5f, 0, C_OR, C_OR);
    }
    text(dc, fSmall, C_MUTED, rc(PX + 20, ROWS + 64, 264, 22), estW ? std::to_wstring(estW) + L" × " + std::to_wstring(estH) + L" px, según tu pantalla ahora" : L"", f);
    // comparacion
    outlined(dc, rc(PX, 282, 304, 214), (float)S(9), 0, C_LINE, C_CARD, ln);
    text(dc, fCard, C_TEXT, rc(PX + 20, 292, 264, 28), L"Elige según el peso", f);
    for (int i = 0; i < NCMP; i++) {
        RECT r = cmpRow(i); bool on = CMPQ[i] ? cfg.fmt == 1 && cfg.quality == CMPQ[i] : cfg.fmt == 0;
        if (on || cmpHot == i) shape(dc, r, (float)S(6), 0, on ? RGB(58, 32, 14) : C_CTL, on ? RGB(58, 32, 14) : C_CTL);
        RECT a = r; a.left += S(10); a.right -= S(10);
        text(dc, on ? fBold : fBody, on ? C_ORTOP : C_MUTED, a, CMPQ[i] ? L"JPG " + std::to_wstring(CMPQ[i]) + L"%" : L"PNG, imagen exacta", f);
        text(dc, fBold, on ? C_ORTOP : C_TEXT, a, cmpBytes[i] ? humanSize(cmpBytes[i]) : L"…", f | DT_RIGHT);
    }
    // barra inferior
    fill(dc, RECT{0, S(STRIP), cr.right, cr.bottom}, C_CARD);
    fill(dc, RECT{0, S(STRIP), cr.right, S(STRIP) + ln}, C_LINE);
    int tx = 32, tw = 400; str a, b; COLORREF ca = C_TEXT;
    if (last.ok) {
        drawThumb(dc, last.thumb, last.tw, last.th, rc(32, STRIP + 15, 96, 54)); tx = 142; tw = 264;
        a = fileName(last.path); b = std::to_wstring(last.w) + L" × " + std::to_wstring(last.h) + L" px, " + humanSize(last.bytes);
    } else if (!last.error.empty()) { a = L"No se guardó el pantallazo"; b = last.error; ca = C_ERR; tw = 450; }
    else { a = L"Aquí verás tu último pantallazo"; b = L"Los cambios de esta ventana se guardan solos."; tw = 450; }
    text(dc, fBold, ca, rc(tx, STRIP + 18, tw, 24), a, f | DT_END_ELLIPSIS);
    text(dc, fSmall, C_MUTED, rc(tx, STRIP + 43, tw, 22), b, f | DT_END_ELLIPSIS);
}

// ---------------------------------------------------------------- controles propios
enum Kind { K_BTN, K_PRIMARY, K_TAB, K_CHIP, K_STEP, K_TOGGLE, K_SLIDER };
struct Ctl {
    int id; Kind kind; str label; int page; RECT r; COLORREF bg;
    std::vector<str> items; int val = 0; str sub; bool alert = false;
    int hot = 0; bool down = false; HWND h = nullptr;
};
static std::vector<Ctl*> ctls;
static Ctl* get(int id) { for (auto c : ctls) if (c->id == id) return c; return nullptr; }
static void setVal(int id, int v) { Ctl* c = get(id); if (c && c->val != v) { c->val = v; InvalidateRect(c->h, nullptr, FALSE); } }
static void setLabel(int id, const str& s) { Ctl* c = get(id); c->label = s; SetWindowTextW(c->h, s.c_str()); InvalidateRect(c->h, nullptr, FALSE); }
static const int SMIN = 10, SMAX = 100;

static void paintCtl(Ctl* c, HDC dc, RECT r) {
    UINT f = DT_SINGLELINE | DT_VCENTER; int w = r.right, h = r.bottom;
    fill(dc, r, c->bg);
    bool foc = kbNav && GetFocus() == c->h; float rad = (float)S(7);
    if (c->kind == K_PRIMARY) {
        COLORREF a = c->hot ? RGB(255, 166, 104) : C_ORTOP, b = c->hot ? RGB(255, 136, 50) : C_OR; if (c->down) a = b = RGB(222, 98, 14);
        shape(dc, r, (float)S(9), SLANT, a, b); text(dc, fBig, C_ONOR, r, c->label, f | DT_CENTER);
    } else if (c->kind == K_BTN) {
        COLORREF b = c->down ? C_LINE : c->hot ? C_CTLHOT : C_CTL; shape(dc, r, rad, SLANT, b, b);
        text(dc, fBold, C_TEXT, r, c->label, f | DT_CENTER);
    } else if (c->kind == K_TAB) {
        bool on = tab == c->val; if (on) shape(dc, r, rad, SLANT, C_ORTOP, C_OR);
        text(dc, fTab, on ? C_ONOR : c->hot ? C_TEXT : C_MUTED, r, c->label, f | DT_CENTER);
    } else if (c->kind == K_CHIP) {
        COLORREF a = c->hot ? C_CTLHOT : C_CTL, b = a; if (c->alert) { a = C_ORTOP; b = C_OR; }
        shape(dc, r, rad, SLANT, a, b);
        RECT t{S(18), S(4), w - S(14), h / 2 + S(1)}, u{S(14), h / 2 - S(1), w - S(14), h - S(4)};
        text(dc, fChip, c->alert ? C_ONOR : C_TEXT, t, c->label, f); text(dc, fTiny, c->alert ? C_ONOR : C_MUTED, u, c->sub, f | DT_END_ELLIPSIS);
    } else if (c->kind == K_STEP) {
        shape(dc, r, rad, 0, C_CTL, C_CTL); int n = (int)c->items.size();
        chevron(dc, S(20), h / 2, S(4), false, c->val == 0 ? C_TRACK : c->hot == 1 ? C_OR : C_TEXT, S(3) / 2.f);
        chevron(dc, w - S(20), h / 2, S(4), true, c->val == n - 1 ? C_TRACK : c->hot == 2 ? C_OR : C_TEXT, S(3) / 2.f);
        RECT t{S(36), 0, w - S(36), h - S(8)}; text(dc, fBold, C_TEXT, t, c->items[c->val], f | DT_CENTER | DT_END_ELLIPSIS);
        int dw = S(15), g = S(4), x = (w - n * dw - (n - 1) * g) / 2;
        for (int i = 0; i < n; i++, x += dw + g) { COLORREF k = i == c->val ? C_OR : C_TRACK; shape(dc, RECT{x, h - S(9), x + dw, h - S(5)}, S(2) * 0.9f, 0, k, k); }
    } else if (c->kind == K_TOGGLE) {
        RECT t{0, 0, w - S(70), h}; text(dc, fBody, C_TEXT, t, c->label, f);
        int pw = S(54), ph = S(30), y = (h - ph) / 2, k = ph - S(8); RECT p{w - pw, y, w, y + ph}; COLORREF b = c->val ? C_OR : c->hot ? RGB(82, 73, 66) : C_TRACK;
        shape(dc, p, ph / 2.f, 0, b, b);
        int kx = c->val ? w - S(4) - k : w - pw + S(4); COLORREF kc = c->val ? C_ONOR : RGB(250, 250, 249);
        shape(dc, RECT{kx, y + S(4), kx + k, y + S(4) + k}, k / 2.f, 0, kc, kc);
    } else if (c->kind == K_SLIDER) {
        int k = S(22), x0 = k / 2, x1 = w - S(62) - k / 2, cy = h / 2, x = x0 + (x1 - x0) * (c->val - SMIN) / (SMAX - SMIN);
        shape(dc, RECT{x0 - S(4), cy - S(3), x1 + S(4), cy + S(3)}, (float)S(3), 0, C_TRACK, C_TRACK);
        shape(dc, RECT{x0 - S(4), cy - S(3), x + 1, cy + S(3)}, (float)S(3), 0, C_OR, C_OR);
        shape(dc, RECT{x - k / 2 - S(3), cy - k / 2 - S(3), x + k / 2 + S(3), cy + k / 2 + S(3)}, k / 2.f + S(3), 0, C_BG, C_BG);
        shape(dc, RECT{x - k / 2, cy - k / 2, x + k / 2, cy + k / 2}, k / 2.f, 0, RGB(250, 250, 249), RGB(250, 250, 249));
        text(dc, fBold, C_TEXT, RECT{w - S(58), 0, w, h}, std::to_wstring(c->val) + L"%", f | DT_RIGHT);
    }
    if (foc) { HBRUSH b = CreateSolidBrush(RGB(255, 255, 255)); RECT q = r; for (int i = 0; i < std::max(1, S(2)); i++) { FrameRect(dc, &q, b); InflateRect(&q, -1, -1); } DeleteObject(b); }
}
static void fire(Ctl* c) { SendMessageW(hWnd, WM_COMMAND, c->id, (LPARAM)c->h); }
static void change(Ctl* c, int v) {
    int hi = c->kind == K_SLIDER ? SMAX : (int)c->items.size() - 1, lo = c->kind == K_SLIDER ? SMIN : 0;
    v = std::max(lo, std::min(hi, v)); if (v == c->val) return;
    c->val = v; InvalidateRect(c->h, nullptr, FALSE); fire(c);
}
static void press(Ctl* c) {
    if (c->kind == K_TOGGLE) { c->val = !c->val; InvalidateRect(c->h, nullptr, FALSE); }
    fire(c);
}
static LRESULT CALLBACK ctlProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) { Ctl* c = (Ctl*)((CREATESTRUCTW*)l)->lpCreateParams; c->h = h; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)c); }
    Ctl* c = (Ctl*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!c) return DefWindowProcW(h, m, w, l);
    RECT r; GetClientRect(h, &r); int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    auto slide = [&] { int k = S(22), x0 = k / 2, x1 = r.right - S(62) - k / 2; change(c, SMIN + ((x - x0) * (SMAX - SMIN) + (x1 - x0) / 2) / std::max(1, x1 - x0)); };
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps), md = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ o = SelectObject(md, b);
            paintCtl(c, md, r); BitBlt(dc, 0, 0, r.right, r.bottom, md, 0, 0, SRCCOPY); SelectObject(md, o); DeleteObject(b); DeleteDC(md); EndPaint(h, &ps); return 0;
        }
        case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE;
        case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_GETDLGCODE: {
            LRESULT d = c->kind == K_STEP || c->kind == K_SLIDER ? DLGC_WANTARROWS : 0; MSG* q = (MSG*)l;
            if (q && q->message == WM_KEYDOWN && q->wParam == VK_RETURN) d |= DLGC_WANTMESSAGE;
            return d;
        }
        case WM_MOUSEMOVE: {
            if (c->kind == K_SLIDER && c->down) { slide(); return 0; }
            int n = c->kind == K_STEP ? (x < S(44) ? 1 : x > r.right - S(44) ? 2 : 3) : 1;
            if (!c->hot) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); }
            if (n != c->hot) { c->hot = n; InvalidateRect(h, nullptr, FALSE); }
            return 0;
        }
        case WM_MOUSELEAVE: c->hot = 0; InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
            kbNav = false; SetFocus(h); c->down = true; SetCapture(h);
            if (c->kind == K_SLIDER) slide();
            if (c->kind == K_STEP) { int n = (int)c->items.size(); if (x < S(44)) change(c, c->val - 1); else if (x > r.right - S(44)) change(c, c->val + 1); else change(c, (c->val + 1) % n); }
            InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_LBUTTONUP: {
            if (!c->down) return 0;
            c->down = false; ReleaseCapture(); InvalidateRect(h, nullptr, FALSE);
            if (c->kind != K_STEP && c->kind != K_SLIDER && PtInRect(&r, POINT{x, y})) press(c);
            return 0;
        }
        case WM_CAPTURECHANGED: if (c->down) { c->down = false; InvalidateRect(h, nullptr, FALSE); } return 0;
        case WM_MOUSEWHEEL: if (c->kind == K_SLIDER) change(c, c->val + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 5 : -5)); return 0;
        case WM_KEYDOWN:
            if (c->kind == K_STEP || c->kind == K_SLIDER) {
                int d = w == VK_LEFT || w == VK_DOWN ? -1 : w == VK_RIGHT || w == VK_UP ? 1 : w == VK_PRIOR ? 10 : w == VK_NEXT ? -10 : w == VK_HOME ? -999 : w == VK_END ? 999 : 0;
                if (d) change(c, c->val + d);
            } else if ((w == VK_SPACE || w == VK_RETURN) && !(l & (1 << 30))) press(c);
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- aviso flotante
static const int PW = 440, PHH = 92;
static ULONGLONG popStart = 0; static int popMs = 0, popDpi = 96; static POINT popPos;

static HBITMAP dib(int w, int h, DWORD** px) {
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    return CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, (void**)px, nullptr, 0);
}
static void drawPopup() {
    int d = popDpi; auto P = [&](int v) { return MulDiv(v, d, 96); };
    int w = P(PW), h = P(PHH); ULONGLONG t = GetTickCount64() - popStart;
    double a = std::min(1.0, t / 160.0), slide = 0, left = 1;
    if (popMs) { left = std::max(0.0, 1 - (double)t / popMs); double out = popMs - (double)t; if (out < 280) a = std::max(0.0, out / 280); }
    slide = t < 160 ? (1 - a) * (1 - a) * P(36) : popMs ? (1 - a) * P(20) : 0;
    DWORD *px, *mk; HBITMAP b = dib(w, h, &px), mb = dib(w, h, &mk); HDC dc = CreateCompatibleDC(nullptr), md = CreateCompatibleDC(nullptr);
    HGDIOBJ o = SelectObject(dc, b), mo = SelectObject(md, mb);
    RECT r{0, 0, w, h}; float k = 0.16f, rad = (float)P(10); COLORREF ac = pop.err ? C_ERR : C_OR;
    fill(dc, r, RGB(66, 58, 52)); RECT in = r; InflateRect(&in, -P(1), -P(1)); shape(dc, in, rad - 1, k, C_BG, C_BG);
    // franja de color a la izquierda, con el mismo corte diagonal
    Gdiplus::Region* clip; { Gdiplus::GraphicsPath cp; shapePath(cp, in, rad - 1, k); clip = new Gdiplus::Region(&cp); }
    {
        Gdiplus::Graphics g(dc); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g.SetClip(clip);
        Gdiplus::GraphicsPath s; float e = k * h; Gdiplus::PointF q[] = {{0, 0}, {e + P(9), 0}, {(float)P(9), (float)h}, {0, (float)h}}; s.AddPolygon(q, 4);
        Gdiplus::LinearGradientBrush br(Gdiplus::PointF(0, -1), Gdiplus::PointF(0, h + 1.f), gc(pop.err ? RGB(248, 113, 113) : C_ORTOP), gc(ac)); g.FillPath(&br, &s);
        if (popMs && left > 0) { Gdiplus::SolidBrush sb(gc(ac)); g.FillRectangle(&sb, 0.f, (float)h - P(4), (float)(w * left), (float)P(4)); }
    }
    delete clip;
    int x = P(34);
    if (pop.bmp) { drawThumb(dc, pop.bmp, pop.bw, pop.bh, RECT{x, P(18), x + P(96), P(72)}); x += P(110); }
    HFONT f1 = mkFont(15, HEADI, d), f2 = mkFont(13, TXT, d);
    text(dc, f1, C_TEXT, RECT{x, P(16), w - P(16), P(42)}, pop.title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    text(dc, f2, C_MUTED, RECT{x, P(43), w - P(24), P(80)}, pop.sub, DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    DeleteObject(f1); DeleteObject(f2); GdiFlush();
    fill(md, r, 0); shape(md, r, rad, k, RGB(255, 255, 255), RGB(255, 255, 255)); GdiFlush();
    for (int i = 0; i < w * h; i++) {
        DWORD al = mk[i] & 255, c = px[i];
        px[i] = al << 24 | ((c >> 16 & 255) * al / 255) << 16 | ((c >> 8 & 255) * al / 255) << 8 | (c & 255) * al / 255;
    }
    POINT pos{popPos.x + (LONG)slide, popPos.y}, zero{0, 0}; SIZE sz{w, h}; BLENDFUNCTION bf{AC_SRC_OVER, 0, (BYTE)(a * 255), AC_SRC_ALPHA};
    UpdateLayeredWindow(hPop, nullptr, &pos, &sz, dc, &zero, 0, &bf, ULW_ALPHA);
    SelectObject(dc, o); SelectObject(md, mo); DeleteDC(dc); DeleteDC(md); DeleteObject(b); DeleteObject(mb);
}
static void hidePopup() {
    KillTimer(hWnd, T_POP);
    if (IsWindowVisible(hPop)) { ShowWindow(hPop, SW_HIDE); DwmFlush(); DwmFlush(); }
}
static void tickPopup() { if (popMs && GetTickCount64() - popStart >= (ULONGLONG)popMs) hidePopup(); else drawPopup(); }
static void showPopup(HMONITOR mon, int ms) {
    if (!mon) { POINT p; GetCursorPos(&p); mon = MonitorFromPoint(p, MONITOR_DEFAULTTOPRIMARY); }
    MONITORINFO mi{sizeof mi};
    if (!GetMonitorInfoW(mon, &mi)) { mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY); GetMonitorInfoW(mon, &mi); }
    UINT dx = 96, dy = 96; GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy); popDpi = dx;
    int g = MulDiv(16, dx, 96); popPos = {mi.rcWork.right - MulDiv(PW, dx, 96) - g, mi.rcWork.bottom - MulDiv(PHH, dx, 96) - g};
    bool cont = IsWindowVisible(hPop) && !ms; // la cuenta regresiva no repite la entrada
    popStart = GetTickCount64() - (cont ? 1000 : 0); popMs = ms;
    drawPopup();
    SetWindowPos(hPop, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    drawPopup(); SetTimer(hWnd, T_POP, 16, nullptr);
}
static void openPath(const str& p) { ShellExecuteW(hWnd, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
static LRESULT CALLBACK popProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_LBUTTONUP: { str p = pop.open; hidePopup(); if (!p.empty()) openPath(p); return 0; }
        case WM_SETCURSOR: SetCursor(LoadCursor(nullptr, pop.open.empty() ? IDC_ARROW : IDC_HAND)); return TRUE;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------------------------------------------------------------- captura
static BOOL CALLBACK monRect(HMONITOR m, HDC, LPRECT, LPARAM l) {
    MONITORINFO mi{sizeof mi}; GetMonitorInfoW(m, &mi); UnionRect((RECT*)l, (RECT*)l, &mi.rcMonitor); return TRUE;
}
static void toClipboard(const Shot& s) {
    size_t row = (size_t)s.w * 4, n = sizeof(BITMAPINFOHEADER) + row * s.h;
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n); if (!g) return;
    BYTE* p = (BYTE*)GlobalLock(g);
    BITMAPINFOHEADER bh{sizeof(BITMAPINFOHEADER), s.w, s.h, 1, 32, BI_RGB, (DWORD)(row * s.h)};
    memcpy(p, &bh, sizeof bh); p += sizeof bh;
    for (int y = 0; y < s.h; y++) memcpy(p + row * y, s.px.data() + row * (s.h - 1 - y), row);
    GlobalUnlock(g);
    for (int i = 0; i < 5; i++) {
        if (OpenClipboard(hWnd)) {
            EmptyClipboard();
            if (!SetClipboardData(CF_DIB, g)) GlobalFree(g);
            CloseClipboard(); return;
        }
        Sleep(20);
    }
    GlobalFree(g);
}
static Shot* grab(int area, bool cursor) {
    POINT cur; GetCursorPos(&cur);
    HMONITOR mMouse = MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST), mMain = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    RECT r{};
    Shot* s = new Shot; s->c = cfg; s->mon = area == 1 ? mMain : mMouse;
    GetLocalTime(&s->t);
    if (area == 0) EnumDisplayMonitors(nullptr, nullptr, monRect, (LPARAM)&r);
    else monRect(s->mon, nullptr, nullptr, (LPARAM)&r);
    s->w = r.right - r.left; s->h = r.bottom - r.top;
    HDC sd = GetDC(nullptr), dc = CreateCompatibleDC(sd);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), s->w, -s->h, 1, 32, BI_RGB};
    void* bits = nullptr; HBITMAP b = CreateDIBSection(sd, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (b) {
        HGDIOBJ o = SelectObject(dc, b);
        RECT all{0, 0, s->w, s->h}; FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
        bool ok = BitBlt(dc, 0, 0, s->w, s->h, sd, r.left, r.top, SRCCOPY);
        if (ok && cursor) {
            CURSORINFO ci{sizeof ci}; ICONINFO ii;
            if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && GetIconInfo(ci.hCursor, &ii)) {
                DrawIconEx(dc, ci.ptScreenPos.x - r.left - (int)ii.xHotspot, ci.ptScreenPos.y - r.top - (int)ii.yHotspot, ci.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
                if (ii.hbmMask) DeleteObject(ii.hbmMask);
                if (ii.hbmColor) DeleteObject(ii.hbmColor);
            }
        }
        GdiFlush();
        if (ok) s->px.assign((BYTE*)bits, (BYTE*)bits + (size_t)s->w * 4 * s->h);
        SelectObject(dc, o); DeleteObject(b);
    }
    DeleteDC(dc); ReleaseDC(nullptr, sd);
    return s; // px vacio si fallo
}
static void runEstimate() {
    if (!IsWindowVisible(hWnd) || IsIconic(hWnd)) return;
    bool fresh = !sample || sampleArea != cfg.area;
    if (fresh) { sample.reset(grab(cfg.area, false)); sampleArea = cfg.area; }
    if (fresh || tblSize != cfg.size) { tblGen++; tblSize = cfg.size; for (auto& b : cmpBytes) b = 0; }
    if (sample->px.empty()) { sample.reset(); return; }
    { std::lock_guard<std::mutex> l(eMx); job.s = sample; job.c = cfg; job.gen = ++estGen; job.tbl = tblGen; }
    eCv.notify_one();
}
static void takeNow() {
    hidePopup();
    Shot* s = grab(cfg.area, cfg.cursor);
    if (reshow) { reshow = false; ShowWindow(hWnd, SW_SHOWNA); SetForegroundWindow(hWnd); }
    if (s->px.empty()) {
        Result* e = new Result; e->error = L"Windows no permitió copiar la pantalla. Inténtalo de nuevo."; e->mon = s->mon;
        delete s; PostMessageW(hWnd, WM_SAVED, 0, (LPARAM)e); return;
    }
    if (cfg.sound) PlaySoundW(MAKEINTRESOURCEW(IDR_CLICK), hInst, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
    if (cfg.clip) toClipboard(*s);
    { std::lock_guard<std::mutex> l(qMx); queue_.push_back(s); }
    qCv.notify_one();
}
static void showCount() {
    pop = Popup(); pop.title = L"PANTALLAZO EN " + std::to_wstring(countdown); pop.sub = L"Prepara la pantalla.";
    showPopup(nullptr, 0);
}
static bool shotPending = false;
static void requestShot(bool fromUi) {
    if (countdown || shotPending || capturing) return;
    if (fromUi && IsWindowVisible(hWnd) && !IsIconic(hWnd)) { reshow = true; ShowWindow(hWnd, SW_HIDE); }
    if (DELAYS[cfg.delay]) { countdown = DELAYS[cfg.delay]; showCount(); SetTimer(hWnd, T_DELAY, 1000, nullptr); }
    else if (fromUi) { shotPending = true; SetTimer(hWnd, T_SHOT, 300, nullptr); } // tiempo para que se oculte la ventana o el menu
    else takeNow();
}

// ---------------------------------------------------------------- bandeja y tecla
static void trayTip() {
    NOTIFYICONDATAW n{sizeof n}; n.hWnd = hWnd; n.uID = 1; n.uFlags = NIF_TIP | NIF_SHOWTIP;
    str t = str(APP) + (hkOk ? L": presiona " + comboText(cfg.mod, cfg.vk) : L": elige una tecla");
    lstrcpynW(n.szTip, t.c_str(), 128); Shell_NotifyIconW(NIM_MODIFY, &n);
}
static void trayAdd() {
    NOTIFYICONDATAW n{sizeof n}; n.hWnd = hWnd; n.uID = 1; n.uFlags = NIF_ICON | NIF_MESSAGE;
    n.uCallbackMessage = WM_TRAY;
    n.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    Shell_NotifyIconW(NIM_ADD, &n); trayTip();
}
static str busyMsg(UINT mod, UINT vk) {
    if (vk == VK_SNAPSHOT) return L"Windows ya usa " + comboText(mod, vk) + L" para Recortes. Elige otra, o apágalo en Configuración > Accesibilidad > Teclado.";
    return comboText(mod, vk) + L" ya la usa otro programa. Elige otra con «Cambiar tecla».";
}
static void okMsg() { heroErr = false; heroMsg = L"Funciona aunque esta ventana esté cerrada."; if (!cfg.bg) heroMsg = L"Funciona mientras esta ventana esté abierta o minimizada."; }
static void applyHotkey() {
    UnregisterHotKey(hWnd, HK_MAIN);
    hkOk = RegisterHotKey(hWnd, HK_MAIN, cfg.mod | MOD_NOREPEAT, cfg.vk);
    if (hkOk) okMsg(); else { heroErr = true; heroMsg = busyMsg(cfg.mod, cfg.vk); }
    trayTip();
}
static void endCapture() {
    capturing = false;
    for (int i = 0; i < 8; i++) UnregisterHotKey(hWnd, HK_PRT + i);
    setLabel(ID_KEY, L"Cambiar tecla");
}
static void startCapture() {
    UnregisterHotKey(hWnd, HK_MAIN);
    for (int i = 0; i < 8; i++) RegisterHotKey(hWnd, HK_PRT + i, i | MOD_NOREPEAT, VK_SNAPSHOT); // ImprPant no siempre llega como tecla normal
    capturing = true; capMods = 0;
    setLabel(ID_KEY, L"Cancelar"); SetFocus(hWnd); repaintHero();
}
static void cancelCapture() { if (!capturing) return; endCapture(); applyHotkey(); repaintHero(); }
static UINT curMods() {
    return (GetKeyState(VK_CONTROL) < 0 ? MOD_CONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0) | (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0);
}
static void chooseKey(UINT mod, UINT vk) {
    if (vk == VK_CANCEL) vk = VK_PAUSE;
    if (!(mod & (MOD_CONTROL | MOD_ALT)) && !aloneOk(vk)) {
        if (!(mod & MOD_SHIFT) || (vk >= 'A' && vk <= 'Z')) return; // sola impediria escribir
    }
    endCapture();
    UINT om = cfg.mod, ov = cfg.vk; cfg.mod = mod; cfg.vk = vk;
    applyHotkey();
    if (hkOk) { saveCfg(); heroMsg = L"Listo, la tecla quedó cambiada. " + heroMsg; }
    else { cfg.mod = om; cfg.vk = ov; applyHotkey(); heroErr = true; heroMsg = busyMsg(mod, vk); }
    repaintHero();
}
static bool captureMsg(const MSG& m) {
    if (!capturing) return false;
    if (m.message == WM_CHAR || m.message == WM_SYSCHAR || m.message == WM_DEADCHAR || m.message == WM_SYSDEADCHAR) return true;
    bool dn = m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN, up = m.message == WM_KEYUP || m.message == WM_SYSKEYUP;
    if (!dn && !up) return false;
    UINT vk = (UINT)m.wParam;
    if (vk == VK_CONTROL || vk == VK_MENU || vk == VK_SHIFT) { capMods = curMods(); repaintHero(); return true; }
    if (vk == VK_LWIN || vk == VK_RWIN || vk == VK_PROCESSKEY || vk == VK_PACKET || vk == VK_CAPITAL || vk == VK_NUMLOCK) return true;
    if (up && vk != VK_SNAPSHOT) return true;
    if (vk == VK_ESCAPE) { cancelCapture(); return true; }
    chooseKey(curMods(), vk);
    return true;
}

// ---------------------------------------------------------------- actualizaciones desde GitHub
#ifndef UPD_API
#define UPD_API L"https://github.com/matiasdelbulla/Pantallazos/releases/latest/download/version.json" // sin limite de consultas, a diferencia de la API
#define UPD_PREFIX "https://github.com/matiasdelbulla/Pantallazos/releases/download/"
#endif
static const char* UPD_ASSET = "Instalar-Pantallazos.exe";
enum { U_IDLE, U_CHECK, U_NONE, U_DOWN, U_READY, U_ERR };
struct Upd { int st = U_IDLE; str ver, path; std::string sha; int pct = 0; bool manual = false; };
static Upd upd;
static std::mutex uMx;
static std::condition_variable uCv;
static bool uStop = false, uNow = false;
static std::atomic<bool> uAuto{true};

static bool httpGet(const wchar_t* url, std::string& out, DWORD& status, size_t maxBytes, const std::function<void(int)>& prog) {
    wchar_t host[256], path[4096]; URL_COMPONENTS u{sizeof u}; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 4096;
    if (!WinHttpCrackUrl(url, 0, 0, &u)) return false;
    bool ok = false; status = 0; out.clear();
    HINTERNET s = WinHttpOpen(L"Pantallazos/" TEXT(VER_STR), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!s) s = WinHttpOpen(L"Pantallazos/" TEXT(VER_STR), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!s) return false;
    WinHttpSetTimeouts(s, 10000, 10000, 15000, 20000);
    HINTERNET c = WinHttpConnect(s, host, u.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (r && WinHttpSendRequest(r, L"Accept: */*\r\nCache-Control: no-cache\r\n", (DWORD)-1, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        DWORD n = sizeof status, len = 0, ln = sizeof len;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &n, nullptr);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &len, &ln, nullptr);
        std::vector<char> b(65536); DWORD got = 0; ok = true;
        while ((ok = WinHttpReadData(r, b.data(), (DWORD)b.size(), &got)) && got) {
            out.append(b.data(), got); if (out.size() > maxBytes || uStop) { ok = false; break; }
            if (prog && len) prog((int)(out.size() * 100ull / len));
        }
        if (len && out.size() != len) ok = false;
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return ok;
}
static std::string sha256(const std::string& d) {
    BYTE h[32]; BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE x = nullptr; std::string r;
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 && BCryptCreateHash(a, &x, nullptr, 0, nullptr, 0, 0) == 0 &&
        BCryptHashData(x, (PUCHAR)d.data(), (ULONG)d.size(), 0) == 0 && BCryptFinishHash(x, h, 32, 0) == 0)
        for (BYTE b : h) { char t[3]; sprintf(t, "%02x", b); r += t; }
    if (x) BCryptDestroyHash(x);
    if (a) BCryptCloseAlgorithmProvider(a, 0);
    return r;
}
static bool readFile(const str& p, std::string& out) {
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
    out.resize(GetFileSize(f, nullptr)); DWORD n = 0; bool ok = ReadFile(f, &out[0], (DWORD)out.size(), &n, nullptr) && n == out.size(); CloseHandle(f); return ok;
}
static std::string jstr(const std::string& j, const char* key, size_t from) { // valor de texto que sigue a "key":
    std::string k = std::string("\"") + key + "\""; size_t p = j.find(k, from); if (p == std::string::npos) return "";
    p = j.find_first_not_of(" \t\r\n:", p + k.size()); if (p == std::string::npos || j[p] != '"') return "";
    size_t e = j.find('"', p + 1); return e == std::string::npos ? "" : j.substr(p + 1, e - p - 1);
}
static bool parseVer(const std::string& s, int v[3]) {
    v[0] = v[1] = v[2] = 0; if (s.empty() || s.find_first_not_of("0123456789.") != std::string::npos || s.size() > 20) return false;
    return sscanf(s.c_str(), "%d.%d.%d", v, v + 1, v + 2) >= 2;
}
static bool newer(const std::string& a, const char* b) {
    int x[3], y[3]; if (!parseVer(a, x) || !parseVer(b, y)) return false;
    return std::lexicographical_compare(y, y + 3, x, x + 3);
}
static void postUpd(const Upd& u) { Upd* p = new Upd(u); if (!PostMessageW(hWnd, WM_UPD, 0, (LPARAM)p)) delete p; }
static str updDir() { return knownFolder(FOLDERID_LocalAppData) + L"\\Pantallazos\\actualizacion"; }

static void checkUpdate(bool manual) {
    Upd u; u.manual = manual; u.st = U_CHECK; postUpd(u);
    std::string j, exe; DWORD st = 0; bool ok = httpGet(UPD_API, j, st, 4 << 20, nullptr);
    if (ok && st == 404) { u.st = U_NONE; postUpd(u); return; }
    if (!ok || st != 200) { u.st = U_ERR; postUpd(u); return; }
    std::string tag = jstr(j, "tag_name", 0); if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) tag.erase(0, 1);
    if (!newer(tag, VER_STR)) { u.st = U_NONE; postUpd(u); return; }
    size_t a = j.find("\"assets\"");
    while (a != std::string::npos && (a = j.find("\"name\"", a)) != std::string::npos && jstr(j, "name", a) != UPD_ASSET) a += 6;
    std::string url = a == std::string::npos ? "" : jstr(j, "browser_download_url", a), dg = a == std::string::npos ? "" : jstr(j, "digest", a);
    // Solo se acepta el archivo de este repositorio y con su huella SHA-256 publicada
    if (url.compare(0, strlen(UPD_PREFIX), UPD_PREFIX) || dg.compare(0, 7, "sha256:") || dg.size() != 71) { u.st = U_ERR; postUpd(u); return; }
    u.sha = dg.substr(7); u.ver = str(tag.begin(), tag.end());
    str dir = updDir(); SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); u.path = dir + L"\\Instalar-Pantallazos-" + u.ver + L".exe";
    if (!readFile(u.path, exe) || sha256(exe) != u.sha) {
        u.st = U_DOWN; postUpd(u); int lastPct = 0;
        ok = httpGet(str(url.begin(), url.end()).c_str(), exe, st, 64 << 20, [&](int p) { if (p >= lastPct + 5) { lastPct = u.pct = p; postUpd(u); } });
        if (!ok || st != 200 || sha256(exe) != u.sha) { u.st = U_ERR; postUpd(u); return; }
        str tmp = u.path + L".tmp"; DWORD n = 0;
        HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        ok = f != INVALID_HANDLE_VALUE && WriteFile(f, exe.data(), (DWORD)exe.size(), &n, nullptr) && n == exe.size();
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!ok || !MoveFileExW(tmp.c_str(), u.path.c_str(), MOVEFILE_REPLACE_EXISTING)) { u.st = U_ERR; postUpd(u); return; }
    }
    u.st = U_READY; postUpd(u);
}
static void cleanUpdates() { // borra instaladores ya usados
    WIN32_FIND_DATAW fd; str d = updDir(); HANDLE h = FindFirstFileW((d + L"\\Instalar-Pantallazos-*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do DeleteFileW((d + L"\\" + fd.cFileName).c_str()); while (FindNextFileW(h, &fd));
    FindClose(h);
}
static void updater() {
    auto wait = std::chrono::seconds(5); // primera revision poco despues de abrir, luego cada 6 horas
    for (;;) {
        bool man;
        {
            std::unique_lock<std::mutex> l(uMx); uCv.wait_for(l, wait, [] { return uStop || uNow; });
            if (uStop) return;
            man = uNow; uNow = false;
        }
        if (man || uAuto) checkUpdate(man);
        wait = std::chrono::hours(6);
    }
}

// ---------------------------------------------------------------- ventana principal
static void add(Kind k, int id, const wchar_t* t, int page, int x, int y, int w, int h, int val = 0, std::vector<str> items = {}, COLORREF bg = C_BG) {
    Ctl* c = new Ctl; c->kind = k; c->id = id; c->label = t; c->page = page; c->r = RECT{x, y, w, h}; c->val = val; c->items = items; c->bg = bg; ctls.push_back(c);
    CreateWindowExW(0, L"PzControl", t, WS_CHILD | WS_TABSTOP, 0, 0, 0, 0, hWnd, (HMENU)(INT_PTR)id, hInst, c);
}
static void setTab(int t) {
    tab = t;
    for (auto c : ctls) ShowWindow(c->h, (c->page < 0 || c->page == t) && (c->id != ID_VIEW || last.ok) ? SW_SHOW : SW_HIDE);
    ShowWindow(ctl(ID_PREFIX), t == 0 ? SW_SHOW : SW_HIDE);
    InvalidateRect(hWnd, nullptr, FALSE); InvalidateRect(ctl(ID_TAB0), nullptr, FALSE); InvalidateRect(ctl(ID_TAB1), nullptr, FALSE);
}
static void chip(const str& sub, bool alert = false, const str& label = L"VERSIÓN " TEXT(VER_STR)) {
    Ctl* c = get(ID_CHIP); c->label = label; c->sub = sub; c->alert = alert; SetWindowTextW(c->h, (label + L", " + sub).c_str()); InvalidateRect(c->h, nullptr, FALSE);
}
static void create() {
    add(K_TAB, ID_TAB0, L"FOTO", -1, 358, 17, 106, 38, 0); add(K_TAB, ID_TAB1, L"OPCIONES", -1, 472, 17, 158, 38, 1);
    add(K_CHIP, ID_CHIP, L"", -1, 716, 13, 212, 46);
    add(K_BTN, ID_KEY, L"Cambiar tecla", -1, 780, 110, 148, 42);
    add(K_BTN, ID_BROWSE, L"Cambiar", 0, 486, ROWS, 114, 40);
    CreateWindowExW(0, L"EDIT", cfg.prefix.c_str(), WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, hWnd, (HMENU)ID_PREFIX, hInst, nullptr);
    SendMessageW(ctl(ID_PREFIX), EM_LIMITTEXT, 60, 0);
    add(K_STEP, ID_AREA, L"Pantalla", 0, 300, ROWS + 108, 300, 40, cfg.area, {L"Todas las pantallas", L"Solo la principal", L"Donde está el mouse"});
    add(K_STEP, ID_FMT, L"Formato", 0, 300, ROWS + 162, 300, 40, cfg.fmt, {L"PNG, imagen exacta", L"JPG, calidad ajustable"});
    add(K_SLIDER, ID_QUAL, L"Calidad", 0, 300, ROWS + 216, 300, 40, cfg.fmt ? cfg.quality : 100);
    add(K_STEP, ID_SIZE, L"Tamaño", 0, 300, ROWS + 270, 300, 40, cfg.size, {L"Original (100%)", L"Mediano (75%)", L"Pequeño (50%)"});
    add(K_STEP, ID_DELAY, L"Esperar antes de sacarlo", 1, 300, ROWS, 300, 40, cfg.delay, {L"Al instante", L"3 segundos", L"5 segundos", L"10 segundos"});
    struct { int id; const wchar_t* t; bool v; } g[] = {{ID_NOTIFY, L"Mostrar un aviso con la foto", cfg.notify}, {ID_SOUND, L"Reproducir un sonido", cfg.sound},
        {ID_CLIP, L"Copiarlo también para pegar con Ctrl+V", cfg.clip}, {ID_CURSOR, L"Incluir el puntero del mouse", cfg.cursor}, {ID_AUTO, L"Abrir al iniciar Windows", autoStart()},
        {ID_BG, L"Seguir funcionando al cerrar la ventana", cfg.bg}, {ID_UPD, L"Actualizar el programa automáticamente", cfg.autoUpd}};
    int y = ROWS + 46; for (auto& i : g) { add(K_TOGGLE, i.id, i.t, 1, 32, y, 568, 40, i.v); y += 43; }
    add(K_BTN, ID_VIEW, L"Ver", -1, 414, STRIP + 21, 76, 42, 0, {}, C_CARD); add(K_BTN, ID_OPEN, L"Abrir carpeta", -1, 496, STRIP + 21, 146, 42, 0, {}, C_CARD);
    add(K_PRIMARY, ID_SHOT, L"SACAR PANTALLAZO", -1, 652, STRIP + 14, 276, 56, 0, {}, C_CARD);
    chip(L"Buscar actualizaciones");
}
static void layout() {
    struct { HFONT* f; int px; Face k; } fs[] = {{&fBody, 15, TXT}, {&fBold, 14, BOLD}, {&fSmall, 13, TXT}, {&fTiny, 12, TXT}, {&fHead, 22, HEAD}, {&fHeadI, 21, HEADI},
        {&fLogo, 25, HEADI}, {&fTab, 17, HEADI}, {&fBig, 17, HEADI}, {&fChip, 13, HEADI}, {&fCard, 16, HEAD}};
    for (auto& i : fs) { if (*i.f) DeleteObject(*i.f); *i.f = mkFont(i.px, i.k, dpi); }
    for (auto c : ctls) MoveWindow(c->h, S(c->r.left), S(c->r.top), S(c->r.right), S(c->r.bottom), TRUE);
    SendMessageW(ctl(ID_PREFIX), WM_SETFONT, (WPARAM)fBody, TRUE);
    HDC dc = GetDC(hWnd); HGDIOBJ o = SelectObject(dc, fBody); TEXTMETRICW tm; GetTextMetricsW(dc, &tm); SelectObject(dc, o); ReleaseDC(hWnd, dc);
    int h = tm.tmHeight + 2; MoveWindow(ctl(ID_PREFIX), S(314), S(ROWS + 54) + (S(40) - h) / 2, S(274), h, TRUE);
}
static const DWORD ST = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
// Ajusta la escala si la ventana no cabe en la pantalla y deja el tamaño exacto en sz
static int fitDpi(const RECT& work, int d, SIZE& sz) {
    RECT f{}; AdjustWindowRectExForDpi(&f, ST, FALSE, WS_EX_CONTROLPARENT, d);
    int fw = f.right - f.left, fh = f.bottom - f.top;
    int e = std::min({d, (int)(work.bottom - work.top - fh) * 96 / H, (int)(work.right - work.left - fw) * 96 / W});
    e = std::max(e, 72);
    sz.cx = MulDiv(W, e, 96) + fw; sz.cy = MulDiv(H, e, 96) + fh;
    return e;
}
static void pickFolder() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&d))) return;
    DWORD o; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    d->SetTitle(L"Elige dónde guardar los pantallazos"); d->SetOkButtonLabel(L"Guardar aquí");
    IShellItem* it = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(cfg.folder.c_str(), nullptr, IID_IShellItem, (void**)&it))) { d->SetFolder(it); it->Release(); it = nullptr; }
    if (SUCCEEDED(d->Show(hWnd)) && SUCCEEDED(d->GetResult(&it))) {
        PWSTR p = nullptr;
        if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { cfg.folder = p; saveCfg(); inval(150, ROWS, 330, 40); }
        CoTaskMemFree(p); it->Release();
    }
    d->Release();
}
static void openFolder() { SHCreateDirectoryExW(nullptr, cfg.folder.c_str(), nullptr); openPath(cfg.folder); }
static void showMain() { ShowWindow(hWnd, IsIconic(hWnd) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(hWnd); }
static void trayMenu() {
    HMENU m = CreatePopupMenu(); str s = L"Sacar pantallazo"; if (hkOk) s += L"\t" + comboText(cfg.mod, cfg.vk);
    AppendMenuW(m, 0, IDM_SHOT, s.c_str()); AppendMenuW(m, 0, IDM_FOLDER, L"Abrir carpeta");
    AppendMenuW(m, 0, IDM_CONFIG, L"Configuración"); AppendMenuW(m, 0, IDM_UPD, L"Buscar actualizaciones"); AppendMenuW(m, MF_SEPARATOR, 0, nullptr); AppendMenuW(m, 0, IDM_EXIT, L"Salir");
    SetMenuDefaultItem(m, IDM_CONFIG, FALSE);
    POINT p; GetCursorPos(&p); SetForegroundWindow(hWnd);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, hWnd, nullptr); PostMessageW(hWnd, WM_NULL, 0, 0); DestroyMenu(m);
}
static void toast(const str& t, const str& s, int ms, bool err = false) { pop = Popup(); pop.title = t; pop.sub = s; pop.err = err; showPopup(nullptr, ms); }

static bool visible() { return IsWindowVisible(hWnd) && !IsIconic(hWnd); }
static void searchUpdate() { { std::lock_guard<std::mutex> l(uMx); uNow = true; } uCv.notify_one(); }
// Instala la version descargada: el instalador cierra el programa, lo reemplaza y lo vuelve a abrir
static bool applyUpdate(bool reopen) {
    if (upd.st != U_READY || capturing || countdown || shotPending) return false;
    std::string exe; if (!readFile(upd.path, exe) || sha256(exe) != upd.sha) { upd = Upd(); chip(L"Buscar actualizaciones"); return false; }
    iniSet(L"ActVersion", upd.ver); iniSet(L"ActIntentos", std::to_wstring(iniInt(L"ActIntentos", 0, 0, 99) + 1));
    str cmd = L"\"" + upd.path + L"\" /S /UPDATE" + (reopen ? L" /ABRIR" : L"");
    STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi;
    if (!CreateProcessW(upd.path.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { chip(L"No se pudo instalar"); return false; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); DestroyWindow(hWnd); return true;
}
static bool canAuto() { // no insiste si una version ya fallo dos veces
    wchar_t b[64]; GetPrivateProfileStringW(L"Pantallazos", L"ActVersion", L"", b, 64, iniPath.c_str());
    if (upd.ver != b) { iniSet(L"ActVersion", upd.ver); iniSet(L"ActIntentos", L"0"); }
    return cfg.autoUpd && iniInt(L"ActIntentos", 0, 0, 99) < 2;
}
static void onUpd(const Upd& n) {
    if (upd.st == U_READY && n.st == U_CHECK) return;
    if (upd.st == U_READY && (n.st == U_NONE || n.st == U_ERR)) return;
    upd = n;
    switch (n.st) {
        case U_CHECK: chip(L"Buscando…"); break;
        case U_NONE: chip(L"Tienes la última versión"); if (n.manual && !visible()) toast(L"YA ESTÁ AL DÍA", L"Tienes la última versión, la " TEXT(VER_STR) L".", 3500); break;
        case U_ERR: chip(n.manual ? L"No se pudo, reintenta" : L"Buscar actualizaciones"); if (n.manual && !visible()) toast(L"NO SE PUDO ACTUALIZAR", L"Revisa tu conexión e inténtalo de nuevo.", 5000, true); break;
        case U_DOWN: chip(L"Descargando " + n.ver + L", " + std::to_wstring(n.pct) + L"%"); break;
        case U_READY:
            chip(L"Clic para instalar", true, L"VERSIÓN " + n.ver);
            if (!visible() && (n.manual || canAuto())) applyUpdate(false);
            break;
    }
}
static void pickCmp(int i) {
    cfg.fmt = CMPQ[i] ? 1 : 0; if (CMPQ[i]) cfg.quality = CMPQ[i];
    saveCfg(); setVal(ID_FMT, cfg.fmt); setVal(ID_QUAL, cfg.fmt ? cfg.quality : 100); inval(PX, ROWS, 304, 330); askEstimate();
}

static LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (msgTaskbar && m == msgTaskbar) { trayAdd(); return 0; }
    switch (m) {
        case WM_CREATE: hWnd = h; dpi = GetDpiForWindow(h); create(); layout(); setTab(0); return 0;
        case WM_DPICHANGED: {
            RECT* r = (RECT*)l; MONITORINFO mi{sizeof mi}; SIZE z;
            GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi);
            dpi = fitDpi(mi.rcWork, HIWORD(w), z);
            SetWindowPos(h, nullptr, r->left, r->top, z.cx, z.cy, SWP_NOZORDER | SWP_NOACTIVATE);
            layout(); InvalidateRect(h, nullptr, TRUE); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
            HDC md = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ o = SelectObject(md, b);
            paintMain(md); BitBlt(dc, 0, 0, r.right, r.bottom, md, 0, 0, SRCCOPY);
            SelectObject(md, o); DeleteObject(b); DeleteDC(md); EndPaint(h, &ps); return 0;
        }
        case WM_CTLCOLOREDIT: SetBkColor((HDC)w, C_CTL); SetTextColor((HDC)w, C_TEXT); return (LRESULT)brCtl;
        case WM_HOTKEY:
            if (w == HK_MAIN) requestShot(false);
            else if (w >= HK_PRT && capturing) chooseKey((UINT)w - HK_PRT, VK_SNAPSHOT);
            return 0;
        case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { cancelCapture(); lastFocus = GetFocus(); } else if (lastFocus) { SetFocus(lastFocus); return 0; } break;
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: {
            POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)}; int n = -1;
            for (int i = 0; i < NCMP; i++) { RECT r = cmpRow(i); if (PtInRect(&r, p)) n = i; }
            if (m == WM_LBUTTONDOWN) { SetFocus(h); if (n >= 0) pickCmp(n); return 0; }
            if (n != cmpHot) { cmpHot = n; inval(PX, 320, 304, 168); TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; TrackMouseEvent(&t); }
            return 0;
        }
        case WM_MOUSELEAVE: if (cmpHot >= 0) { cmpHot = -1; inval(PX, 320, 304, 168); } return 0;
        case WM_SETCURSOR: if ((HWND)w == h && LOWORD(l) == HTCLIENT && cmpHot >= 0) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; } break;
        case WM_COMMAND: {
            int id = LOWORD(w), n = HIWORD(w); Ctl* c = l ? get(id) : nullptr; int v = c ? c->val : 0;
            switch (id) {
                case ID_TAB0: setTab(0); break;
                case ID_TAB1: setTab(1); break;
                case ID_CHIP: if (upd.st == U_READY) applyUpdate(true); else if (upd.st != U_CHECK && upd.st != U_DOWN) searchUpdate(); break;
                case IDM_UPD: if (upd.st == U_READY) applyUpdate(visible()); else searchUpdate(); break;
                case ID_SHOT: cancelCapture(); requestShot(true); break;
                case ID_KEY: if (capturing) cancelCapture(); else startCapture(); break;
                case ID_BROWSE: pickFolder(); break;
                case ID_OPEN: case IDM_FOLDER: openFolder(); break;
                case ID_VIEW: if (last.ok) openPath(last.path); break;
                case ID_AREA: cfg.area = v; saveCfg(); askEstimate(); break;
                case ID_FMT: cfg.fmt = v; saveCfg(); setVal(ID_QUAL, v ? cfg.quality : 100); inval(PX, ROWS, 304, 330); askEstimate(); break;
                case ID_QUAL:
                    if (cfg.fmt == 0 && v == 100) break;
                    cfg.fmt = 1; cfg.quality = v; setVal(ID_FMT, 1); saveCfg(); inval(PX, ROWS, 304, 330); askEstimate(); break; // PNG no tiene calidad: se pasa a JPG
                case ID_SIZE: cfg.size = v; saveCfg(); askEstimate(); break;
                case ID_DELAY: cfg.delay = v; saveCfg(); break;
                case ID_PREFIX:
                    if (n == EN_CHANGE) { wchar_t b[128]; GetWindowTextW((HWND)l, b, 128); cfg.prefix = cleanPrefix(b); saveCfg(); }
                    if (n == EN_KILLFOCUS) SetWindowTextW((HWND)l, cfg.prefix.c_str());
                    break;
                case ID_NOTIFY: cfg.notify = v; saveCfg(); break;
                case ID_SOUND: cfg.sound = v; saveCfg(); break;
                case ID_CLIP: cfg.clip = v; saveCfg(); break;
                case ID_CURSOR: cfg.cursor = v; saveCfg(); break;
                case ID_AUTO: setAutoStart(v); break;
                case ID_BG: cfg.bg = v; saveCfg(); if (hkOk) okMsg(); repaintHero(); break;
                case ID_UPD: cfg.autoUpd = v; uAuto = v; saveCfg(); break;
                case IDM_SHOT: requestShot(true); break;
                case IDM_CONFIG: showMain(); break;
                case IDM_EXIT: DestroyWindow(h); break;
            }
            return 0;
        }
        case WM_TIMER:
            if (w == T_DELAY) {
                if (--countdown > 0) showCount(); else { KillTimer(h, T_DELAY); takeNow(); }
            } else if (w == T_SHOT) { KillTimer(h, T_SHOT); shotPending = false; takeNow(); }
            else if (w == T_POP) tickPopup();
            else if (w == T_EST) { KillTimer(h, T_EST); runEstimate(); }
            return 0;
        case WM_SAVED: {
            Result* r = (Result*)l;
            if (last.thumb) DeleteObject(last.thumb);
            last = *r;
            ShowWindow(ctl(ID_VIEW), r->ok ? SW_SHOW : SW_HIDE);
            inval(0, STRIP, W + 400, H - STRIP + 100);
            if ((r->notify || !r->ok) && !countdown) {
                pop = Popup(); pop.err = !r->ok;
                if (r->ok) { pop.title = L"PANTALLAZO GUARDADO"; pop.sub = fileName(r->path); pop.bmp = last.thumb; pop.bw = r->tw; pop.bh = r->th; pop.open = r->path; }
                else { pop.title = L"NO SE GUARDÓ EL PANTALLAZO"; pop.sub = r->error; }
                showPopup(r->mon, r->ok ? 2800 : 6000);
            } else if (pop.bmp) { pop = Popup(); hidePopup(); }
            delete r; return 0;
        }
        case WM_ESTIM: {
            Estim* e = (Estim*)l;
            if (e->bytes && e->idx < 0 && e->gen == estGen) { estBytes = e->bytes; estW = e->w; estH = e->h; inval(PX, ROWS, 304, 100); }
            if (e->bytes && e->idx >= 0 && e->gen == tblGen) { cmpBytes[e->idx] = e->bytes; inval(PX, ROWS, 304, 330); }
            delete e; return 0;
        }
        case WM_UPD: { Upd* u = (Upd*)l; Upd n = *u; delete u; onUpd(n); return 0; }
        case WM_SHOWWINDOW: if (w) askEstimate(true); else sample.reset(); break;
        case WM_DISPLAYCHANGE: askEstimate(true); break;
        case WM_TRAY:
            if (l == WM_LBUTTONUP || l == WM_LBUTTONDBLCLK) showMain();
            else if (l == WM_RBUTTONUP) trayMenu();
            return 0;
        case WM_SHOWME: showMain(); return 0;
        case WM_QUITNOW: DestroyWindow(h); return 0;
        case WM_CLOSE:
            cancelCapture();
            if (!cfg.bg) { DestroyWindow(h); return 0; }
            ShowWindow(h, SW_HIDE);
            if (upd.st == U_READY && canAuto() && applyUpdate(false)) return 0;
            if (!cfg.bgTold) { cfg.bgTold = true; saveCfg(); toast(L"SIGUE FUNCIONANDO", L"Para configurarlo o cerrarlo del todo, usa su ícono junto al reloj.", 7000); }
            return 0;
        case WM_ENDSESSION: if (w) DestroyWindow(h); return 0;
        case WM_DESTROY: {
            NOTIFYICONDATAW n{sizeof n}; n.hWnd = h; n.uID = 1; Shell_NotifyIconW(NIM_DELETE, &n);
            UnregisterHotKey(h, HK_MAIN); PostQuitMessage(0); return 0;
        }
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR cmd, int) {
    hInst = hi;
    bool tray = wcsstr(cmd, L"--bandeja"), salir = wcsstr(cmd, L"--salir"), nueva = wcsstr(cmd, L"--actualizado");
    HANDLE mx = CreateMutexW(nullptr, TRUE, L"Local\\PantallazosUnaSolaVez");
    bool other = GetLastError() == ERROR_ALREADY_EXISTS;
    if (salir && other) { // el instalador espera a que el programa termine de guardar y se cierre
        HWND o = FindWindowW(CLS, nullptr); HANDLE p = nullptr;
        if (o) { DWORD pid; GetWindowThreadProcessId(o, &pid); p = OpenProcess(SYNCHRONIZE, FALSE, pid); PostMessageW(o, WM_QUITNOW, 0, 0); }
        WaitForSingleObject(mx, 10000); if (p) { WaitForSingleObject(p, 5000); CloseHandle(p); }
        return 0;
    }
    if (salir) return 0;
    if (other) {
        HWND o = nullptr;
        for (int i = 0; i < 20 && !(o = FindWindowW(CLS, nullptr)); i++) Sleep(100);
        if (o && !tray) { DWORD pid; GetWindowThreadProcessId(o, &pid); AllowSetForegroundWindow(pid); PostMessageW(o, WM_SHOWME, 0, 0); }
        return 0;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput gi; ULONG_PTR gt; Gdiplus::GdiplusStartup(&gt, &gi, nullptr);
    for (int id : {IDR_F1, IDR_F2, IDR_F3, IDR_F4}) {
        HRSRC rs = FindResourceW(hi, MAKEINTRESOURCEW(id), RT_RCDATA); DWORD n;
        if (rs) AddFontMemResourceEx(LockResource(LoadResource(hi, rs)), SizeofResource(hi, rs), nullptr, &n);
    }
    msgTaskbar = RegisterWindowMessageW(L"TaskbarCreated");
    brCtl = CreateSolidBrush(C_CTL);
    loadCfg(); uAuto = cfg.autoUpd;
    if (autoStart()) setAutoStart(true); // actualiza la ruta si el programa se movio
    if (nueva) { cleanUpdates(); iniSet(L"ActIntentos", L"0"); }

    WNDCLASSEXW wc{sizeof wc}; wc.lpfnWndProc = wndProc; wc.hInstance = hi; wc.lpszClassName = CLS; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    RegisterClassExW(&wc);
    WNDCLASSEXW pc{sizeof pc}; pc.lpfnWndProc = popProc; pc.hInstance = hi; pc.lpszClassName = CLS_POP; RegisterClassExW(&pc);
    WNDCLASSEXW kc{sizeof kc}; kc.lpfnWndProc = ctlProc; kc.hInstance = hi; kc.lpszClassName = L"PzControl"; kc.style = CS_DBLCLKS; RegisterClassExW(&kc);

    CreateWindowExW(WS_EX_CONTROLPARENT, CLS, APP, ST, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, nullptr, nullptr, hi, nullptr);
    if (!hWnd) return 1;
    MONITORINFO mi{sizeof mi}; GetMonitorInfoW(MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY), &mi);
    SIZE z; dpi = fitDpi(mi.rcWork, dpi, z); layout();
    SetWindowPos(hWnd, nullptr, mi.rcWork.left + std::max(0L, (mi.rcWork.right - mi.rcWork.left - z.cx) / 2),
                 mi.rcWork.top + std::max(0L, (mi.rcWork.bottom - mi.rcWork.top - z.cy) / 2), z.cx, z.cy, SWP_NOZORDER);
    hPop = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, CLS_POP, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, hi, nullptr);
    BOOL t = TRUE; COLORREF cap = C_BG, capt = C_MUTED;
    DwmSetWindowAttribute(hPop, DWMWA_TRANSITIONS_FORCEDISABLED, &t, sizeof t);
    DwmSetWindowAttribute(hWnd, DWMWA_TRANSITIONS_FORCEDISABLED, &t, sizeof t);
    DwmSetWindowAttribute(hWnd, 20 /* barra de titulo oscura */, &t, sizeof t);
    DwmSetWindowAttribute(hWnd, 35 /* color de la barra, Windows 11 */, &cap, sizeof cap);
    DwmSetWindowAttribute(hWnd, 36 /* color del titulo, Windows 11 */, &capt, sizeof capt);
    SetWindowDisplayAffinity(hPop, WDA_EXCLUDEFROMCAPTURE);
    std::thread th(worker), th2(estimator), th3(updater);
    trayAdd(); applyHotkey();
    if (!tray || !hkOk) { ShowWindow(hWnd, SW_SHOW); SetForegroundWindow(hWnd); SetFocus(ctl(ID_SHOT)); }
    if (nueva) toast(L"PANTALLAZOS ACTUALIZADO", L"Ahora tienes la versión " TEXT(VER_STR) L".", 5000);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (captureMsg(msg)) continue;
        if (msg.message == WM_KEYDOWN && !kbNav && (msg.wParam == VK_TAB || (msg.wParam >= VK_PRIOR && msg.wParam <= VK_DOWN))) { kbNav = true; if (GetFocus()) InvalidateRect(GetFocus(), nullptr, FALSE); }
        if (IsDialogMessageW(hWnd, &msg)) continue;
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    { std::lock_guard<std::mutex> l(qMx); qStop = true; }
    { std::lock_guard<std::mutex> l(eMx); job.stop = true; }
    { std::lock_guard<std::mutex> l(uMx); uStop = true; }
    qCv.notify_one(); eCv.notify_one(); uCv.notify_one();
    th.join(); // termina de guardar lo pendiente antes de salir
    th2.join(); th3.detach(); // una descarga a medias no debe retrasar el cierre
    ReleaseMutex(mx); ExitProcess(0);
}
