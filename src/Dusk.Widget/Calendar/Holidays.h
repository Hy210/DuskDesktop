#pragma once
// Korea.inc is shared with the WPF editor. Keep records sorted by YYYYMMDD.
typedef struct
{
    int date;
    LPCWSTR label, name;
} Holiday;

#define HOLIDAY(key, label, name) {key, L##label, L##name},
static const Holiday holidays[] = {
#include "Korea.inc"
};
#undef HOLIDAY

static const Holiday *holiday(int y, int m, int d)
{
    int key = y * 10000 + m * 100 + d;
    int lo = 0, hi = ARRAYSIZE(holidays);
    while (lo < hi)
    {
        int mid = (lo + hi) / 2;
        if (holidays[mid].date == key)
            return &holidays[mid];
        if (holidays[mid].date < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}
