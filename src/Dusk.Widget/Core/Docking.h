static int width(int i)
{
    return span(&p[i], panelWidth(i));
}
static int height(int i)
{
    return span(&p[i], panelHeight(i));
}
static RECT work(POINT point)
{
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfo(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &m);
    return m.rcWork;
}
static void contain(int k, RECT a)
{
    Panel *t = &p[k];
    t->x = clamp(t->x, a.left, max(a.left, a.right - width(k)));
    t->y = clamp(t->y, a.top, max(a.top, a.bottom - height(k)));
}
static void pin(int k, int x, int y, RECT a, int attach)
{
    Panel *t = &p[k], *b = &p[1 - k];
    int w = width(k), h = height(k);
    if (attach)
    {
        int r = b->x + width(1 - k), d = b->y + height(1 - k);
        if (b->visible)
        {
            if (y + h >= b->y - 30 && y <= d + 30)
            {
                if (abs(x - r - 12) < 19)
                    x = r + 12;
                else if (abs(x + w + 12 - b->x) < 19)
                    x = b->x - w - 12;
                else if (abs(x - b->x) < 15)
                    x = b->x;
                else if (abs(x + w - r) < 15)
                    x = r - w;
            }
            if (x + w >= b->x - 30 && x <= r + 30)
            {
                if (abs(y - d - 12) < 19)
                    y = d + 12;
                else if (abs(y + h + 12 - b->y) < 19)
                    y = b->y - h - 12;
                else if (abs(y - b->y) < 15)
                    y = b->y;
                else if (abs(y + h - d) < 15)
                    y = d - h;
            }
        }
        if (abs(x - a.left) < 20)
            x = a.left;
        if (abs(x + w - a.right) < 20)
            x = a.right - w;
        if (abs(y - a.top) < 20)
            y = a.top;
        if (abs(y + h - a.bottom) < 20)
            y = a.bottom - h;
    }
    t->x = x;
    t->y = y;
}
static void resize(int k, int scale, int mode)
{
    Panel *t = &p[k];
    int w = width(k), h = height(k);
    POINT c = {t->x + w / 2, t->y + h / 2};
    RECT a = work(c);
    Panel *b = &p[1 - k];
    t->scale = clamp(scale, 70, 170);
    layout[k] = mode;
    int above = snap && b->visible && t->y == b->y + height(1 - k) + 12 && abs(t->x - b->x) < w;
    int left = snap && b->visible && t->x == b->x + width(1 - k) + 12 && abs(t->y - b->y) < h;
    int below = snap && b->visible && t->y + h + 12 == b->y && abs(t->x - b->x) < w;
    int right = snap && b->visible && t->x + w + 12 == b->x && abs(t->y - b->y) < h;
    if (snap)
    {
        if (t->x + w == a.right || (b->visible && (t->x + w + 12 == b->x || t->x + w == b->x + width(1 - k))))
            t->x += w - width(k);
        if (t->y + h == a.bottom || (b->visible && (t->y + h + 12 == b->y || t->y + h == b->y + height(1 - k))))
            t->y += h - height(k);
    }
    contain(k, a);
    if (above && t->y < b->y + height(1 - k) + 12)
    {
        b->y = t->y - height(1 - k) - 12;
        if (b->y < a.top)
        {
            b->y = a.top;
            b->x = t->x >= a.left + width(1 - k) + 12 ? t->x - width(1 - k) - 12 : t->x + width(k) + 12;
        }
        contain(1 - k, a);
        draw(1 - k);
    }
    if (left && t->x < b->x + width(1 - k) + 12)
    {
        b->x = t->x - width(1 - k) - 12;
        contain(1 - k, a);
        draw(1 - k);
    }
    if (below && b->y != t->y + height(k) + 12)
    {
        if (t->y + height(k) + 12 + height(1 - k) > a.bottom)
            t->y = max(a.top, a.bottom - height(k) - 12 - height(1 - k));
        b->y = t->y + height(k) + 12;
        if (b->y + height(1 - k) > a.bottom)
        {
            b->y = a.bottom - height(1 - k);
            b->x = t->x > a.left + width(1 - k) + 12 ? t->x - width(1 - k) - 12 : t->x + width(k) + 12;
        }
        contain(1 - k, a);
        draw(1 - k);
    }
    if (right)
    {
        b->x = t->x + width(k) + 12;
        contain(1 - k, a);
        draw(1 - k);
    }
}
