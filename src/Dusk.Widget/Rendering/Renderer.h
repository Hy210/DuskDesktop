// Premultiplied BGRA, drawing coordinates in 400-unit panels.
typedef unsigned int Color;
typedef struct
{
    HWND hwnd;
    int x, y, scale, fade, theme, visible, h;
    LPCWSTR key;
} Panel;
static Panel p[3] = {
    {.h = 258, .key = L"monitor"}, {.h = 520, .key = L"calendar"}, {.scale = 100, .h = 604, .key = L"controls"}};
static int panelWidth(int k)
{
    return k < 2 && layout[k] != NORMAL ? 280 : 400;
}
static int panelHeight(int k)
{
    if (k == 2 || layout[k] == NORMAL)
        return p[k].h;
    return layout[k] == COMPACT ? (k ? 292 : 172) : (k ? 108 : 92);
}
static Color palette[][4] = {{0x101326, 0x82f5ec, 0xa999ff, 0xff96d6},
                             {0x1c1020, 0xffba83, 0xff7e9d, 0xd399ff},
                             {0x081a21, 0xa7ffd6, 0x47d7ed, 0x83aaff},
                             {0x171816, 0xfce6a1, 0xfab76c, 0xb9e395},
                             {0x121722, 0xe2ebff, 0xb4c5e2, 0x92acda}};
