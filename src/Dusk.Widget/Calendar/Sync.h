static void edit()
{
    if (FindWindow(NULL, L"Dusk  ·  일정"))
    {
        HWND prev = FindWindow(NULL, L"Dusk  ·  일정");
        ShowWindow(prev, SW_RESTORE);
        SetForegroundWindow(prev);
        return;
    }
    if (editor && WaitForSingleObject(editor, 0) == WAIT_TIMEOUT)
    {
        MessageBeep(0);
        return;
    }
    if (editor)
        CloseHandle(editor);
    editor = NULL;
    wsprintf(buf, L"\"%s\\Calendar\\Dusk.Calendar.exe\" %04d%02d%02d %d", dir, year, month, day, p[1].theme);
    STARTUPINFO si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    if (CreateProcess(NULL, buf, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi))
    {
        editor = pi.hProcess;
        CloseHandle(pi.hThread);
        SetTimer(win, 3, 500, NULL);
    }
    else
        MessageBox(win, L"Calendar\\Dusk.Calendar.exe를 열지 못했습니다.", L"Dusk", MB_ICONERROR);
}

static HANDLE syncJob;
static ULONGLONG nextSync;
static int lastMonth;
static void scan()
{
    char local[32] = {0}, cloud[32] = {0};
    wsprintf(buf, L"%s\\%04d%02d.dusklocal", cache, year, month);
    FILE *f = _wfopen(buf, L"rb");
    if (f)
    {
        fread(local, 1, 31, f);
        fclose(f);
    }
    if (GetFileAttributes(cloudFlag) != INVALID_FILE_ATTRIBUTES)
    {
        wsprintf(buf, L"%s\\%04d%02d.duskdots", cache, year, month);
        f = _wfopen(buf, L"rb");
        if (f)
        {
            fread(cloud, 1, 31, f);
            fclose(f);
        }
    }
    int legacy = GetFileAttributes(localFile) == INVALID_FILE_ATTRIBUTES;
    for (int i = 1; i <= days(); i++)
    {
        wsprintf(buf, L"%s\\%04d%02d%02d.txt", calendarDir, year, month, i);
        events[i] =
            cloud[i - 1] == '1' || local[i - 1] == '1' || (legacy && GetFileAttributes(buf) != INVALID_FILE_ATTRIBUTES);
    }
    loadAgenda(events);
}
static void syncTick(int ac)
{
    if (syncJob)
    {
        if (WaitForSingleObject(syncJob, 0) == WAIT_TIMEOUT)
            return;
        CloseHandle(syncJob);
        syncJob = NULL;
        scan();
        draw(1);
    }
    if (!p[1].visible || editor || GetFileAttributes(cloudFlag) == INVALID_FILE_ATTRIBUTES)
        return;
    ULONGLONG now = GetTickCount64();
    int key = year * 100 + month;
    if (lastMonth == key && now < nextSync)
        return;
    lastMonth = key;
    nextSync = now + (ac ? 900000 : 1800000);
    wsprintf(buf, L"\"%s\\Calendar\\Dusk.Calendar.exe\" %04d%02d01 0 --sync", dir, year, month);
    STARTUPINFO si = {sizeof(si)};
    PROCESS_INFORMATION pi = {0};
    if (CreateProcess(NULL, buf, NULL, NULL, FALSE, BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW, NULL, dir, &si,
                      &pi))
    {
        syncJob = pi.hProcess;
        CloseHandle(pi.hThread);
    }
}
