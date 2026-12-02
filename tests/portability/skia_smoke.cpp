#include <iostream>
#include <cstdlib>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkSurface.h"
#include "include/core/SkTypeface.h"
#if defined(_WIN32)
#include "include/ports/SkTypeface_win.h"
#elif defined(__APPLE__)
#include "include/ports/SkFontMgr_mac_ct.h"
#else
#error No native font manager configured
#endif

#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"
#include "modules/skparagraph/include/TextStyle.h"
#include "modules/skunicode/include/SkUnicode_icu.h"

static void check(bool condition, const char* name)
{
    if (!condition) {
        std::cerr << "FAIL: " << name << std::endl;
        std::exit(EXIT_FAILURE);
    }

    std::cout << "PASS: " << name << std::endl;
}

int main()
{
    using namespace skia::textlayout;

    auto surface = SkSurfaces::Raster(
        SkImageInfo::MakeN32Premul(640, 480));

    check(bool(surface), "Skia raster surface");

    surface->getCanvas()->clear(SK_ColorRED);

    SkPixmap pixels;

    check(surface->peekPixels(&pixels),
          "Read raster pixels");

    check(pixels.getColor(0, 0) == SK_ColorRED,
          "Rendered pixel matches requested color");

#if defined(_WIN32)
    auto manager = SkFontMgr_New_DirectWrite();
    constexpr const char* systemFamily = "Segoe UI";
#elif defined(__APPLE__)
    auto manager = SkFontMgr_New_CoreText(nullptr);
    constexpr const char* systemFamily = "Helvetica";
#endif

    check(bool(manager), "Native system font manager");

    check(manager->countFamilies() > 0,
          "System font discovery");

    auto systemFont = manager->matchFamilyStyle(
        systemFamily, SkFontStyle());

    check(bool(systemFont), "System typeface");

    auto lora = manager->makeFromFile(
        "nord_smoke/Lora-Regular.ttf");

    check(bool(lora), "Bundled Nord Lora typeface");

    auto collection = sk_make_sp<FontCollection>();

    collection->setDefaultFontManager(
        manager, systemFamily);

    collection->enableFontFallback();

    auto unicode = SkUnicodes::ICU::Make();

    check(bool(unicode), "ICU Unicode services");

    ParagraphStyle paragraphStyle;

    auto builder = ParagraphBuilder::make(
        paragraphStyle, collection, unicode);

    check(bool(builder), "Paragraph builder");

    TextStyle textStyle;

    textStyle.setColor(SK_ColorBLACK);
    textStyle.setFontSize(24);

    builder->pushStyle(textStyle);
    builder->addText("Nord Toolkit - Cross-platform graphics");
    builder->pop();

    auto paragraph = builder->Build();

    check(bool(paragraph), "Paragraph creation");

    paragraph->layout(500);

    check(paragraph->getHeight() > 0,
          "Paragraph layout");

    check(paragraph->getLongestLine() > 0,
          "Text shaping and glyph advances");

    surface->getCanvas()->clear(SK_ColorWHITE);

    paragraph->paint(surface->getCanvas(), 10, 10);

    bool painted = false;

    for (int y = 0; y < 100 && !painted; ++y) {
        for (int x = 0; x < 600; ++x) {
            if (pixels.getColor(x, y) != SK_ColorWHITE) {
                painted = true;
                break;
            }
        }
    }

    check(painted, "Rendered paragraph pixels");

    std::cout << "ALL SKIA GRAPHICS TESTS PASSED\n";

    return 0;
}