static LPCWSTR themes[] = {L"오로라", L"선셋", L"라군", L"앰버", L"실버"};
static int tab, sw, sh, capw, caph, events[32], snap = 1;
static double scale;
static Color *pal;
#define INK 0xf6f8ff
#define DIM 0xabb5ce
#define DARK 0x0e1220
static int clamp(int a, int l, int r)
{
    return a < l ? l : a > r ? r : a;
}
static int q(double v)
{
    return (int)round(v * scale);
}
static int span(Panel *a, int n)
{
    return (a->scale * n + 50) / 100;
}
#include "Surfaces.h"
static Color mul(Color c, unsigned a)
{
    return ((((c & 0xff00ff) * a) >> 8) & 0xff00ff) | ((((c >> 8) & 0xff00ff) * a) & 0xff00ff00);
}
static Color mix(Color a, Color b, int n)
{
    return mul(a, 256 - n) + mul(b, n);
}
static int stripTop, stripBottom, motionStyle;
static void dot(int x, int y, Color c, int a)
{
    if (stripBottom && layout[0] == COMPACT && motionStyle != 0)
        x = (int)(x * .7);
    if (stripBottom && (y < stripTop || y >= stripBottom))
        return;
    if ((unsigned)x >= sw || (unsigned)y >= sh || a < 1)
        return;
    Color *d = pix + y * capw + x;
    *d = a >= 255 ? c | 0xff000000 : mix(*d, c | 0xff000000, a + 1);
}
static void rect(double x, double y, double w, double h, double r, Color c, int opacity)
{
    double cx = (x + w * .5) * scale, cy = (y + h * .5) * scale, rx = (w * .5 - r) * scale, ry = (h * .5 - r) * scale;
    for (int j = q(y) - 1; j <= q(y + h); j++)
        for (int i = q(x) - 1; i <= q(x + w); i++)
        {
            double u = fmax(0, fabs(i + .5 - cx) - rx), v = fmax(0, fabs(j + .5 - cy) - ry);
            double a = r * scale + .5 - sqrt(u * u + v * v);
            dot(i, j, c, a >= 1 ? opacity : (int)(a * opacity));
        }
}
static void disc(double x, double y, double r, Color c)
{
    rect(x - r, y - r, r * 2, r * 2, r, c, 255);
}
static void drawTextLine(int x, int y, int sz, LPCWSTR s, Color col, int weight, int align, int limit)
{
    int kr = 0;
    for (LPCWSTR t = s; *t; t++)
        if (*t >= 0xac00 && *t <= 0xd7af)
            kr = 1;
    int zoom = scale > 1.25 ? 2 : 3;
    HFONT f = CreateFont(-round(sz * scale * zoom), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                         ANTIALIASED_QUALITY, 0, kr ? L"Noto Sans KR" : L"Segoe UI");
    HGDIOBJ old = SelectObject(letters, f);
    SIZE m;
    GetTextExtentPoint32(letters, s, lstrlen(s), &m);
    WCHAR clipped[74];
    if (limit && m.cx > q(limit) * zoom)
    {
        SIZE tail;
        int keep = 0;
        GetTextExtentPoint32(letters, L"…", 1, &tail);
        GetTextExtentExPoint(letters, s, lstrlen(s), max(0, q(limit) * zoom - tail.cx), &keep, NULL, &m);
        keep = min(keep, 72);
        if (keep && IS_HIGH_SURROGATE(s[keep - 1]))
            keep--;
        lstrcpyn(clipped, s, keep + 1);
        lstrcat(clipped, L"…");
        s = clipped;
        GetTextExtentPoint32(letters, s, lstrlen(s), &m);
    }
    int w = min(MW / zoom, (m.cx + zoom - 1) / zoom + 2), h = min(MH / zoom, (m.cy + zoom - 1) / zoom + 2);
    int x0 = q(x) - (align == 1 ? w / 2 : align == 2 ? w : 0), y0 = q(y) - h / 2;
    for (int top = 0; top < h; top += MASK_ROWS / zoom)
    {
        int rows = min(h - top, MASK_ROWS / zoom);
        RECT bounds = {0, 0, w * zoom, rows * zoom};
        ExtTextOut(letters, 0, -top * zoom, ETO_OPAQUE | ETO_CLIPPED, &bounds, s, lstrlen(s), NULL);
        GdiFlush();
        for (int j = 0; j < rows; j++)
            for (int i = 0; i < w; i++)
            {
                int a = 0;
                for (int v = 0; v < zoom; v++)
                    for (int u = 0; u < zoom; u++)
                        a += mask[(j * zoom + v) * MW + i * zoom + u] & 255;
                if (a)
                    dot(x0 + i, y0 + top + j, col, min(255, a * 11 / (10 * zoom * zoom)));
            }
    }
    SelectObject(letters, old);
    DeleteObject(f);
}
static void txt(int x, int y, int sz, LPCWSTR s, Color col, int weight, int align)
{
    drawTextLine(x, y, sz, s, col, weight, align, 0);
}
#define center(x, y, z, s, c) txt(x, y, z, s, c, 600, 1)
static void dots(int y)
{
    for (int i = -1; i <= 1; i++)
        disc(366 + i * 7, y, 1.7, DIM);
}
static void backdrop(Panel *a)
{
    int alpha = max(1, (100 - a->fade) * 255 / 100);
    for (int j = frameOnly ? q(100) : 0; j < (frameOnly ? q(155) : sh); j++)
    {
        double v = j / (double)sh;
        Color l = mix(pal[0], pal[2], (int)(26 * (1 - v) * (1 - v)));
        Color r = mix(pal[0], pal[1], (int)(15 * v * v));
        for (int i = 0; i < sw; i++)
        {
            Color c = mix(l, r, 256 * i / sw);
            pix[j * capw + i] = mul(c, alpha + 1) | ((Color)alpha << 24);
        }
    }
}
static void wave(int y, int height, double time)
{
    for (int i = 0; i < sw; i++)
    {
        double u = i / (double)sw, t = u * 6.283185;
        Color a = u < .52 ? mix(pal[1], pal[2], u * 490) : mix(pal[2], pal[3], (u - .52) * 532);
        double b = sin(t * 1.28 + time) * .46 + cos(t * 1.9 - time * .6) * .15;
        double d = cos(t * 1.56 - time * .72) * .38 + sin(t * .8 + time) * .24;
        double peak = (y + height * b) * scale;
        int lo = q(100), hi = q(155);
        for (int j = -q(height); j <= q(height); j++)
        {
            int pos = (int)peak + j;
            if (pos < lo || pos >= hi)
                continue;
            double v = j / (scale * height);
            double fade = fmin(1, fmin(pos - lo, hi - pos) / (9 * scale));
            dot(i, pos, a, (int)(fade * 94 / (1 + 34 * v * v)));
        }
        for (int k = 0; k < 23; k++)
        {
            double f = k / 22., z = (y + height * (b * (1 - f) + d * f + .48 * f * (1 - f))) * scale;
            int strength = k == 0 ? 255 : k == 22 ? 189 : 92 - k;
            if (k == 0 && i % 71 == 0)
                disc(i / scale, z / scale, 1.3, a);
            dot(i, (int)z, a, (1 - (z - floor(z))) * strength);
            dot(i, (int)z + 1, a, (z - floor(z)) * strength);
        }
    }
}
static LPCWSTR motionNames[] = {L"빛결", L"리듬", L"유성", L"나선", L"반딧불"};
#define MOTION_COUNT ((int)ARRAYSIZE(motionNames))
static Color tint(double u)
{
    return u < .5 ? mix(pal[1], pal[2], u * 512) : mix(pal[2], pal[3], (u - .5) * 512);
}
static void spark(double x, double y, double r, Color c, int alpha)
{
    rect(x - r * 3, y - r * 3, r * 6, r * 6, r * 3, c, alpha / 10);
    rect(x - r, y - r, r * 2, r * 2, r, c, alpha);
}
// Keep all animated pixels inside the partial redraw strip [100, 155).
static void motionGraphic(void)
{
    double t = tick * .04;
    stripTop = q(100);
    stripBottom = q(155);
    switch (motionStyle)
    {
    case 1:
        for (int i = 0; i < 61; i++)
        {
            double u = i / 60., x = 20 + 360 * u;
            double beat = sin(i * .27 - t * 3) + .65 * cos(i * .51 + t * 4.5) + .35 * sin(i * 1.2 + t);
            double h = 2 + (3 + 9 * fabs(beat)) * sin(u * 3.141593);
            rect(x - 1.7, 127 - h, 3.4, 2 * h, 1.7, tint(u), 224);
            disc(x, 123 - h, 1, tint(u));
        }
        break;
    case 2:
        for (int i = 0; i < 17; i++)
        {
            double x = fmod(i * 173. + t * (76 + i % 5 * 24), 500) - 12;
            double y = 111 + i * 19 % 26 + (400 - x) * .022;
            Color c = tint((i % 7) / 6.);
            for (int j = 0; j < 48; j++)
            {
                double a = 1 - j / 48.;
                rect(x + j, y - j * .16, 1.5, 1.3, .6, c, 175 * a * a);
            }
            spark(x, y, 1.6, c, 255);
        }
        break;
    case 3:
        for (int i = 0; i <= 60; i++)
        {
            double x = 20 + i * 6, phase = i * .24 - t * 2, h = 17 * sin(phase);
            if (i % 2 == 0)
                rect(x - .5, 127 - fabs(h), 1, 2 * fabs(h), 0, pal[2], 95);
            for (int side = -1; side <= 1; side += 2)
            {
                double depth = cos(phase) * side;
                spark(x, 127 + side * h, 1.9 + .7 * depth, pal[2 + side], 180 + 75 * depth);
            }
        }
        break;
    case 4:
        for (int i = 0; i < 94; i++)
        {
            double x = fmod(i * 137. + t * (4 + i % 6), 420) - 10;
            double y = 127 + 13 * sin(i * 5.2 + t * .6) + 6 * cos(i * .81 - t);
            double light = .5 + .5 * sin(i * 3.7 + t * (1 + i % 4));
            spark(x, y, .7 + light * (1 + .25 * (i % 3)), tint((x + 10) / 420), 50 + 205 * light);
        }
        break;
    default:
        wave(127, 39, t);
    }
    stripBottom = 0;
}
static void orbit()
{
    // Gradient planet with an inclined orbital path, drawn only on full refresh.
    for (int y = q(4); y < q(100); y++)
        for (int x = q(178); x < q(380); x++)
        {
            double u = x / scale - 261, v = y / scale - 57, r = sqrt(u * u + v * v);
            double d = sqrt((u + 7) * (u + 7) + (v + 6) * (v + 6));
            double t = (v + .24 * u) / 14.0;
            double orbit = fabs(sqrt(u * u / 5700 + t * t) - 1) * 14;
            int glow = (int)(65 / (1 + .005 * (r - 31) * (r - 31)) * fmin(1, (100 - y / scale) / 12));
            dot(x, y, pal[2], glow);
            if (r < 33)
            {
                double f = (v + 33) / 66.;
                Color c = mix(pal[1], pal[2], clamp(f * 256, 0, 256));
                int light = clamp(220 - (int)(d * 5), 20, 224);
                dot(x, y, c, clamp(light * fmin(1, (33 - r) * scale), 0, 255));
                if (r > 30)
                    dot(x, y, c, clamp((1 - fabs(r - 31.5) / 1.5) * 130, 0, 130));
            }
            if (orbit < 1.2 && (r > 33 || t > 0))
                dot(x, y, pal[3], (1.2 - orbit) * 152);
        }
    disc(198, 80, 2.8, pal[3]);
    disc(312, 19, 1.4, pal[1]);
    disc(175, 49, 1.2, pal[2]);
    disc(323, 77, 1.1, INK);
}
static void monitor()
{
    if (layout[0] != NORMAL)
    {
        int mini = layout[0] == MINI;
        txt(17, 34, mini ? 33 : 39, buf, INK, 650, 0);
        wsprintf(buf, L"%d월 %d일  %c", today.wMonth, today.wDay, L"일월화수목금토"[today.wDayOfWeek]);
        txt(20, 66, 13, buf, DIM, 500, 0);
        for (int i = -1; i <= 1; i++)
            disc(258 + i * 5, 19, 1.4, DIM);
        LPCWSTR labels[] = {L"CPU", L"RAM", L"GPU"};
        for (int i = 0; i < 3; i++)
        {
            int y = 23 + i * (mini ? 23 : 27);
            txt(134, y, 11, labels[i], pal[i + 1], 650, 0);
            rect(166, y - 2, 32, 4, 2, pal[i + 1], 45);
            if (usage[i] > 0)
                rect(166, y - 2, max(4, usage[i] * .32), 4, 2, pal[i + 1], 255);
            wsprintf(buf, L"%d%%", usage[i]);
            txt(239, y, 13, usage[i] < 0 ? L"—" : buf, INK, 600, 2);
        }
        if (!mini)
            motionGraphic();
        return;
    }
    txt(26, 47, 48, buf, INK, 600, 0);
    wsprintf(buf, L"%02d월 %02d일  %c요일", today.wMonth, today.wDay, L"일월화수목금토"[today.wDayOfWeek]);
    txt(29, 87, 14, buf, DIM, 500, 0);
    dots(33);
    orbit();
    motionGraphic();
    LPCWSTR names[] = {L"CPU", L"RAM", L"GPU"};
    for (int k = 0; k < 3; k++)
    {
        int x = 28 + 121 * k;
        Color c = pal[k + 1];
        txt(x, 168, 13, names[k], c, 700, 0);
        wsprintf(buf, L"%d%%", usage[k]);
        txt(x, 198, 29, usage[k] < 0 ? L"—" : buf, INK, 600, 0);
        rect(x, 228, 100, 5, 2.5, c, 42);
        if (usage[k] > 0)
            rect(x, 228, max(5, usage[k]), 5, 2.5, c, 255);
    }
}
#define HOLIDAY_INK 0xff929d
static void summary()
{
    rect(16, 345, 368, 160, 18, pal[2], 21);
    if (pickCount > 1 || exceeded)
    {
        SYSTEMTIME a = unpack(picked[0]), b = unpack(picked[pickCount - 1]);
        int continuous = picked[pickCount - 1] - picked[0] + 1 == pickCount;
        wsprintf(buf, L"%d.%02d.%02d  –  %d.%02d.%02d", a.wYear, a.wMonth, a.wDay, b.wYear, b.wMonth, b.wDay);
        txt(32, 373, 16, exceeded ? L"3,660일 이내로 선택하세요" : buf, INK, 650, 0);
        wsprintf(buf, L"%d일 선택", pickCount);
        txt(365, 373, 14, buf, pal[1], 650, 2);
        txt(32, 405, 13, continuous ? L"기간 · 매일 · 평일 · 개별 등록" : L"선택한 날짜에만 개별 등록", DIM, 500, 0);
        rect(30, 437, 255, 48, 14, pal[1], 230);
        center(158, 460, 16, L"＋  일정 등록", DARK);
        rect(300, 437, 70, 48, 14, pal[2], 42);
        center(335, 460, 14, L"취소", INK);
        return;
    }
    wsprintf(buf, L"%d월 %d일", month, day);
    txt(30, 367, 16, buf, INK, 650, 0);
    wsprintf(buf, L"%d건", slotCount);
    txt(120, 368, 14, slotCount ? buf : L"", pal[1], 650, 0);
    if (slotCount > 3)
    {
        center(225, 365, 21, L"‹", page ? INK : DIM);
        center(293, 365, 21, L"›", page < (slotCount - 1) / 3 ? INK : DIM);
        wsprintf(buf, L"%d / %d", page + 1, (slotCount + 2) / 3);
        center(259, 367, 12, buf, DIM);
    }
    rect(316, 353, 56, 29, 12, pal[1], 44);
    center(344, 367, 14, L"편집", pal[1]);
    const Holiday *h = holiday(year, month, day);
    if (h)
    {
        rect(30, 386, 58, 23, 9, HOLIDAY_INK, 38);
        center(59, 397, 12, year > 2027 ? L"예정" : L"공휴일", HOLIDAY_INK);
        txt(99, 397, 14, h->name, HOLIDAY_INK, 650, 0);
    }
    if (!slotCount)
    {
        center(200, h ? 451 : 435, 14,
               events[day] ? L"일정 상세 정보를 불러오지 못했습니다"
               : unknown   ? L"Google 일정 확인 중"
                           : L"등록된 일정이 없습니다",
               DIM);
        return;
    }
    for (int j = 0; j < 3 && page * 3 + j < slotCount; j++)
    {
        Slot *e = slots + firstSlot + page * 3 + j;
        int y = h ? 426 + j * 30 : 405 + j * 37;
        Color c = e->start < 0 ? pal[3] : (e->cloud & 1) ? pal[1] : pal[2];
        rect(31, y - 9, 3, 18, 1.5, c, 255);
        if (e->start >= 0)
            wsprintf(buf, L"%02d:%02d", e->start / 60, e->start % 60);
        txt(45, y, 14, e->start == -1 ? L"종일" : e->start == -2 ? L"계속" : buf, c, 600, 0);
        int titleWidth = 240;
        if (e == band[day] && e->start == -1)
        {
            int first = day, last = day;
            while (first > 1 && sameSpan(band[first - 1], band[first]))
                first--;
            while (last < days() && sameSpan(band[last], band[last + 1]))
                last++;
            // A month boundary or an overlapping band may hide an endpoint.
            if (!(band[first]->cloud & 2) && !(band[last]->cloud & 4))
            {
                wsprintf(buf, L"%d.%02d – %d.%02d", month, first, month, last);
                txt(368, y, 13, buf, DIM, 500, 2);
                titleWidth = 155;
            }
        }
        drawTextLine(106, y, 15, e->title, INK, 500, 0, titleWidth);
    }
}
static void smallCalendar(void)
{
    int mini = layout[1] == MINI, foot = panelHeight(1) - 25;
    wsprintf(buf, mini ? L"%d월 %d일" : L"%d년 %d월", mini ? month : year, mini ? day : month);
    txt(17, 25, 17, buf, INK, 700, 0);
    rect(124, 13, 41, 24, 12, pal[1], 30);
    center(144, 25, 12, L"오늘", pal[1]);
    center(187, 23, 23, L"‹", INK);
    center(221, 23, 23, L"›", INK);
    for (int i = -1; i <= 1; i++)
        disc(256 + i * 6, 25, 1.6, DIM);
    const Holiday *selected = holiday(year, month, day);
    if (!mini)
    {
        for (int i = 0; i < 7; i++)
        {
            wsprintf(buf, L"%c", L"일월화수목금토"[i]);
            center(32 + 36 * i, 54, 12, buf, i == 0 ? pal[3] : i == 6 ? pal[1] : DIM);
        }
        int off = offset(), base = number(1);
        for (int i = 1; i <= days(); i++)
        {
            int n = off + i - 1, x = 32 + n % 7 * 36, y = 81 + n / 7 * 30;
            int active = pickCount ? hasPick(base + i - 1) : day == i;
            int now = year == today.wYear && month == today.wMonth && i == today.wDay;
            if (active || now)
                rect(x - 15, y - 14, 30, 28, 10, pal[1], active ? 255 : 55);
            wsprintf(buf, L"%d", i);
            center(x, y - (events[i] ? 3 : 1), 14, buf,
                   active ? DARK : holiday(year, month, i) ? HOLIDAY_INK : n % 7 == 0 ? pal[3] : INK);
            int count = min(3, events[i]);
            for (int j = 0; j < count; j++)
                disc(x + 5 * j - (count - 1) * 2.5, y + 8, 1.6, active ? DARK : pal[j + 1]);
        }
    }
    int range = pickCount > 1 || exceeded;
    if (range)
        wsprintf(buf, L"%d일 선택", pickCount);
    else if (mini)
        wsprintf(buf, L"일정 %d건", slotCount);
    else
        wsprintf(buf, L"%d일  ·  일정 %d건", day, slotCount);
    txt(18, mini ? 52 : foot, 13, buf, pal[1], 600, 0);
    if (selected && !range)
        txt(121, mini ? 52 : foot, 12, selected->label, HOLIDAY_INK, 600, 0);
    if (mini)
    {
        LPCWSTR title = slotCount ? slots[firstSlot].title : events[day] ? L"상세 정보 없음" : L"등록된 일정 없음";
        WCHAR shortTitle[24];
        lstrcpyn(shortTitle, title, 13);
        if (lstrlen(title) > 12)
        {
            if (IS_HIGH_SURROGATE(shortTitle[11]))
                shortTitle[11] = 0;
            lstrcat(shortTitle, L"…");
        }
        txt(18, 80, 14, shortTitle, slotCount ? INK : DIM, 600, 0);
    }
    if (range)
        center(164, foot, 13, L"취소", DIM);
    rect(201, foot - 14, 64, 28, 12, pal[1], 40);
    center(233, foot, 13, range ? L"등록" : L"편집", pal[1]);
}
static void calendar()
{
    if (layout[1] != NORMAL)
    {
        smallCalendar();
        return;
    }
    wsprintf(buf, L"%d월", month);
    txt(26, 40, 28, buf, INK, 700, 0);
    wsprintf(buf, L"%d", year);
    txt(month >= 10 ? 94 : 76, 44, 16, buf, DIM, 500, 0);
    rect(196, 25, 54, 30, 15, pal[1], 27);
    center(223, 40, 13, L"오늘", pal[1]);
    center(278, 38, 26, L"‹", INK);
    center(320, 38, 26, L"›", INK);
    dots(40);
    for (int i = 0; i < 7; i++)
    {
        wsprintf(buf, L"%c", L"일월화수목금토"[i]);
        center(50 + 50 * i, 89, 14, buf, i == 0 ? pal[3] : i == 6 ? pal[1] : DIM);
    }
    int off = offset(), base = number(1), pitch = weekHeight();
    int dateY = GRID_TOP + (pitch == 39 ? 10 : 12);
    int laneY = GRID_TOP + (pitch == 39 ? 29 : 35);
    int badge = pitch == 39 ? 18 : 22;
    for (int i = 1; i <= days(); i++)
    {
        int n = off + i - 1, x = 50 + n % 7 * 50, y = dateY + n / 7 * pitch;
        if (pickCount > 1 && n % 7 != 6 && i < days() && hasPick(base + i - 1) && hasPick(base + i))
            rect(x, y - badge / 2, 50, badge, 1, mix(pal[1], pal[2], x * 256 / 400), 85);
    }
    for (int i = 1; i <= days(); i++)
    {
        int n = off + i - 1, x = 50 + n % 7 * 50, y = dateY + n / 7 * pitch;
        int now = year == today.wYear && month == today.wMonth && i == today.wDay;
        const Holiday *h = holiday(year, month, i);
        int active = pickCount ? hasPick(base + i - 1) : i == day;
        if (active || now)
            rect(x - 17, y - badge / 2, 34, badge, badge / 2,
                 active && pickCount > 1 ? mix(pal[1], pal[2], x * 210 / 400) : pal[1], active ? 255 : 65);
        wsprintf(buf, L"%d", i);
        txt(x, y, 16, buf, active ? DARK : h ? HOLIDAY_INK : now ? pal[1] : n % 7 == 0 ? pal[3] : INK,
            active || events[i] || now ? 700 : 500, 1);
        int lane = laneY + n / 7 * pitch;
        if (h && !band[i])
            center(x, lane - 1, lstrlen(h->label) > 3 ? 10 : 11, h->label, HOLIDAY_INK);
        if (h && band[i])
            disc(x - 20, y, 2, HOLIDAY_INK);
        int count = min(3, max(0, events[i] - (band[i] ? 1 : 0)));
        for (int j = 0; j < count; j++)
        {
            if (band[i] || h)
                disc(x + 20, y + (2 * j - count + 1) * 3, 2, pal[j + 1]);
            else
                disc(x + (2 * j - count + 1) * 4, lane - 4, 2.5, pal[j + 1]);
        }
    }
    for (int i = 1; i <= days(); i++)
    {
        if (!band[i])
            continue;
        int n = off + i - 1, x = 50 + n % 7 * 50, y = laneY + n / 7 * pitch, j = i;
        while (j < days() && (off + j - 1) % 7 != 6 && sameSpan(band[j], band[j + 1]))
            j++;
        int width = 42 + 50 * (j - i), height = pitch == 39 ? 16 : 18;
        int left = x - 21, right = left + width;
        Color accent = pal[3];
        rect(left, y - height / 2, width, height, height / 2, mix(0x161932, accent, 61), 255);
        if (j > i)
        {
            if (band[i]->cloud & 2)
                rect(left + 5, y - 1, 7, 2, 1, accent, 255);
            else
                disc(left + 9, y, 2.5, accent);
            if (band[j]->cloud & 4)
                rect(right - 12, y - 1, 7, 2, 1, accent, 255);
            else
                disc(right - 9, y, 2.5, accent);
        }
        drawTextLine(left + width / 2, y - 1, j == i + 1 ? 11 : 12, band[i]->title,
                     mix(accent, INK, 100), 650, 1, width - (j > i ? 28 : 6));
        i = j;
    }
    summary();
}
static void toggle(int y, int on)
{
    rect(326, y - 12, 46, 24, 12, on ? pal[1] : 0x42495f, 255);
    disc(on ? 360 : 338, y, 9, on ? DARK : INK);
}
static void controls()
{
    Panel *a = &p[tab];
    txt(26, 32, 20, L"위젯 설정", INK, 700, 0);
    center(368, 31, 23, L"×", DIM);
    for (int k = 0; k < 2; k++)
    {
        rect(24 + 178 * k, 64, 174, 39, 13, pal[1], tab == k ? 46 : 10);
        center(111 + k * 178, 83, 15, k ? L"캘린더" : L"모니터링", tab == k ? pal[1] : DIM);
    }
    txt(26, 134, 15, L"바탕화면에 표시", INK, 500, 0);
    toggle(134, a->visible);
    LPCWSTR modes[] = {L"기본", L"컴팩트", L"미니"};
    for (int i = 0; i < 3; i++)
    {
        int x = 24 + i * 117, selected = layout[tab] == i;
        rect(x, 158, 112, 40, 12, pal[1], selected ? 235 : 20);
        Color c = selected ? DARK : DIM;
        int w = i ? 15 : 21, h = i == MINI ? 7 : tab ? 21 : 14;
        rect(x + 24 - w * .5, 178 - h * .5, w, h, 3, c, 220);
        center(x + 67, 178, 14, modes[i], c);
    }
    for (int i = 0; i < 2; i++)
    {
        int y = 231 + i * 68, n = i ? a->scale : a->fade;
        txt(26, y, 15, i ? L"배율" : L"배경 투명도", INK, 500, 0);
        wsprintf(buf, L"%d%%", n);
        txt(375, y, 16, buf, pal[1], 600, 2);
        int length = round((i ? n - 70 : n) * 3.4);
        rect(30, y + 25, 340, 5, 2.5, 0x39425c, 255);
        if (length > 4)
            rect(30, y + 25, length, 5, 2.5, pal[1], 255);
        disc(30 + length, y + 27, 9, pal[1]);
        disc(30 + length, y + 27, 4, DARK);
    }
    txt(26, 370, 15, L"색상 테마", INK, 500, 0);
    for (int i = 0; i < 5; i++)
    {
        int x = 54 + i * 73;
        if (i == a->theme)
            disc(x, 407, 18, INK);
        disc(x, 407, 16, pal[0]);
        disc(x, 407, 13, palette[i][1]);
        disc(x + 5, 403, 7, palette[i][2]);
        center(x, 440, 13, themes[i], i == a->theme ? INK : DIM);
    }
    txt(26, 475, 14, L"화면과 위젯에 붙이기", INK, 500, 0);
    toggle(475, snap);
    if (!tab && layout[0] != MINI)
    {
        txt(26, 513, 14, L"모션 그래픽", INK, 500, 0);
        toggle(513, motion);
        for (int i = 0; i < MOTION_COUNT; i++)
        {
            int x = 54 + 73 * i, active = motionStyle == i;
            rect(x - 33, 539, 66, 42, 12, pal[1], active ? 235 : 19);
            center(x, 560, 13, motionNames[i], active ? DARK : DIM);
        }
    }
    else
        txt(26, 513, 13, !tab ? L"미니에서는 모션 그래픽이 표시되지 않습니다." : L"Alt 키를 누른 채 이동하면 자유롭게 배치됩니다.", DIM, 400, 0);
}
static void draw(int k)
{
    Panel *a = &p[k];
    if (!a->visible)
        return;
    scale = a->scale * .01;
    sw = span(a, panelWidth(k));
    sh = span(a, panelHeight(k));
    pal = palette[p[k == 2 ? tab : k].theme];
    if (!ensureCanvas())
        return;
    backdrop(a);
    if (frameOnly)
        motionGraphic();
    else if (k == 0)
    {
        wsprintf(buf, L"%02d:%02d", today.wHour, today.wMinute);
        monitor();
    }
    else if (k == 1)
        calendar();
    else
        controls();
    double r = 24 * scale;
    for (int j = frameOnly ? q(100) : 0; j < (frameOnly ? q(155) : sh); j++)
        for (int i = 0; i < sw; i++)
        {
            int edge = min(min(i, sw - i - 1), min(j, sh - j - 1));
            if (edge > r + 1)
                continue;
            double x = fmax(0, r - min(i, sw - i - 1) - .5), y = fmax(0, r - min(j, sh - j - 1) - .5);
            double dist = r - sqrt(x * x + y * y);
            if (!x || !y)
                dist = edge + .5;
            if (dist < 1.1)
                dot(i, j, INK, 46);
            if (dist < .5)
                pix[j * capw + i] = mul(pix[j * capw + i], clamp((dist + .5) * 256, 0, 256));
        }
    SIZE sz = {sw, sh};
    POINT src = {0}, dst = {a->x, a->y};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    previous = k;
    UpdateLayeredWindow(a->hwnd, NULL, &dst, &sz, canvas, &src, 0, &blend, ULW_ALPHA);
}
