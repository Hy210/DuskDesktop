#pragma once
// Render large glyphs in horizontal strips, retaining 32-bit GDI antialiasing.
#define MW 920
#define MH 248
#define MASK_ROWS 60
static Color *pix;
static Color *mask;
static HDC canvas, letters;
static HBITMAP bitmap, glyphBitmap;
static int frameOnly, previous = -1;

static int openSurfaces(void)
{
    canvas = CreateCompatibleDC(NULL);
    letters = CreateCompatibleDC(NULL);
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), MW, -MASK_ROWS, 1, 32, BI_RGB}};
    glyphBitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&mask, NULL, 0);
    if (!canvas || !letters || !glyphBitmap || !SelectObject(letters, glyphBitmap))
        return 0;
    SetBkColor(letters, 0);
    SetTextColor(letters, 0xffffff);
    return 1;
}

static void closeSurfaces(void)
{
    if (letters) DeleteDC(letters);
    if (canvas) DeleteDC(canvas);
    if (glyphBitmap) DeleteObject(glyphBitmap);
    if (bitmap) DeleteObject(bitmap);
}

static int resizeCanvas(int w, int h)
{
    for (int i = 0; i < 3; i++)
        if (p[i].visible)
        {
            w = max(w, span(&p[i], panelWidth(i)));
            h = max(h, span(&p[i], panelHeight(i)));
        }
    // Avoid reallocating for every small decrease during slider drags.
    int fits = w <= capw && h <= caph;
    if (fits && capw * caph <= w * h * 5 / 4)
        return 1;
    Color *nextPixels = NULL;
    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB}};
    HBITMAP next = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&nextPixels, NULL, 0);
    if (!next || !SelectObject(canvas, next))
    {
        if (next) DeleteObject(next);
        return fits;
    }
    if (bitmap) DeleteObject(bitmap);
    bitmap = next;
    pix = nextPixels;
    capw = w;
    caph = h;
    frameOnly = 0;
    previous = -1;
    return 1;
}
static int ensureCanvas(void)
{
    if (frameOnly && sw <= capw && sh <= caph)
        return 1;
    return resizeCanvas(sw, sh);
}
