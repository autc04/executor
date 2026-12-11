/* The Palette Manager's animated entries (quickdraw/qPaletteMgr.cpp), on
 * an 8-bit screen.  Native only: it changes the screen's depth. */

#include "gtest/gtest.h"

#include <CQuickDraw.h>
#include <MemoryMgr.h>
#include <WindowMgr.h>
#include <quickdraw/cquick.h>

using namespace Executor;

namespace
{
/* An 8-bit screen for one test, and the 1-bit one back after it. */
struct EightBitScreen
{
    EightBitScreen() { EXPECT_EQ(noErr, SetDepth(LM(MainDevice), 8, 0, 0)); }
    ~EightBitScreen() { SetDepth(LM(MainDevice), 1, 0, 0); }
};

RGBColor screenColor(int index)
{
    CTabHandle ctab = PIXMAP_TABLE(GD_PMAP(LM(MainDevice)));
    return CTAB_TABLE(ctab)[index].rgb;
}

bool same(const RGBColor &a, const RGBColor &b)
{
    return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

/* A window whose palette animates entries 16 to 31 at those screen
 * entries (pmAnimated + pmExplicit), as Out of This World sets it up. */
struct AnimatedWindow
{
    WindowPtr window;
    PaletteHandle palette;

    AnimatedWindow()
    {
        Rect r = { 50, 50, 150, 250 };
        static unsigned char title[] = "\004Test";
        /* Visible and in front: ActivatePalette acts on the front window. */
        window = NewCWindow(nullptr, &r, title, true, documentProc, (WindowPtr)-1, false, 0);
        palette = NewPalette(256, nullptr, 0, 0);
        for(int entry = 16; entry < 32; entry++)
            SetEntryUsage(palette, entry, pmAnimated | pmExplicit, 0);
        NSetPalette(window, palette, pmAllUpdates);
        ActivatePalette(window);
    }
    ~AnimatedWindow()
    {
        DisposeWindow(window);
        DisposePalette(palette);
    }
};
}

TEST(PaletteManager, animatingAnEntryChangesTheScreen)
{
    EightBitScreen screen;
    AnimatedWindow w;
    RGBColor red = { 0xFFFF, 0, 0 };
    AnimateEntry(w.window, 16, &red);
    EXPECT_TRUE(same(red, screenColor(16)));
}

TEST(PaletteManager, anAnimatedEntryStaysAnimatedAfterSetEntryColor)
{
    /* Games set an animated entry's color with SetEntryColor and then show
     * it with AnimateEntry or AnimatePalette, frame after frame, without
     * activating the palette again: the entry keeps its screen entry. */
    EightBitScreen screen;
    AnimatedWindow w;
    RGBColor green = { 0, 0xFFFF, 0 }, blue = { 0, 0, 0xFFFF };
    SetEntryColor(w.palette, 17, &green);
    AnimateEntry(w.window, 17, &blue);
    EXPECT_TRUE(same(blue, screenColor(17)));

    /* AnimatePalette, from a color table, likewise. */
    CTabHandle ctab = (CTabHandle)NewHandleClear(sizeof(ColorTable) + 15 * sizeof(ColorSpec));
    (*ctab)->ctSize = 15;
    for(int i = 0; i < 16; i++)
        CTAB_TABLE(ctab)[i].rgb = RGBColor{ uint16_t(0x1000 * i), 0x8000, 0x4000 };
    for(int entry = 16; entry < 32; entry++)
        SetEntryColor(w.palette, entry, &green);
    AnimatePalette(w.window, ctab, 0, 16, 16);
    for(int i = 0; i < 16; i++)
        EXPECT_TRUE(same(CTAB_TABLE(ctab)[i].rgb, screenColor(16 + i))) << "entry " << 16 + i;
    DisposeHandle((Handle)ctab);
}
