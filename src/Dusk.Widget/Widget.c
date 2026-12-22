#define _UNICODE
#include <windows.h>
#include "Monitoring/Metrics.h"
#include <math.h>
#include <shellapi.h>
#include <stdio.h>

#include <windowsx.h>
static HWND win;
static wchar_t ini[MAX_PATH], dir[MAX_PATH], buf[640], cache[MAX_PATH], calendarDir[MAX_PATH], cloudFlag[MAX_PATH],
    localFile[MAX_PATH];
#include "Core/Paths.h"
static int year, month, day, motion, tick, usage[3], running;
static SYSTEMTIME today;
static void sample(void)
{
    metricsSample(usage);
    GetLocalTime(&today);
}
static NOTIFYICONDATA icon;
static HANDLE editor;
static int days()
{
    int d[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return d[month] + (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
}
static int offset()
{
    SYSTEMTIME s = {year, month, 0, 1};
    FILETIME f;
    SystemTimeToFileTime(&s, &f);
    FileTimeToSystemTime(&f, &s);
    return s.wDayOfWeek;
}
enum { NORMAL, COMPACT, MINI };
static int layout[2];
#include "Calendar/Selection.h"
static void reset()
{
    clearPick();
    GetLocalTime(&today);
    year = today.wYear;
    month = today.wMonth;
    day = today.wDay;
}
#include "Calendar/Preview.h"
#include "Calendar/Holidays.h"

#include "Rendering/Renderer.h"
#include "Settings/Preferences.h"
#include "Core/Docking.h"
#include "Calendar/Sync.h"
static int drag = -1, slider = -1, dx, dy, press, taskbar;
static void refresh(int k)
{
    Panel *t = &p[k];
    if (t->visible)
    {
        draw(k);
        ShowWindow(t->hwnd, SW_SHOWNOACTIVATE);
        if (k < 2)
            SetWindowPos(t->hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    else
        ShowWindow(t->hwnd, SW_HIDE);
}
static void settings(int k)
{
    tab = k;
    POINT pt;
    GetCursorPos(&pt);
    RECT a = work(pt);
    p[2].x = p[k].x - 415;
    if (p[2].x < a.left)
        p[2].x = p[k].x + width(k) + 15;
    p[2].y = pt.y - 45;
    contain(2, a);
    p[2].visible = 1;
    refresh(2);
    SetForegroundWindow(p[2].hwnd);
}
static void dismiss()
{
    p[2].visible = 0;
    refresh(2);
    resizeCanvas(1, 1);
    saveAll();
}
static void adjust(int x)
{
    int v = clamp(round((x - 30) / 3.4), 0, 100);
    if (slider == 0)
        p[tab].fade = v;
    else
        resize(tab, 70 + v, layout[tab]);
    draw(tab);
    draw(2);
}
static void clickSettings(int x, int y)
{
    if (y < 56 && x > 340)
    {
        dismiss();
        return;
    }
    if (y > 60 && y < 106)
        tab = x >= 200;
    if (y > 115 && y < 151 && x >= 308)
    {
        p[tab].visible ^= 1;
        refresh(tab);
    }
    if (y >= 158 && y < 198 && x >= 24 && x < 375)
    {
        int mode = (x - 24) / 117;
        if (tab && mode == MINI)
            clearPick();
        resize(tab, p[tab].scale, mode);
        draw(tab);
        saveAll();
        draw(2);
        return;
    }
    if (y >= 384 && y < 455 && x >= 18 && x <= 382)
    {
        p[tab].theme = clamp((x - 18) / 73, 0, 4);
        draw(tab);
    }
    if (y > 457 && y < 494 && x >= 308)
        snap ^= 1;
    if (y >= 494 && y < 533 && x >= 308 && !tab && layout[0] != MINI)
        motion ^= 1;
    if (!tab && layout[0] != MINI && y >= 539 && y < 581)
        for (int i = 0; i < MOTION_COUNT; i++)
            if (abs(x - (54 + 73 * i)) <= 33)
            {
                motionStyle = i;
                draw(0);
                break;
            }
    draw(2);
    saveAll();
}
static void menu()
{
    HMENU m = CreatePopupMenu();
    AppendMenu(m, 0, 1, L"모니터링 설정");
    AppendMenu(m, 0, 2, L"캘린더 설정");
    AppendMenu(m, MF_SEPARATOR, 0, NULL);
    AppendMenu(m, p[0].visible ? MF_CHECKED : 0, 3, L"모니터링 표시");
    AppendMenu(m, p[1].visible ? MF_CHECKED : 0, 4, L"캘린더 표시");
    AppendMenu(m, 0, 5, L"기본 위치와 크기로 복원");
    AppendMenu(m, 0, 6, L"종료");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(win);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win, NULL);
    DestroyMenu(m);
    if (id == 1 || id == 2)
        settings(id - 1);
    if (id == 3 || id == 4)
    {
        p[id - 3].visible ^= 1;
        refresh(id - 3);
        draw(2);
    }
    if (id == 5)
    {
        RECT a;
        SystemParametersInfo(SPI_GETWORKAREA, 0, &a, 0);
        for (int k = 0; k < 2; k++)
        {
            p[k].visible = 1;
            p[k].scale = 100;
            layout[k] = NORMAL;
            p[k].x = a.right - 425;
            p[k].y = (a.top + a.bottom - 790) / 2 + k * 270;
            refresh(k);
        }
        draw(2);
    }
    saveAll();
    if (id == 6)
        PostQuitMessage(0);
}
static int covered()
{
    POINT pt = {p[0].x + width(0) / 2, p[0].y + height(0) / 2};
    return !p[0].visible || WindowFromPoint(pt) != win;
}
static void timer(int id)
{
    if (id == 3)
    {
        if (editor && WaitForSingleObject(editor, 0) != WAIT_TIMEOUT)
        {
            CloseHandle(editor);
            editor = NULL;
            KillTimer(win, 3);
            nextSync = 0;
            scan();
            draw(1);
        }
        return;
    }
    if (id == 2)
    {
        if (!motion || layout[0] == MINI || covered())
        {
            KillTimer(win, 2);
            running = 0;
            return;
        }
        tick++;
        frameOnly = previous == 0;
        draw(0);
        frameOnly = 0;
        return;
    }
    SYSTEM_POWER_STATUS power = {0};
    GetSystemPowerStatus(&power);
    if (!running && motion && layout[0] != MINI && power.ACLineStatus == 1 && !covered())
    {
        running = 1;
        SetTimer(win, 2, 100, NULL);
    }
    if (power.ACLineStatus != 1)
    {
        KillTimer(win, 2);
        running = 0;
    }
    syncTick(power.ACLineStatus);
    SYSTEMTIME prior = today;
    if (p[0].visible)
    {
        sample();
        draw(0);
    }
    else
        GetLocalTime(&today);
    if (editor && p[1].visible)
    {
        scan();
        draw(1);
        lastMonth = year * 100 + month;
        nextSync = GetTickCount64() + 900000;
    }
    if (!editor && FindWindow(NULL, L"Dusk  ·  일정") && p[1].visible)
    {
        scan();
        draw(1);
    }
    if (prior.wDay != today.wDay)
    {
        if (!pickCount && prior.wDay == day && prior.wMonth == month && prior.wYear == year)
            reset();
        scan();
        draw(1);
    }
    SetTimer(win, 1, p[0].visible ? (power.ACLineStatus ? 3000 : 10000) : 30000, NULL);
}
static int hoverMonth;
static int arrowAt(int x, int y)
{
    if (layout[1] != NORMAL)
        return y >= 6 && y < 44 && x >= 170 && x < 238 ? (x < 204 ? -1 : 1) : 0;
    return y >= 18 && y < 62 && x >= 258 && x < 341 ? (x < 299 ? -1 : 1) : 0;
}
static void selectDate(int x, int y)
{
    int arrow = arrowAt(x, y);
    if (layout[1] != NORMAL)
    {
        if (y >= 6 && y < 44 && x >= 122 && x < 168)
            reset();
        if (arrow && layout[1] == MINI)
        {
            SYSTEMTIME date = unpack(number(day) + arrow);
            if (date.wYear >= 1601 && date.wYear <= 9999)
            {
                year = date.wYear;
                month = date.wMonth;
                day = date.wDay;
            }
            arrow = 0;
        }
        if (abs(y - (panelHeight(1) - 25)) <= 16)
        {
            if (x >= 200 && x <= 266)
                edit();
            else if (x >= 138 && x < 190 && (pickCount > 1 || exceeded))
                clearPick();
        }
        if (!arrow)
        {
            scan();
            draw(1);
            return;
        }
    }
    if (arrow || (y >= 18 && y < 62))
    {
        if (!arrow && x >= 192 && x < 251)
            reset();
        if (arrow)
        {
            month += arrow;
            if (month < 1)
            {
                month = 12;
                year--;
            }
            if (month > 12)
            {
                month = 1;
                year++;
            }
            if (year < 1601 || year > 9999)
                reset();
            day = min(day, days());
            if (!brushing && pickCount == 1)
                pickCount = 0;
            if (brushing)
            {
                lastCell = day = arrow < 0 ? days() : 1;
                pickRange(number(day));
            }
        }
    }
    if (y >= 109 && y < 343 && x >= 25 && x < 375)
    {
        int d = (y - 109) / 39 * 7 + (x - 25) / 50 - offset() + 1;
        if (d >= 1 && d <= days())
            day = d;
    }
    if ((pickCount > 1 || exceeded) && y >= 437 && y < 485)
    {
        if (x >= 300 && x < 370)
        {
            clearPick();
        }
        else if (x >= 30 && x < 285)
            edit();
    }
    if (y >= 346 && y < 386)
    {
        if (pickCount <= 1 && x >= 314 && x < 380)
            edit();
        if (slotCount > 3 && x >= 216 && x < 301)
            page = clamp(page + (x < 259 ? -1 : 1), 0, (slotCount - 1) / 3);
    }
    scan();
    draw(1);
}

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    if (taskbar && msg == taskbar && h == win)
    {
        Shell_NotifyIcon(NIM_ADD, &icon);
        return 0;
    }
    int k = (int)GetWindowLongPtr(h, GWLP_USERDATA);
    Panel *t = &p[k];
    int x = GET_X_LPARAM(l) * 100 / max(t->scale, 1), y = GET_Y_LPARAM(l) * 100 / max(t->scale, 1);
    POINT pt;
    switch (msg)
    {
    case WM_MOUSEACTIVATE:
        return k == 0 ? MA_NOACTIVATE : MA_ACTIVATE;
    case WM_RBUTTONUP:
        if (k != 2)
            settings(k);
        return 0;
    case WM_LBUTTONDOWN:
        if (k == 1 && cell(x, y))
        {
            SetFocus(h);
            beginPick(cell(x, y), w);
            SetCapture(h);
            scan();
            draw(1);
            return 0;
        }
        GetCursorPos(&pt);
        dx = pt.x - t->x;
        dy = pt.y - t->y;
        if (k == 2 && ((y >= 242 && y <= 273) || (y >= 311 && y <= 342)))
        {
            slider = y < 282 ? 0 : 1;
            SetCapture(h);
            adjust(x);
            return 0;
        }
        if ((k == 2 && y < 58 && x < 340) ||
            (k == 0 && !(layout[0] == NORMAL ? x >= 342 && y < 66 : x >= 240 && y < 44)) ||
            (k == 1 && (layout[1] == NORMAL ? y < 69 && x < 190 : y < 46 && x < 122)))
        {
            drag = k;
            SetWindowPos(h, HWND_TOP, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
            SetCapture(h);
            return 0;
        }
        press = k + 1;
        SetCapture(h);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() != h)
            return 0;
        if (k == 1 && brushing)
        {
            int arrow = arrowAt(x, y);
            if (arrow != hoverMonth)
            {
                hoverMonth = arrow;
                KillTimer(h, 6);
                if (arrow)
                    SetTimer(h, 6, 550, NULL);
            }
            int d = cell(x, y);
            if (d && d != lastCell)
            {
                lastCell = day = d;
                pickRange(number(d));
                scan();
                draw(1);
            }
            return 0;
        }
        if (slider >= 0)
        {
            adjust(x);
            return 0;
        }
        if (drag == k)
        {
            GetCursorPos(&pt);
            RECT a = work(pt);
            if (k != 2)
                pin(k, pt.x - dx, pt.y - dy, a, snap && !(GetKeyState(VK_MENU) & 0x8000));
            else
            {
                t->x = pt.x - dx;
                t->y = pt.y - dy;
            }
            SetWindowPos(h, NULL, t->x, t->y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_LBUTTONUP: {
        if (GetCapture() != h)
            return 0;
        if (k == 1 && brushing && cell(x, y) && lastCell != cell(x, y))
        {
            day = cell(x, y);
            pickRange(number(day));
            scan();
            draw(1);
        }
        int hit = press == k + 1 && abs(GET_X_LPARAM(l) - dx) < 7 && abs(GET_Y_LPARAM(l) - dy) < 7;
        if (drag == k)
        {
            GetCursorPos(&pt);
            contain(k, work(pt));
            refresh(k);
        }
        ReleaseCapture();
        saveAll();
        if (hit)
        {
            if (k == 2)
                clickSettings(x, y);
            else if (layout[k] == NORMAL ? x >= 342 && y < 66 : x >= 240 && y < 44)
                settings(k);
            else if (k == 1)
                selectDate(x, y);
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (k == 1)
        {
            KillTimer(h, 6);
            hoverMonth = 0;
        }
        brushing = 0;
        drag = slider = -1;
        press = 0;
        return 0;
    case WM_MOUSEWHEEL:
        if (k == 1 && layout[1] == NORMAL && pickCount <= 1 && !(w & MK_CONTROL) && slotCount > 3)
        {
            page = clamp(page + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1), 0, (slotCount - 1) / 3);
            draw(1);
            return 0;
        }
        if (k < 2 && (w & MK_CONTROL))
        {
            resize(k, t->scale + GET_WHEEL_DELTA_WPARAM(w) / 24, layout[k]);
            draw(k);
            draw(2);
            saveAll();
        }
        return 0;
    case WM_KEYDOWN:
        if (k == 1 && w == VK_ESCAPE)
        {
            if (GetCapture() == h)
                ReleaseCapture();
            reset();
            scan();
            draw(1);
            return 0;
        }
        if (k == 2 && w == VK_ESCAPE)
            dismiss();
        return 0;
    case WM_CLOSE:
        if (k == 2)
            dismiss();
        else
        {
            t->visible = 0;
            refresh(k);
            saveAll();
        }
        return 0;
    case WM_APP + 1:
        if (l == WM_RBUTTONUP)
            menu();
        if (l == WM_LBUTTONUP)
            settings(tab);
        return 0;
    case WM_TIMER:
        if (k == 1 && w == 6 && brushing && hoverMonth)
        {
            if (layout[1] == NORMAL)
                selectDate(hoverMonth < 0 ? 278 : 320, 38);
            else
                selectDate(hoverMonth < 0 ? 187 : 221, 25);
            return 0;
        }
        if (h == win)
            timer((int)w);
        return 0;
    case WM_DISPLAYCHANGE:
        if (h == win && canvas)
            for (int i = 0; i < 3; i++)
            {
                POINT c = {p[i].x, p[i].y};
                contain(i, work(c));
                draw(i);
            }
        return 0;
    }
    return DefWindowProc(h, msg, w, l);
}
#ifdef PREVIEW
#include "WidgetTests.h"
#endif
int WINAPI wWinMain(HINSTANCE app, HINSTANCE prev, LPWSTR args, int show)
{
    SetProcessDPIAware();
#ifndef PREVIEW
    HANDLE mutex = CreateMutex(NULL, 0, L"Local\\DuskPanel03");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS)
        return 0;
#endif
    if (!initPaths())
    {
        MessageBox(NULL, L"Dusk 데이터 폴더를 열 수 없습니다.", L"Dusk", MB_ICONERROR);
        return 1;
    }
    reset();
    scan();
    motion = get(2, L"motion", get(0, L"motion", 1));
    motionStyle = clamp(get(0, L"motionStyle", 0), 0, MOTION_COUNT - 1);
    snap = get(2, L"snap", 1);
    WNDCLASS wc = {0};
    wc.hInstance = app;
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"DuskPanel03";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);
    RECT a;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &a, 0);
    int ox = GetPrivateProfileInt(L"widget", L"x", a.right - 425, ini),
        oy = GetPrivateProfileInt(L"widget", L"y", (a.bottom - 790) / 2, ini);
    for (int k = 0; k < 3; k++)
    {
        Panel *t = &p[k];
        if (k < 2)
        {
            t->x = get(k, L"x", ox);
            t->y = get(k, L"y", oy + 270 * k);
            t->scale = clamp(get(k, L"scale", 100), 70, 170);
            layout[k] = clamp(get(k, L"layout", NORMAL), NORMAL, MINI);
            t->fade = clamp(get(k, L"fade", k ? 16 : 10), 0, 100);
            t->theme = clamp(get(k, L"theme", 0), 0, 4);
            t->visible = !!get(k, L"visible", 1);
            POINT pt = {t->x, t->y};
            if (k == 1 && snap && p[0].y == t->y + span(t, 410) + 12 && abs(p[0].x - t->x) < width(1))
                t->y = p[0].y - height(1) - 12;
            contain(k, work(pt));
        }
        t->hwnd = CreateWindowEx(WS_EX_LAYERED | WS_EX_TOOLWINDOW | (k == 2 ? WS_EX_TOPMOST : 0), wc.lpszClassName,
                                 k == 0   ? L"Dusk Monitor"
                                 : k == 1 ? L"Dusk Calendar"
                                          : L"Dusk Settings",
                                 WS_POPUP, t->x, t->y, width(k), height(k), NULL, NULL, app, NULL);
        SetWindowLongPtr(t->hwnd, GWLP_USERDATA, k);
    }
    win = p[0].hwnd;
    if (!openSurfaces())
    {
        closeSurfaces();
        return 1;
    }
    metricsOpen();
    sample();
#ifdef PREVIEW
    int result = check();
    releaseAgenda();
    metricsClose();
    closeSurfaces();
    return result;
#endif
    taskbar = RegisterWindowMessage(L"TaskbarCreated");
    icon.cbSize = sizeof(icon);
    icon.hWnd = win;
    icon.uID = 1;
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    icon.uCallbackMessage = WM_APP + 1;
    DWORD color[1024] = {0}, bits[32] = {0};
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
        {
            double r = hypot(x - 15.5, y - 15.5);
            if (r < 15)
                color[y * 32 + x] = r > 13 ? 0xff82f5ec : fabs(16 + 5 * sin(x * .24) - y) < 2 ? 0xffa999ff : 0xff101326;
        }
    icon.hIcon = CreateIcon(app, 32, 32, 1, 32, (BYTE *)bits, (BYTE *)color);
    lstrcpy(icon.szTip, L"Dusk · 위젯 설정");
    Shell_NotifyIcon(NIM_ADD, &icon);
    storeInt(1, L"y", p[1].y);
    refresh(0);
    refresh(1);
    SetTimer(win, 1, 1500, NULL);
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    Shell_NotifyIcon(NIM_DELETE, &icon);
    DestroyIcon(icon.hIcon);
    releaseAgenda();
    closeSurfaces();
    metricsClose();
    return 0;
}
