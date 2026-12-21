#include <windows.h>
#include "Metrics.h"
#include <pdh.h>
#include <stdlib.h>

static PDH_HQUERY query;
static PDH_HCOUNTER gpu;
void metricsOpen(void)
{
    PdhOpenQuery(NULL, 0, &query);
    PdhAddEnglishCounter(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu);
}
void metricsClose(void)
{
    if (query)
        PdhCloseQuery(query);
}
static int gpuLoad()
{
    if (!gpu || PdhCollectQueryData(query))
        return -1;
    DWORD bytes = 0, n = 0;
    PdhGetFormattedCounterArray(gpu, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &bytes, &n, NULL);
    if (!bytes)
        return -1;
    PDH_FMT_COUNTERVALUE_ITEM *arr = malloc(bytes);
    if (!arr || PdhGetFormattedCounterArray(gpu, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &bytes, &n, arr))
    {
        free(arr);
        return -1;
    }
    struct
    {
        WCHAR *name;
        double v;
    } engines[256] = {0};
    int count = 0;
    double peak = -1;
    for (DWORD i = 0; i < n; i++)
    {
        WCHAR *s = wcsstr(arr[i].szName, L"luid");
        if (!s || arr[i].FmtValue.CStatus > 1)
            continue;
        int j = 0;
        while (j < count && wcscmp(s, engines[j].name))
            j++;
        if (j == 256)
            continue;
        if (j == count)
            engines[count++].name = s;
        double v = engines[j].v += arr[i].FmtValue.doubleValue;
        if (v > peak)
            peak = v;
    }
    free(arr);
    return peak < 0 ? -1 : peak > 100 ? 100 : (int)(peak + .5);
}
void metricsSample(int usage[3])
{
    static ULONGLONG idle, total;
    ULARGE_INTEGER a, b, c;
    GetSystemTimes((FILETIME *)&a, (FILETIME *)&b, (FILETIME *)&c);
    ULONGLONG sum = b.QuadPart + c.QuadPart;
    if (sum > total)
        usage[0] = (int)(100.5 - 100. * (a.QuadPart - idle) / (sum - total));
    total = sum;
    idle = a.QuadPart;
    MEMORYSTATUSEX mem = {sizeof(mem)};
    GlobalMemoryStatusEx(&mem);
    usage[1] = mem.dwMemoryLoad;
    usage[2] = gpuLoad();
}
