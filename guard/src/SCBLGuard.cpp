// SCBLGuard.asi —— 游戏/FusionFix 的日志与崩溃转储
//
// 由 Ultimate ASI Loader 加载（导出 InitializeASI），不修改 FusionFix 源码。
//
//   scripts\
//     SCBLGuard.asi
//     SCBLGuard.ini        log=1 dmp=1 expect_sha256=<可选>
//     dump\
//       SCBLGuard.log      启动、环境、FusionFix 校验、模块
//       crash_YYYYMMDD_HHMMSS.txt
//       crash_YYYYMMDD_HHMMSS.dmp
//
// 说明：
// * 不 hook 游戏代码，只安装进程级未处理异常过滤器，窗口/版本无关；
// * 过滤链：先写自己的转储，再把异常交还上一个过滤器（UAL/引擎）；
// * dbghelp 在 InitializeASI（正常上下文）里加载，不在 DllMain；
// * 转储用 MiniDumpNormal|WithDataSegs|WithIndirectlyReferencedMemory (0x43)。

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>

#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "bcrypt.lib")

#ifndef SCBLGUARD_VERSION
#define SCBLGUARD_VERSION "1.0"
#endif

static HMODULE g_self = nullptr;
static SRWLOCK g_logLock = SRWLOCK_INIT;
static FILE* g_log = nullptr;
static int g_logEnabled = 1;
static int g_dumpEnabled = 1;
static char g_expectSha[65] = {};
static char g_dumpDirA[MAX_PATH] = {};
static char g_exeDirA[MAX_PATH] = {};
static char g_fusionAsiA[MAX_PATH] = {};

typedef BOOL(WINAPI* PFN_MiniDumpWriteDump)(HANDLE, DWORD, HANDLE, DWORD, void*, void*, void*);
static PFN_MiniDumpWriteDump g_pfnMiniDump = nullptr;
static LPTOP_LEVEL_EXCEPTION_FILTER g_prevFilter = nullptr;
static volatile LONG g_crashBusy = 0;

// ---------------------------------------------------------------- 基础路径

static std::wstring SelfDir()
{
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(g_self, path, MAX_PATH);
    std::wstring s(path);
    const auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? s : s.substr(0, pos);
}

static std::wstring ExeDir()
{
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring s(path);
    const auto pos = s.find_last_of(L"\\/");
    return pos == std::wstring::npos ? s : s.substr(0, pos);
}

static void ToAnsi(const std::wstring& ws, char* out, size_t n)
{
    WideCharToMultiByte(CP_ACP, 0, ws.c_str(), -1, out, (int)n - 1, nullptr, nullptr);
}

// ---------------------------------------------------------------- 日志

static void Log(const char* fmt, ...);

static void LogOpenLocked()
{
    if (g_log || !g_logEnabled)
        return;
    char path[MAX_PATH];
    _snprintf_s(path, sizeof(path), _TRUNCATE, "%s\\SCBLGuard.log", g_dumpDirA);
    fopen_s(&g_log, path, "a");
}

static void LogLine(const char* line)
{
    AcquireSRWLockExclusive(&g_logLock);
    LogOpenLocked();
    if (g_log)
    {
        fputs(line, g_log);
        fputc('\n', g_log);
        fflush(g_log);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

static void Log(const char* fmt, ...)
{
    if (!g_logEnabled)
        return;
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, ap);
    va_end(ap);

    SYSTEMTIME st;
    GetLocalTime(&st);
    char line[2200];
    _snprintf_s(line, sizeof(line), _TRUNCATE, "[%02d:%02d:%02d.%03d] %s",
                st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, buf);
    LogLine(line);
}

// ---------------------------------------------------------------- SHA-256

static bool Sha256File(const wchar_t* path, char outHex[65])
{
    outHex[0] = 0;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD objSize = 0, cb = 0;
    std::string obj;
    bool ok = false;

    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return false;
    if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objSize, sizeof(objSize), &cb, 0) >= 0)
    {
        obj.resize(objSize);
        if (BCryptCreateHash(alg, &hash, (PUCHAR)obj.data(), objSize, nullptr, 0, 0) >= 0)
        {
            HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE)
            {
                unsigned char buf[65536];
                DWORD got = 0;
                while (ReadFile(f, buf, sizeof(buf), &got, nullptr) && got)
                    BCryptHashData(hash, buf, got, 0);
                CloseHandle(f);
                unsigned char digest[32];
                if (BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0)
                {
                    for (int i = 0; i < 32; ++i)
                        _snprintf_s(outHex + i * 2, 3, _TRUNCATE, "%02x", digest[i]);
                    outHex[64] = 0;
                    ok = true;
                }
            }
            BCryptDestroyHash(hash);
        }
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// ---------------------------------------------------------------- 配置

static void Trim(char* s)
{
    char* p = s;
    while (*p == ' ' || *p == '\t')
        ++p;
    if (p != s)
        memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = 0;
}

