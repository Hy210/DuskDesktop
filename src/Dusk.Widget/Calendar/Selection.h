#pragma once
// Gregorian day numbers avoid local daylight-saving offsets in date selection.
#define MAX_PICK 3660
static int picked[MAX_PICK], pickCount, anchor = -1, brushing, lastCell, exceeded;
static int number(int d)
{
    SYSTEMTIME st = {year, month, 0, d};
    FILETIME f;
    ULARGE_INTEGER u;
    if (!SystemTimeToFileTime(&st, &f))
        return -1;
    u.LowPart = f.dwLowDateTime;
    u.HighPart = f.dwHighDateTime;
    return (int)(u.QuadPart / 864000000000ULL);
}
static SYSTEMTIME unpack(int v)
{
    ULARGE_INTEGER u;
    u.QuadPart = (ULONGLONG)v * 864000000000ULL;
    FILETIME f = {u.LowPart, u.HighPart};
    SYSTEMTIME st = {0};
    FileTimeToSystemTime(&f, &st);
    return st;
}
enum { GRID_TOP = 109 };
static int weekHeight(void)
{
    return offset() + days() > 35 ? 39 : 46;
}
static int cell(int x, int y)
{
    if (layout[1] == MINI)
        return 0;
    if (layout[1] == COMPACT)
    {
        if (x < 14 || x >= 266 || y < 66 || y >= 246)
            return 0;
        int d = (y - 66) / 30 * 7 + (x - 14) / 36 - offset() + 1;
        return d >= 1 && d <= days() ? d : 0;
    }
    if (y < GRID_TOP || y >= 343 || x < 25 || x >= 375)
        return 0;
    int d = (y - GRID_TOP) / weekHeight() * 7 + (x - 25) / 50 - offset() + 1;
    return d >= 1 && d <= days() ? d : 0;
}
static int findPick(int v)
{
    int a = 0, b = pickCount;
    while (a < b)
    {
        int mid = (a + b) / 2;
        if (picked[mid] < v)
            a = mid + 1;
        else
            b = mid;
    }
    return a;
}
static int hasPick(int v)
{
    int i = findPick(v);
    return i < pickCount && picked[i] == v;
}
static void clearPick(void)
{
    pickCount = brushing = exceeded = 0;
    anchor = -1;
}
static void pickRange(int v)
{
    int lo = min(anchor, v), len = abs(v - anchor) + 1;
    if (len > MAX_PICK)
    {
        exceeded = 1;
        return;
    }
    exceeded = 0;
    pickCount = len;
    for (int i = 0; i < len; i++)
        picked[i] = lo + i;
}
static void beginPick(int d, WPARAM keys)
{
    int v = number(d);
    exceeded = 0;
    lastCell = d;
    if (keys & MK_CONTROL)
    {
        if (!pickCount && anchor >= 0)
            picked[pickCount++] = anchor;
        int i = findPick(v);
        if (hasPick(v))
        {
            memmove(picked + i, picked + i + 1, (pickCount - i - 1) * sizeof(int));
            pickCount--;
            if (!pickCount)
            {
                clearPick();
                return;
            }
            anchor = picked[min(i, pickCount - 1)];
            SYSTEMTIME st = unpack(anchor);
            year = st.wYear;
            month = st.wMonth;
            day = st.wDay;
            return;
        }
        if (pickCount == MAX_PICK)
        {
            exceeded = 1;
            return;
        }
        memmove(picked + i + 1, picked + i, (pickCount - i) * sizeof(int));
        picked[i] = v;
        pickCount++;
        anchor = v;
    }
    else
    {
        if (!(keys & MK_SHIFT))
            anchor = v;
        else if (anchor < 0)
            anchor = number(day);
        pickRange(v);
        brushing = 1;
    }
    day = d;
}
static int selectionText(WCHAR *out, int cap)
{
    out[0] = 0;
    for (int i = 0; i < pickCount;)
    {
        int j = i;
        while (j + 1 < pickCount && picked[j + 1] == picked[j] + 1)
            j++;
        SYSTEMTIME a = unpack(picked[i]), b = unpack(picked[j]);
        WCHAR part[32];
        wsprintf(part, L"%s%04d%02d%02d", i ? L"," : L"", a.wYear, a.wMonth, a.wDay);
        if (i != j)
            wsprintf(part + lstrlen(part), L"-%04d%02d%02d", b.wYear, b.wMonth, b.wDay);
        if (FAILED(StringCchCat(out, cap, part)))
            return 0;
        i = j + 1;
    }
    return 1;
}
