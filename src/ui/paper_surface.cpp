#include "ui/paper_surface.h"
#include "ui/control_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "include/core/SkImage.h"
#include "include/core/SkPixmap.h"

#include "ui/image.h"
#include "ui/painter.h"
#include "ui/softglass_palette.h"

namespace nord::ui {
namespace {

constexpr int tileSize = 512;

uint32_t noise(int x, int y)
{
    const uint32_t px = uint32_t(x) & (tileSize - 1);
    const uint32_t py = uint32_t(y) & (tileSize - 1);

    uint32_t n = px * 374761393u +
                 py * 668265263u + 137u;

    n = (n ^ (n >> 13)) * 1274126177u;

    return n ^ (n >> 16);
}

double sample(int x, int y)
{
    return double(noise(x, y) & 65535u)
        / 65535. - .5;
}

Color shade(Color color, double amount)
{
    auto channel = [amount](int value) {
        return static_cast<uint8_t>(
            std::clamp(
                std::lround(value + amount),
                0L, 255L));
    };

    return {
        channel(color.r),
        channel(color.g),
        channel(color.b),
        255
    };
}

double finiteClamp(
    double value,
    double minimum,
    double maximum,
    double fallback)
{
    return std::isfinite(value)
        ? std::clamp(value, minimum, maximum)
        : fallback;
}

sk_sp<SkImage> makePaperGrain()
{
    Image image(tileSize, tileSize);

    for (int y = 0; y < tileSize; ++y) {
        for (int x = 0; x < tileSize; ++x) {

            // Fine surface tooth.
            const double grain = sample(x, y) * 19.;

            // Elongated, irregular fibers.
            double fibers = 0.;

            for (int i = 0; i < 5; ++i) {
                if (noise(x - i, y - i / 3) % 137u == 0)
                    fibers -= 15. * (1. - i / 6.);

                if (noise(x + i, y + i / 2) % 193u == 0)
                    fibers += 12. * (1. - i / 6.);
            }

            // Low-amplitude variations in fiber density.
            const double density =
                3. * sample(x / 3, y / 3);

            const double value =
                grain + fibers + density;

            const auto alpha = static_cast<uint8_t>(
                std::clamp(
                    std::lround(std::abs(value)),
                    0L, 45L));

            const uint8_t tone = value >= 0
                ? 255 : 0;

            image.setPixel(
                x, y,
                Color{tone, tone, tone, alpha});
        }
    }

    const SkPixmap pixels(
        SkImageInfo::Make(
            tileSize, tileSize,
            kBGRA_8888_SkColorType,
            kUnpremul_SkAlphaType),
        image.bits(),
        tileSize * sizeof(uint32_t));

    return SkImages::RasterFromPixmapCopy(pixels);
}

const SkImage* paperGrain()
{
    static const auto image = makePaperGrain();

    return image.get();
}

double stockTexture(PaperStock stock)
{
    switch (stock) {
    case PaperStock::Office:
        return .40;

    case PaperStock::Drawing:
        return 1.;

    case PaperStock::Manuscript:
    default:
        return .82;
    }
}

} // namespace

namespace detail {

void paintBuiltinPaperSurface(
    Painter& p,
    RectF rect,
    const PaperStyle& style,
    const Theme& theme)
{
    if (rect.width < 2. || rect.height < 2.)
        return;

    const auto paper = theme.palette
        ? softGlassColors(*theme.palette, theme.darkMode).paper
        : theme.secondBackground;

    const auto border = theme.palette
        ? softGlassColors(*theme.palette, theme.darkMode).border
        : theme.text.withAlpha(.20);

    Color base = style.color.value_or(paper);

    base.a = 255;

    const double radius = finiteClamp(
        style.cornerRadius, 0.,
        std::min(rect.width, rect.height) / 2.,
        0.);

    const double thickness = finiteClamp(
        style.thickness, 0., 8., 1.5);

    if (theme.reduceTransparency) {
        p.fillRoundedRect(rect, radius, base);

        if (style.edge) {
            p.strokeRoundedRect(
                rect, radius, border);
        }

        return;
    }

    // A broad ambient shadow and a tighter
    // contact shadow ground the sheet.
    if (style.shadow) {
        p.drawShadow(
            rect, radius, 7.,
            Color::rgb(0x000000).withAlpha(.20),
            {0., 4.});

        p.drawShadow(
            rect, radius, 1.5,
            Color::rgb(0x000000).withAlpha(.27),
            {0., 1.5});
    }

    // The exposed thickness of the paper stock.
    if (thickness > 0.) {
        auto underside = rect;
        underside.y += thickness;

        p.fillRoundedRect(
            underside, radius,
            shade(base, -16.));
    }

    // Diffuse matte lighting, not a glass reflection.
    p.fillRoundedRect(
        rect, radius,
        LinearGradient::vertical(
            rect,
            shade(base, 3.),
            shade(base, -3.)));

    const double texture =
        finiteClamp(style.texture, 0., 1., 1.)
        * stockTexture(style.stock);

    if (texture > 0.) {
        p.save();

        p.clipRoundedRect(rect, radius);
        p.multiplyOpacity(texture);

        const auto clip = p.clipBounds();

        const double firstX = rect.x +
            std::max(0., std::floor(
                (clip.x - rect.x) / tileSize))
            * tileSize;

        const double firstY = rect.y +
            std::max(0., std::floor(
                (clip.y - rect.y) / tileSize))
            * tileSize;

        const auto* grain = paperGrain();

        for (double y = firstY;
             y < std::min(rect.bottom(), clip.bottom());
             y += tileSize) {

            for (double x = firstX;
                 x < std::min(rect.right(), clip.right());
                 x += tileSize) {

                p.drawImage(
                    grain,
                    RectF{x, y, tileSize, tileSize});
            }
        }

        p.restore();
    }

    if (style.edge) {
        p.strokeRoundedRect(
            rect, radius,
            shade(base, -17.));

        if (rect.width > 2. * radius + 4.) {
            p.drawHorizontalLine(
                rect.x + radius + 1.,
                rect.y + 1.,
                rect.width - 2. * radius - 2.,
                shade(base, 9.).withAlpha(.65));
        }
    }
}

} // namespace detail

void paintPaperSurface(
    Painter& painter,
    RectF rect,
    const PaperStyle& style,
    const Theme& theme)
{
    controlRenderersFor(theme).paintPaperSurface(
        painter, rect, style, theme);
}

PaperSurface::PaperSurface(PaperStyle style)
    : m_style(std::move(style))
{
}

void PaperSurface::setPaperStyle(PaperStyle style)
{
    m_style = std::move(style);

    requestPaint();
}

RectF PaperSurface::visualRect() const
{
    return localRect().adjusted(
        -25., -25., 25., 30.);
}

void PaperSurface::paint(Painter& painter)
{
    paintPaperSurface(
        painter, localRect(), m_style);
}

} // namespace nord::ui
