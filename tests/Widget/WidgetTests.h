static void dump(int k, LPCSTR name)
{
    draw(k);
    FILE *out = fopen(name, "wb");
    BITMAPFILEHEADER fh = {0x4d42, 54 + sw * sh * 4, 0, 0, 54};
    BITMAPINFOHEADER info = {40, sw, -sh, 1, 32, BI_RGB};
    fwrite(&fh, 14, 1, out);
    fwrite(&info, 40, 1, out);
    for (int y = 0; y < sh; y++)
        fwrite(pix + y * capw, 4, sw, out);
    fclose(out);
}
static int check()
{
    wsprintf(ini, L"%s\\Dusk-qa-%lu.ini", dir, GetCurrentProcessId());
    Sleep(1050);
    sample();
    year = 2026;
    month = 12;
    day = 21;
    scan();
    if (slotCount != 4 || events[16] != 3 || slots[firstSlot].start != -1)
        return 8;
    selectDate(291, 366);
    if (page != 1)
        return 9;
    selectDate(226, 366);
    if (page != 0)
        return 10;
    p[2].visible = 1;
    dump(0, "monitor.bmp");
    dump(1, "calendar.bmp");
    dump(2, "controls.bmp");
    RECT a = {0, 0, 1920, 1080};
    pin(0, 1512, 4, a, 1);
    if (p[0].x != 1520 || p[0].y != 0)
        return 2;
    pin(1, 1516, 269, a, 1);
    if (p[1].x != 1520 || p[1].y != 270)
        return 3;
    tab = 1;
    slider = 0;
    adjust(200);
    if (p[1].fade != 50 || p[0].fade != 10)
        return 4;
    slider = 1;
    adjust(370);
    if (p[1].scale != 170)
        return 5;
    p[1].theme = 1;
    dump(1, "big.bmp");
    adjust(30);
    dump(1, "small.bmp");
    p[0].x = p[1].x = -12000;
    p[0].visible = p[1].visible = 0;
    tab = 0;
    clickSettings(355, 134);
    tab = 1;
    clickSettings(355, 134);
    if (!p[0].visible || !p[1].visible)
        return 6;
    p[0].x = -1700;
    p[0].y = 135;
    saveAll();
    if (get(0, L"x", 0) != -1700 || get(1, L"fade", 0) != 50)
        return 7;
    DeleteFile(ini);
    DWORD start = GetTickCount();
    for (int i = 0; i < 100; i++)
    {
        tick++;
        frameOnly = previous == 0;
        draw(0);
        frameOnly = 0;
    }
    FILE *f = fopen("result.txt", "w");
    fprintf(f, "100 frames %lu ms", GetTickCount() - start);
    fclose(f);
    return 0;
}
