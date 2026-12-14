// 冒烟宿主：LoadLibrary(asi) + InitializeASI，可选触发崩溃验证 dump。
#include <windows.h>
#include <cstdio>

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2)
    {
        wprintf(L"usage: host.exe <asi> [--crash]\n");
        return 9;
    }
    HMODULE h = LoadLibraryW(argv[1]);
    if (!h)
    {
        wprintf(L"LoadLibrary failed: %lu\n", GetLastError());
        return 1;
    }
    auto fn = (void(*)())GetProcAddress(h, "InitializeASI");
    if (!fn)
    {
        wprintf(L"InitializeASI export not found\n");
        return 2;
    }
    fn();
    wprintf(L"InitializeASI ok\n");
    fflush(stdout);

    if (argc > 2 && wcscmp(argv[2], L"--crash") == 0)
    {
        wprintf(L"triggering crash...\n");
        fflush(stdout);
        *(volatile int*)nullptr = 1;
    }

    Sleep(200);
    FreeLibrary(h);
    return 0;
}
