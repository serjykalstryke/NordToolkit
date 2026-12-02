#include <iostream>
#include <stdexcept>

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkSurface.h"
#include "include/core/SkTypeface.h"
#include "include/ports/SkTypeface_win.h"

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
        throw std::runtime_error(name);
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

    auto manager = SkFontMgr_New_DirectWrite();

    check(bool(manager), "DirectWrite font manager");

    check(manager->countFamilies() > 0,
          "Windows font discovery");

    auto systemFont = manager->matchFamilyStyle(
        "Segoe UI", SkFontStyle());

    check(bool(systemFont), "Windows system typeface");

    auto lora = manager->makeFromFile(
        "nord_smoke/Lora-Regular.ttf");

    check(bool(lora), "Bundled Nord Lora typeface");

    auto collection = sk_make_sp<FontCollection>();

    collection->setDefaultFontManager(
        manager, "Segoe UI");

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
    builder->addText("Nord Toolkit - Windows");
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

    std::cout << "ALL WINDOWS SKIA TESTS PASSED\n";

    return 0;
}
