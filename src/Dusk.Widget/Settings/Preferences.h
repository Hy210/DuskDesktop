static void storeInt(int k, LPCWSTR s, int n)
{
    wchar_t tmp[32];
    wsprintf(tmp, L"%d", n);
    WritePrivateProfileString(p[k].key, s, tmp, ini);
}
static int get(int k, LPCWSTR s, int def)
{
    return (int)GetPrivateProfileInt(p[k].key, s, def, ini);
}
static void saveAll()
{
    for (int k = 0; k < 2; k++)
    {
        Panel *t = &p[k];
        storeInt(k, L"x", t->x);
        storeInt(k, L"y", t->y);
        storeInt(k, L"scale", t->scale);
        storeInt(k, L"layout", layout[k]);
        storeInt(k, L"fade", t->fade);
        storeInt(k, L"theme", t->theme);
        storeInt(k, L"visible", t->visible);
    }
    storeInt(2, L"snap", snap);
    storeInt(2, L"motion", motion);
    storeInt(0, L"motionStyle", motionStyle);
}