static void LoadConfig(const std::wstring& dir)
{
    const std::wstring path = dir + L"\\SCBLGuard.ini";
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"r") != 0 || !f)
        return;
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        char* eq = strchr(line, '=');
        if (!eq)
            continue;
        *eq = 0;
        Trim(line);
        Trim(eq + 1);
        if (_stricmp(line, "log") == 0)
            g_logEnabled = atoi(eq + 1) != 0;
        else if (_stricmp(line, "dmp") == 0)
            g_dumpEnabled = atoi(eq + 1) != 0;
        else if (_stricmp(line, "expect_sha256") == 0)
            _snprintf_s(g_expectSha, sizeof(g_expectSha), _TRUNCATE, "%s", eq + 1);
    }
    fclose(f);
}

// ---------------------------------------------------------------- 转储

static void AppendHitsTail(FILE* f)
{
    char path[MAX_PATH];
    _snprintf_s(path, sizeof(path), _TRUNCATE,
                "%s\\update\\data\\Localization\\Maps\\hits.log", g_exeDirA);
    FILE* h = nullptr;
    if (fopen_s(&h, path, "rb") != 0 || !h)
        return;
    fseek(h, 0, SEEK_END);
    long size = ftell(h);
    long start = size > 8192 ? size - 8192 : 0;
    fseek(h, start, SEEK_SET);
    fprintf(f, "\n--- hits.log tail ---\n");
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), h)) > 0)
        fwrite(buf, 1, n, f);
    fclose(h);
}

static void WriteCrashText(const char* path, EXCEPTION_POINTERS* ep)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path, "w") != 0 || !f)
        return;
    fprintf(f, "=== SCBLGuard crash report ===\n");
    if (ep && ep->ExceptionRecord)
    {
        const auto* er = ep->ExceptionRecord;
        fprintf(f, "exception code = %08lX\n", (unsigned long)er->ExceptionCode);
        fprintf(f, "exception addr = %p\n", er->ExceptionAddress);
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
            fprintf(f, "access violation: %s at %p\n",
                    er->ExceptionInformation[0] ? "write" : "read",
                    (void*)er->ExceptionInformation[1]);
    }
    if (ep && ep->ContextRecord)
    {
        const CONTEXT* c = ep->ContextRecord;
        fprintf(f, "EIP=%08lX ESP=%08lX EBP=%08lX\n",
                (unsigned long)c->Eip, (unsigned long)c->Esp, (unsigned long)c->Ebp);
        fprintf(f, "EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX\n",
                (unsigned long)c->Eax, (unsigned long)c->Ebx, (unsigned long)c->Ecx,
                (unsigned long)c->Edx, (unsigned long)c->Esi, (unsigned long)c->Edi);
    }
    fprintf(f, "asi base = %p\n\nmodules:\n", (void*)g_self);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE)
    {
        MODULEENTRY32W me;
        me.dwSize = sizeof(me);
        for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
        {
            char name[MAX_PATH] = {};
            WideCharToMultiByte(CP_ACP, 0, me.szModule, -1, name, sizeof(name) - 1, nullptr, nullptr);
            fprintf(f, "  %p %08lX %s\n", me.modBaseAddr, (unsigned long)me.modBaseSize, name);
        }
        CloseHandle(snap);
    }
    AppendHitsTail(f);
    fclose(f);
}

