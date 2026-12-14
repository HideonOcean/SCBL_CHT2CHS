// 独立转储助手：SCBLDump.exe <pid> <dmp path> <flags>
// 由 SCBLGuard.asi 在崩溃过滤器里启动，避免在异常上下文里直接调用 dbghelp。
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cstdlib>

#pragma comment(lib, "dbghelp.lib")

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3)
    {
        wprintf(L"usage: SCBLDump.exe <pid> <path> [flags]\n");
        return 9;
    }
    const DWORD pid = (DWORD)_wtoi(argv[1]);
    const DWORD flags = argc > 3 ? (DWORD)wcstoul(argv[3], nullptr, 0) : 1;

    HANDLE process = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!process)
    {
        wprintf(L"OpenProcess failed: %lu\n", GetLastError());
        return 1;
    }
    HANDLE file = CreateFileW(argv[2], GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        wprintf(L"CreateFile failed: %lu\n", GetLastError());
        CloseHandle(process);
        return 2;
    }
    const BOOL ok = MiniDumpWriteDump(process, pid, file, (MINIDUMP_TYPE)flags,
                                      nullptr, nullptr, nullptr);
    const DWORD err = GetLastError();
    CloseHandle(file);
    CloseHandle(process);
    wprintf(L"dump ok=%d err=%lu\n", ok ? 1 : 0, err);
    return ok ? 0 : 3;
}
