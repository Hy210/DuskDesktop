#include <wincrypt.h>
typedef struct
{
    short date, start, end, cloud;
    WCHAR title[72];
} Slot;
_Static_assert(sizeof(Slot) == 152, "Studio preview layout");
static Slot *slots, *band[32];
static int totalSlots, firstSlot, slotCount, page, cacheMonth, selectedDay, unknown;
static int dayStart[33];
static void releaseAgenda(void)
{
    if (slots)
    {
        SecureZeroMemory(slots, totalSlots * sizeof(Slot));
        free(slots);
        slots = NULL;
    }
    totalSlots = 0;
    ZeroMemory(band, sizeof(band));
    ZeroMemory(dayStart, sizeof(dayStart));
}
static int sameSpan(Slot *a, Slot *b)
{
    return a && b && (a->cloud & 4) && (b->cloud & 2) && ((a->cloud & ~6) == (b->cloud & ~6)) &&
           !wcscmp(a->title, b->title);
}
static ULONGLONG revision[2];
static int byTime(const void *a, const void *b)
{
    const Slot *x = a, *y = b;
    if (x->date != y->date)
        return x->date - y->date;
    int u = x->start == -1 ? -3 : x->start, v = y->start == -1 ? -3 : y->start;
    if (u != v)
        return u - v;
    return wcscmp(x->title, y->title);
}
static ULONGLONG changed(LPCWSTR path)
{
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesEx(path, GetFileExInfoStandard, &attr))
        return 0;
    return ((ULONGLONG)attr.ftLastWriteTime.dwHighDateTime << 32) | attr.ftLastWriteTime.dwLowDateTime;
}
static int readSlots(LPCWSTR path)
{
    FILE *f = _wfopen(path, L"rb");
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    if (n <= 0 || n > 32 * 1024 * 1024)
    {
        fclose(f);
        return 0;
    }
    DATA_BLOB enc = {(DWORD)n, malloc(n)}, raw = {0};
    int ok = enc.pbData && fread(enc.pbData, 1, n, f) == (size_t)n &&
             CryptUnprotectData(&enc, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &raw);
    fclose(f);
    free(enc.pbData);
    if (!ok)
        return 0;
    if (raw.cbData % sizeof(Slot))
        ok = 0;
    if (ok && raw.cbData)
    {
        int count = raw.cbData / sizeof(Slot);
        Slot *all = realloc(slots, (totalSlots + count) * sizeof(Slot));
        if (!all)
            ok = 0;
        else
        {
            slots = all;
            Slot *source = (Slot *)raw.pbData;
            for (int i = 0; i < count; i++)
                if (source[i].date >= 1 && source[i].date <= 31)
                {
                    source[i].title[71] = 0;
                    slots[totalSlots++] = source[i];
                }
        }
    }
    if (raw.pbData)
    {
        SecureZeroMemory(raw.pbData, raw.cbData);
        LocalFree(raw.pbData);
    }
    return ok;
}
// Sorted slots for day d occupy [dayStart[d], dayStart[d + 1]).
static void indexAgenda(void)
{
    int i = 0;
    for (int d = 1; d <= 31; d++)
    {
        dayStart[d] = i;
        while (i < totalSlots && slots[i].date == d)
        {
            if ((slots[i].cloud & 6) && (!band[d] || sameSpan(band[d - 1], slots + i)))
                band[d] = slots + i;
            i++;
        }
    }
    dayStart[32] = i;
}
static void loadAgenda(int *events)
{
    int key = year * 100 + month;
    WCHAR pc[MAX_PATH], cloud[MAX_PATH];
    StringCchPrintf(pc, MAX_PATH, L"%s\\%06d.duskpc", cache, key);
    StringCchPrintf(cloud, MAX_PATH, L"%s\\%06d.duskcloud", cache, key);
    int linked = GetFileAttributes(cloudFlag) != INVALID_FILE_ATTRIBUTES;
    ULONGLONG a = changed(pc), b = linked ? changed(cloud) : 0;
    if (key != cacheMonth || revision[0] != a || revision[1] != b)
    {
        releaseAgenda();
        page = 0;
        cacheMonth = key;
        revision[0] = a;
        revision[1] = b;
        if (a && !readSlots(pc))
            revision[0] = 0;
        if (b && !readSlots(cloud))
            revision[1] = 0;
        if (totalSlots > 1)
            qsort(slots, totalSlots, sizeof(Slot), byTime);
        indexAgenda();
    }
    if (day != selectedDay)
    {
        selectedDay = day;
        page = 0;
    }
    firstSlot = dayStart[day];
    slotCount = dayStart[day + 1] - firstSlot;
    unknown = linked && !revision[1];
    for (int i = 1; i <= 31; i++)
        events[i] = max(events[i], dayStart[i + 1] - dayStart[i]);
    page = min(page, max(0, (slotCount - 1) / 3));
}
