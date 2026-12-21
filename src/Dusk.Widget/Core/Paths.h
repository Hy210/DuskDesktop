#pragma once
#include <strsafe.h>
static int folder(WCHAR *path, const WCHAR *base, const WCHAR *name)
{
    if (FAILED(StringCchPrintf(path, MAX_PATH, L"%s\\%s", base, name)))
        return 0;
    return CreateDirectory(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
}
static int initPaths(void)
{
    DWORD length = GetModuleFileName(NULL, dir, MAX_PATH);
    if (!length || length >= MAX_PATH - 48 || !wcsrchr(dir, L'\\'))
        return 0;
    *wcsrchr(dir, L'\\') = 0;
#ifdef PREVIEW
    lstrcpy(cache, dir);
    lstrcpy(calendarDir, dir);
#else
    WCHAR parent[MAX_PATH], root[MAX_PATH], settings[MAX_PATH];
    length = GetEnvironmentVariable(L"LOCALAPPDATA", parent, MAX_PATH);
    if (!length || length >= MAX_PATH - 48 || !folder(root, parent, L"Dusk") || !folder(cache, root, L"Cache") ||
        !folder(calendarDir, root, L"Calendar") || !folder(settings, root, L"Settings"))
        return 0;
    StringCchPrintf(ini, MAX_PATH, L"%s\\settings.ini", settings);
#endif
    StringCchPrintf(cloudFlag, MAX_PATH, L"%s\\cloud.enabled", cache);
    StringCchPrintf(localFile, MAX_PATH, L"%s\\local04.json", calendarDir);
    return 1;
}