// 把异常上下文复制到堆/静态区后再交给 dbghelp：
// 直接传崩溃线程栈上的 EXCEPTION_POINTERS 会触发 ERROR_PARTIAL_COPY。
static bool DumpWithCopiedContext(const char* dmpPath, DWORD flags, EXCEPTION_POINTERS* ep)
{
    if (!g_pfnMiniDump)
        return false;
    static EXCEPTION_RECORD record;
    static CONTEXT context;
    EXCEPTION_POINTERS copy{};
    MINIDUMP_EXCEPTION_INFORMATION info{};
    if (ep && ep->ExceptionRecord)
    {
        record = *ep->ExceptionRecord;
        copy.ExceptionRecord = &record;
    }
    if (ep && ep->ContextRecord)
    {
        context = *ep->ContextRecord;
        copy.ContextRecord = &context;
    }
    info.ThreadId = GetCurrentThreadId();
    info.ExceptionPointers = &copy;
    info.ClientPointers = FALSE;

    HANDLE h = CreateFileA(dmpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    const BOOL ok = g_pfnMiniDump(GetCurrentProcess(), GetCurrentProcessId(), h,
                                  (MINIDUMP_TYPE)flags, &info, nullptr, nullptr);
    CloseHandle(h);
    return ok != FALSE;
}

static void CrashHandle(EXCEPTION_POINTERS* ep)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    char ts[32];
    _snprintf_s(ts, sizeof(ts), _TRUNCATE, "%04d%02d%02d_%02d%02d%02d",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    char txt[MAX_PATH + 40], dmp[MAX_PATH + 40];
    _snprintf_s(txt, sizeof(txt), _TRUNCATE, "%s\\crash_%s.txt", g_dumpDirA, ts);
    _snprintf_s(dmp, sizeof(dmp), _TRUNCATE, "%s\\crash_%s.dmp", g_dumpDirA, ts);

    __try
    {
        WriteCrashText(txt, ep);
        bool dumped = DumpWithCopiedContext(dmp, 0x1, ep);
        DWORD err = GetLastError();
        if (!dumped && g_pfnMiniDump)
        {
            HANDLE h = CreateFileA(dmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE)
            {
                const BOOL ok = g_pfnMiniDump(GetCurrentProcess(), GetCurrentProcessId(), h,
                                              0x1, ep, nullptr, nullptr);
                err = GetLastError();
                CloseHandle(h);
                dumped = ok != FALSE;
            }
        }
        FILE* f = nullptr;
        if (fopen_s(&f, txt, "a") == 0 && f)
        {
            fprintf(f, "\nminidump=%s error=%lu\n", dumped ? "ok" : "failed", (unsigned long)err);
            fclose(f);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

struct DumpRequest
{
    EXCEPTION_POINTERS* ep;
    HANDLE done;
};

static DWORD WINAPI DumpThread(LPVOID param)
{
    auto* req = static_cast<DumpRequest*>(param);
    CrashHandle(req->ep);
    SetEvent(req->done);
    return 0;
}

static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep)
{
    if (InterlockedExchange(&g_crashBusy, 1) == 0)
    {
        // 在独立线程里写转储：崩溃线程保持挂起，dbghelp 读取更稳定
        DumpRequest req{ ep, CreateEventW(nullptr, TRUE, FALSE, nullptr) };
        HANDLE thread = CreateThread(nullptr, 0, DumpThread, &req, 0, nullptr);
        if (thread)
        {
            WaitForSingleObject(req.done, 20000);
            CloseHandle(thread);
        }
        else
        {
            CrashHandle(ep);
        }
        if (req.done)
            CloseHandle(req.done);
    }
    if (g_prevFilter)
        return g_prevFilter(ep);
    return EXCEPTION_EXECUTE_HANDLER;
}

// ---------------------------------------------------------------- 初始化

static void LogEnvironment()
{
    Log("SCBLGuard v%s, asi=%p, dir=%s", SCBLGUARD_VERSION, (void*)g_self, g_dumpDirA);
    Log("exe dir=%s", g_exeDirA);
    Log("config: log=%d dmp=%d", g_logEnabled, g_dumpEnabled);

    char sha[65] = {};
    const std::wstring candidates[] = {
        SelfDir() + L"\\SplinterCellBlacklist.FusionFix.asi",
        ExeDir() + L"\\scripts\\SplinterCellBlacklist.FusionFix.asi",
    };
    bool found = false;
    for (const auto& c : candidates)
    {
        if (Sha256File(c.c_str(), sha))
        {
            found = true;
            Log("FusionFix.asi path=%ls", c.c_str());
            break;
        }
    }
    if (found)
    {
        Log("FusionFix.asi sha256=%s", sha);
        if (g_expectSha[0])
        {
            if (_stricmp(sha, g_expectSha) == 0)
                Log("FusionFix version check: OK");
            else
                Log("FusionFix version check: MISMATCH (expect %s)", g_expectSha);
        }
    }
    else
    {
        Log("FusionFix.asi not found next to game/asi dir");
    }
}

static void DoInit()
{
    const std::wstring selfDir = SelfDir();
    const std::wstring dumpDir = selfDir + L"\\dump";
    CreateDirectoryW(dumpDir.c_str(), nullptr);
    std::wstring exeDir = ExeDir();

    ToAnsi(selfDir, g_fusionAsiA, sizeof(g_fusionAsiA));
    ToAnsi(dumpDir, g_dumpDirA, sizeof(g_dumpDirA));
    ToAnsi(exeDir, g_exeDirA, sizeof(g_exeDirA));

    LoadConfig(selfDir);
    Log("=== SCBLGuard start ===");
    LogEnvironment();

    if (g_dumpEnabled)
    {
        HMODULE dbg = LoadLibraryW(L"dbghelp.dll");
        if (dbg)
            g_pfnMiniDump = (PFN_MiniDumpWriteDump)GetProcAddress(dbg, "MiniDumpWriteDump");
        g_prevFilter = SetUnhandledExceptionFilter(CrashFilter);
        Log("crash handler ready (minidump=%s, prev=%p)",
            g_pfnMiniDump ? "yes" : "no", (void*)g_prevFilter);
    }
    else
    {
        Log("crash handler disabled by ini");
    }
}

extern "C" __declspec(dllexport) void InitializeASI()
{
    DoInit();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        g_self = h;
    return TRUE;
}
