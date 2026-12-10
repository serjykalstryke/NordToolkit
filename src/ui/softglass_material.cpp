#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/image.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradient.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace nord::ui {
namespace {

Color mix(Color a, Color b, double t) {
    auto channel = [t](int x, int y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), 255};
}
Color resinFace(SoftGlassMaterial kind, const SoftGlassColors& roles, bool dark) {
    switch (kind) {
    case SoftGlassMaterial::Hovered:
        return mix(
            resinFace(SoftGlassMaterial::Resin, roles, dark),
            roles.rim, .12);

    case SoftGlassMaterial::Engaged: return roles.emission;
    case SoftGlassMaterial::NavEngaged: return roles.navSelection;
    case SoftGlassMaterial::Pressed: return mix(roles.surface,roles.well,.46);
    case SoftGlassMaterial::Inset: return mix(mix(roles.paper,roles.surface,.43),roles.pigment,dark ? .08 : .12);
    case SoftGlassMaterial::Disabled: return mix(roles.rail,roles.matte,.46);
    default: return mix(roles.surface,roles.pigment,dark ? .17 : .46);
    }
}

// A signed-distance bevel supplies a surface normal at every rounded edge.
// The rim reflects one upper-left light, and the transmitted tint deepens
// toward the thick shoulder. Only engaged controls get an internal emitter.

// Optical illumination targets, not replacements for the source pigments.
Color emissionLight(SoftGlassPalette palette)
{
    switch (palette) {
    case SoftGlassPalette::Boreal:
        return Color::rgb(0xC6FF78);
    case SoftGlassPalette::Arctic:
        return Color::rgb(0x88E9FF);
    case SoftGlassPalette::Tundra:
        return Color::rgb(0xFFCA88);
    }
    return Color::rgb(0xFFFFFF);
}

double saturate(double value)
{
    return std::clamp(value, 0., 1.);
}

Image resinImage(int width, int height, int radius,
                 SoftGlassMaterial kind,
                 const SoftGlassColors& r, bool dark,
                 SoftGlassPalette palette,
                 bool compact,
                 bool pigmented)
{
    Image image(width, height);

    const double halfW = width * .5;
    const double halfH = height * .5;

    const double rad = std::clamp<double>(
        radius, 1., std::min(halfW, halfH));

    const double bevel = std::max(
        2., std::min(rad * .85, halfH * .65));

    const bool pressed =
        kind == SoftGlassMaterial::Pressed ||
        kind == SoftGlassMaterial::Inset;

    const bool lit =
        kind == SoftGlassMaterial::Engaged ||
        kind == SoftGlassMaterial::NavEngaged;

    const bool hovered =
        kind == SoftGlassMaterial::Hovered;

    const auto white = Color::rgb(0xFFFFFF);

    const auto deep = mix(
        r.shadow, r.pigment, .25);

    const auto opticalRim = mix(
        r.atmosphere, white, .65);

    const auto emitter = pigmented
        ? mix(r.emission, white, .30)
        : mix(r.emission, emissionLight(palette), .72);

    auto face = resinFace(
        compact && kind == SoftGlassMaterial::Disabled
            ? SoftGlassMaterial::Resin
            : kind,
        r, dark);

    if (pigmented)
        face = mix(face, r.pigment, .48);

    if (dark)
        face = mix(face, deep, .30);

    if (lit)
        face = mix(face, emitter, .45);

    auto* pixels = image.bits();

    for (int y = 0; y < height; ++y) {
        const double v = (y + .5) / height;
        const double py = y + .5 - halfH;

        for (int x = 0; x < width; ++x) {
            const double u = (x + .5) / width;
            const double px = x + .5 - halfW;

            // Signed distance from the rounded silhouette.
            const double qx =
                std::abs(px) - (halfW - rad);

            const double qy =
                std::abs(py) - (halfH - rad);

            const double cx = std::max(qx, 0.);
            const double cy = std::max(qy, 0.);
            const double length = std::hypot(cx, cy);

            const double inside =
                rad - length -
                std::min(0., std::max(qx, qy));

            if (inside <= -.5) {
                *pixels++ = 0;
                continue;
            }

            // Surface normal along the curved shoulder.
            double nx = length > 0
                ? cx / length : (qx > qy ? 1. : 0.);

            double ny = length > 0
                ? cy / length : (qx > qy ? 0. : 1.);

            nx = std::copysign(nx, px);
            ny = std::copysign(ny, py);

            const double incidence =
                nx * -.56 + ny * -.83;

            const double shoulder =
                saturate(1. - inside / bevel);

            const double rim =
                saturate(1. - std::abs(
                    inside - 1.) / 1.8);

            // Broad upper-left reflection.
            const double reflection =
                std::exp(
                    -7. * (u - .23) * (u - .23)
                    -28. * (v - .14) * (v - .14));

            // Narrow, polished lower edge.
            const double returnLight =
                std::exp(
                    -9. * (u - .76) * (u - .76)
                    -38. * (v - .88) * (v - .88));

            // Internal light transmitted through the material.
            const double pool =
                std::exp(
                    -3.2 * (u - .48) * (u - .48)
                    -3.8 * (v - .58) * (v - .58));

            Color tone = face;

            tone = mix(tone, deep,
                saturate(.18 * v + .35 * shoulder));

            if (lit) {
                tone = mix(tone, emitter,
                    saturate(.18 + .76 * pool));

                tone = mix(tone, deep,
                    saturate(.30 * shoulder));
            }

            // Raised bevel versus recessed bevel.
            const double direction =
                incidence * (pressed ? -1. : 1.);

            tone = mix(tone, deep,
                saturate(-direction) * shoulder * .65);

            tone = mix(tone, opticalRim,
                saturate(direction) * shoulder * .68);

            // Thick refractive rim.
            tone = mix(tone, opticalRim,
                rim * (.22 + .55 *
                std::max(0., direction)));

            // Specular reflections on the glossy body.
            const double reflectionStrength =
                pressed ? .20 : hovered ? .63 : .59;

            tone = mix(tone, white,
                saturate(reflection *
                    reflectionStrength));

            tone = mix(tone, opticalRim,
                saturate(returnLight *
                    (pressed ? .14 : .42)));

            // Hover activates the internal light at
            // a low intensity. Selection uses full emission.
            if (hovered) {
                tone = mix(tone, emitter,
                    .12 + .24 * pool);
            }

            if (lit) {
                tone = mix(tone, white,
                    .12 * pool * pool);
            }

            const double coverage =
                saturate(inside + .5);

            // The thinner optical center transmits the
            // housing. Thick shoulders and polished edges
            // absorb and reflect substantially more light.
            double opacity =
                .36 +
                .46 * shoulder +
                .17 * rim +
                .20 * reflection +
                .12 * returnLight;

            if (hovered)
                opacity += .12;

            if (pressed)
                opacity += .12;

            // Internal illumination increases the apparent
            // opacity of the material through emitted light.
            if (lit)
                opacity = .64 + .18 * pool + .12 * shoulder;
            else
                opacity -= .04 * (1. - shoulder);

            if (pigmented)
                opacity += .24 * (1. - shoulder);

            // Compact controls need a stronger internal
            // emitter to remain legible beside their bevels.
            opacity = saturate(opacity);

            if (compact &&
                (kind == SoftGlassMaterial::Resin || hovered)) {

                const double strength = hovered ? .44 : .32;

                const double emissionAlpha =
                    strength * (.75 + .25 * pool);

                const double combinedAlpha =
                    emissionAlpha +
                    opacity * (1. - emissionAlpha);

                tone = mix(tone, emitter,
                    emissionAlpha / combinedAlpha);

                opacity = combinedAlpha;
            }

            tone.a = static_cast<uint8_t>(
                std::lround(
                    coverage * opacity * 255.));

            *pixels++ = tone.argb();
        }
    }

    return image;
}

RectF opticalBodyRect(
    RectF rect, double radius,
    SoftGlassMaterial kind)
{
    radius = std::clamp(radius, 0.,
        std::min(rect.width, rect.height) / 2.);

    const double seam =
        std::clamp(radius * .20, 1.5, 3.5);

    const bool pressed =
        kind == SoftGlassMaterial::Pressed;

    const bool down =
        kind == SoftGlassMaterial::Inset ||
        kind == SoftGlassMaterial::Pressed ||
        kind == SoftGlassMaterial::Engaged ||
        kind == SoftGlassMaterial::NavEngaged;

    return rect.adjusted(
        pressed ? seam * 1.25 : seam,
        pressed ? seam * 2.2 :
            down ? seam * 1.5 : seam * .45,
        pressed ? -seam * 1.25 : -seam,
        pressed ? -seam * .25 :
            down ? -seam * .55 : -seam * 1.3);
}

using CacheKey = std::tuple<
    SoftGlassPalette, bool, int, int, int,
    SoftGlassMaterial, bool, std::optional<uint32_t>>;

struct MaterialCache {
    std::map<CacheKey, Image> images;
    size_t bytes = 0;
};

thread_local MaterialCache cache;

} // namespace

void paintSoftGlassMaterial(
    Painter& p, RectF rect, double radius,
    SoftGlassMaterial kind, const Theme& theme)
{
    paintSoftGlassMaterial(
        p, rect, radius, kind, theme,
        SoftGlassProfile::Automatic);
}

void paintSoftGlassMaterial(
    Painter& p, RectF rect, double radius,
    SoftGlassMaterial kind, const Theme& theme,
    SoftGlassProfile profile)
{
    paintSoftGlassMaterial(
        p, rect, radius, kind, theme,
        profile, std::nullopt);
}

void paintSoftGlassMaterial(
    Painter& p, RectF rect, double radius,
    SoftGlassMaterial kind, const Theme& theme,
    SoftGlassProfile profile,
    std::optional<Color> pigment)
{
    if (rect.width < 2 || rect.height < 2)
        return;

    radius = std::clamp(radius, 0.,
        std::min(rect.width, rect.height) / 2.);

    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    auto roles =
        softGlassColors(palette, theme.darkMode);

    if (pigment) {
        roles.pigment = *pigment;

        roles.surface =
            mix(roles.surface, *pigment, .62);

        roles.atmosphere =
            mix(roles.atmosphere, *pigment, .40);

        roles.emission =
            mix(*pigment, Color::rgb(0xFFFFFF), .28);
    }

    if (kind == SoftGlassMaterial::Paper) {
        p.drawRoundedRect(rect, {radius}, roles.paper, 1,
            mix(roles.well, roles.border, .26));
        return;
    }

    if (kind == SoftGlassMaterial::Rail ||
        kind == SoftGlassMaterial::Toolbar) {

        const bool rail = kind == SoftGlassMaterial::Rail;
        const auto base = rail ? roles.navigation : roles.surface;

        if (theme.reduceTransparency) {
            p.drawRoundedRect(rect, {radius}, base, 1, roles.border);
            return;
        }

        const auto diffuse =
            mix(base, roles.rim, rail ? .085 : .30);

        const auto bottom =
            mix(base, roles.shadow, rail ? .20 : .13);

        LinearGradient gradient{
            rect.topLeft(), {rect.right(), rect.bottom()},
            {
                {0, diffuse.withAlpha(.95)},
                {.46, base.withAlpha(.96)},
                {1, bottom.withAlpha(.97)}
            }
        };

        p.fillRoundedRect(rect, radius, gradient);
        p.strokeRoundedRect(rect, radius,
            mix(base, roles.rim, rail ? .25 : .50));

        return;
    }

    if (theme.reduceTransparency) {
        p.drawRoundedRect(
            rect, {radius},
            resinFace(kind, roles, theme.darkMode),
            1, roles.border);
        return;
    }

    const bool down =
        kind == SoftGlassMaterial::Inset ||
        kind == SoftGlassMaterial::Pressed ||
        kind == SoftGlassMaterial::Engaged ||
        kind == SoftGlassMaterial::NavEngaged;


    const double seam =
        std::clamp(radius * .20, 1.5, 3.5);

    const auto wellTop =
        mix(roles.well, roles.shadow, .78);

    const auto wellBottom =
        mix(roles.well, roles.rim, .26);

    // The receiving well shades the housing without
    // completely blocking light transmission.
    p.fillRoundedRect(rect, radius,
        LinearGradient::vertical(
            rect,
            wellTop.withAlpha(down ? .58 : .18),
            wellBottom.withAlpha(down ? .32 : .10)));

    p.strokeRoundedRect(
        rect, radius,
        roles.shadow.withAlpha(down ? .48 : .22));

    const auto body =
        opticalBodyRect(rect, radius, kind);

    if (body.width < 2 || body.height < 2)
        return;

    const int width =
        std::clamp(p.toDevice(body.width), 2, 2048);

    const int height =
        std::clamp(p.toDevice(body.height), 2, 256);

    const int deviceRadius =
        std::max(1, p.toDevice(radius - seam));

    const bool compact =
        profile == SoftGlassProfile::Compact ||
        rect.height <= 24.;

    const CacheKey key{
        palette, theme.darkMode,
        width, height, deviceRadius, kind, compact,
        pigment
            ? std::optional<uint32_t>(pigment->argb())
            : std::nullopt
    };

    auto it = cache.images.find(key);

    if (it == cache.images.end()) {
        const size_t bytes = size_t(width) * height * 4;

        if (cache.images.size() >= 96 ||
            cache.bytes + bytes > 12 * 1024 * 1024) {
            cache.images.clear();
            cache.bytes = 0;
        }

        it = cache.images.emplace(key,
            resinImage(width, height, deviceRadius,
                       kind == SoftGlassMaterial::Pressed
                           ? SoftGlassMaterial::Engaged
                           : kind,
                       roles, theme.darkMode, palette,
                       compact, pigment.has_value())).first;

        cache.bytes += bytes;
    }

    // A raised optical body casts a contact shadow
    // into its housing. Recessed bodies cast less.
    p.save();
    p.clipRoundedRect(rect, radius);

    p.drawOuterShadow(
        body,
        std::max(0., radius - seam),
        Corners::Circular,
        down ? .65 : 1.4,
        roles.shadow.withAlpha(down ? .16 : .55),
        {0, down ? .2 : 1.2});

    p.restore();

    p.drawImage(it->second, body);
}

double softGlassContentOffset(
    RectF rect, double radius,
    SoftGlassMaterial material,
    const Theme& theme)
{
    if (!theme.palette || theme.reduceTransparency ||
        rect.width < 2. || rect.height < 2.)
        return 0.;

    const auto resting = opticalBodyRect(
        rect, radius, SoftGlassMaterial::Resin);

    const auto current = opticalBodyRect(
        rect, radius, material);

    return (current.y + current.height / 2.)
         - (resting.y + resting.height / 2.);
}

Color softGlassValueLight(
    double value, const Theme& theme)
{
    value = std::clamp(value, 0., 1.);

    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    return emissionLight(palette).withAlpha(
        value > 0. ? .12 + .88 * value : 0.);
}

void paintSoftGlassValueTrack(
    Painter& p, RectF rect,
    double fraction, double intensity,
    bool enabled, const Theme& theme,
    double start)
{
    if (rect.width <= 0 || rect.height <= 0)
        return;

    start = std::clamp(start, 0., 1.);
    fraction = std::clamp(fraction, 0., 1. - start);
    intensity = std::clamp(intensity, 0., 1.);

    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    const auto roles =
        softGlassColors(palette, theme.darkMode);

    const double radius = rect.height / 2;

    const auto upper =
        mix(roles.well, roles.shadow, .55);

    const auto lower =
        mix(roles.well, roles.rim, .18);

    // Molded receiving well.
    p.fillRoundedRect(rect, radius,
        LinearGradient::vertical(rect, upper, lower));

    p.strokeRoundedRect(
        rect, radius, roles.border);

    if (fraction <= 0.)
        return;

    const double inset =
        std::min(1.5, rect.height * .18);

    const auto inner = rect.adjusted(
        inset, inset, -inset, -inset);

    if (inner.width <= 0 || inner.height <= 0)
        return;

    const RectF fill{
        inner.x + inner.width * start,
        inner.y,
        inner.width * fraction,
        inner.height
    };

    const double fillRadius =
        std::min(fill.width, fill.height) / 2;

    // Disabled controls preserve the indicated value
    // without emitting any internal light.
    if (!enabled) {
        p.fillRoundedRect(
            fill, fillRadius, roles.border);
        return;
    }

    const auto light =
        softGlassValueLight(intensity, theme);

    if (theme.reduceTransparency) {
        p.fillRoundedRect(fill, fillRadius,
            mix(roles.well, emissionLight(palette),
                intensity > 0. ? .12 + .88 * intensity : 0.));
        return;
    }

    p.save();
    p.clipRoundedRect(rect, radius);

    // Diffused light within the recessed housing.
    p.fillRoundedRect(fill, fillRadius,
        light.withAlpha(.30 * intensity));

    const double coreInset = fill.height * .12;

    const auto core = fill.adjusted(
        0, coreInset, 0, -coreInset);

    p.fillRoundedRect(
        core, std::min(core.width, core.height) / 2,
        light);

    p.restore();
}

void paintSoftGlassValueHandle(
    Painter& p, RectF rect, double radius,
    double illumination, bool enabled,
    const Theme& theme)
{
    // The physical resin remains present without power.
    paintSoftGlassMaterial(
        p, rect, radius,
        SoftGlassMaterial::Disabled, theme);

    if (!enabled || illumination <= 0.)
        return;

    illumination = std::clamp(illumination, 0., 1.);

    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    const auto light = emissionLight(palette);

    const auto face = rect.adjusted(3, 3, -3, -3);

    if (face.width <= 0 || face.height <= 0)
        return;

    const double faceRadius =
        std::max(0., radius - 3);

    const auto roles =
        softGlassColors(palette, theme.darkMode);

    if (theme.reduceTransparency) {
        p.fillRoundedRect(face, faceRadius,
            mix(roles.surface, light, illumination));
        return;
    }

    p.fillRoundedRect(
        face, faceRadius,
        LinearGradient::vertical(
            face,
            light.withAlpha(illumination * .45),
            light.withAlpha(illumination)));
}

void paintSoftGlassDewdrop(
    Painter& p, RectF rect,
    double radius, double illumination,
    const Theme& theme, DewdropSurface surface)
{
    if (rect.width < 2 || rect.height < 2)
        return;

    radius = std::clamp(
        radius, 0.,
        std::min(rect.width, rect.height) / 2);

    illumination = std::clamp(illumination, 0., 1.);

    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    const auto r =
        softGlassColors(palette, theme.darkMode);

    const auto white = Color::rgb(0xFFFFFF);
    const auto emitter = emissionLight(palette);

    // A quiet optical centre protects text contrast.
    const auto body = theme.darkMode
        ? mix(r.paper, r.surface, .32)
        : mix(r.paper, r.pigment, .07);

    const auto opticalRim = mix(r.rim, white, .35);

    if (theme.reduceTransparency) {
        p.drawRoundedRect(
            rect, {radius}, body, 1,
            mix(r.border, r.focus, illumination));
        return;
    }

    const double opacity =
        surface == DewdropSurface::Popup ? 1. :
        surface == DewdropSurface::Backdrop ? .65 :
        .86;

    // Curvature is concentrated toward the perimeter,
    // rather than extending through the text.
    p.fillRoundedRect(
        rect, radius,
        LinearGradient{
            rect.topLeft(),
            {rect.x, rect.bottom()},
            {
                {0., mix(body, r.rim, .28).withAlpha(opacity)},
                {.16, body.withAlpha(opacity)},
                {.50, body.withAlpha(opacity)},
                {.84, body.withAlpha(opacity)},
                {1., mix(body, r.pigment, .22).withAlpha(opacity)}
            }
        });

    p.save();
    p.clipRoundedRect(rect, radius);

    // A thick, light-catching optical shoulder.
    const auto shoulder = rect.adjusted(1, 1, -1, -1);
    const double shoulderRadius = std::max(0., radius - 1);

    if (shoulder.width > 0 && shoulder.height > 0) {
        p.strokeRoundedRect(
            shoulder, shoulderRadius,
            opticalRim.withAlpha(
                surface == DewdropSurface::Field
                    ? .18 : .28),
            surface == DewdropSurface::Field
                ? 3 : 4);
    }

    // Tapered specular crescents follow the curved
    // ends of the droplet.
    if (radius >= 4.) {
        const double reach =
            std::min(rect.width * .48, radius * 3.);

        const auto reflection = [&](bool opposite) {
            const auto point = [&](double x, double y) {
                return opposite
                    ? PointF{rect.right() - x,
                             rect.bottom() - y}
                    : PointF{rect.x + x, rect.y + y};
            };

            Path highlight;

            highlight.moveTo(point(3., radius * .85));

            highlight.cubicTo(
                point(2., radius * .28),
                point(radius * .55, 2.),
                point(radius, 2.));

            highlight.cubicTo(
                point(reach * .65, 2.),
                point(reach * .85, 3.),
                point(reach, 4.));

            highlight.cubicTo(
                point(reach * .75, 4.5),
                point(radius * .75, 5.),
                point(radius * .45, 6.));

            highlight.cubicTo(
                point(5., radius * .55),
                point(4., radius * .75),
                point(3., radius * .85));

            highlight.close();

            p.fillPath(highlight, LinearGradient{
                point(0., 0.),
                point(reach, 0.),
                {
                    {0., opticalRim.withAlpha(0.)},
                    {.18, opticalRim.withAlpha(
                        opposite ? .38 : .78)},
                    {.55, opticalRim.withAlpha(
                        opposite ? .18 : .38)},
                    {1., opticalRim.withAlpha(0.)}
                }
            });
        };

        reflection(false);
        reflection(true);
    }

    // All emitted light remains at the perimeter.
    if (illumination > 0.) {
        p.strokeRoundedRect(
            rect, radius,
            emitter.withAlpha(.15 * illumination), 7);

        p.strokeRoundedRect(
            rect, radius,
            emitter.withAlpha(.40 * illumination), 4);
    }

    p.restore();

    // The natural reflective edge is visible without power.
    p.strokeRoundedRect(
        rect, radius, opticalRim.withAlpha(.48));

    if (illumination > 0.) {
        // Dark mode uses emitted light; light mode also
        // requires a contrasting edge against pale glass.
        const auto edge = theme.darkMode
            ? emitter
            : r.focus;

        p.strokeRoundedRect(
            rect, radius,
            edge.withAlpha(.95 * illumination),
            illumination >= .9 ? 2 : 1);
    }
}

void paintSoftGlassFocus(
    Painter& p, RectF rect,
    double radius, const Theme& theme)
{
    const auto palette =
        theme.palette.value_or(SoftGlassPalette::Boreal);

    const auto roles =
        softGlassColors(palette, theme.darkMode);

    const auto glow = emissionLight(palette);

    if (!theme.reduceTransparency) {
        p.strokeRoundedRect(
            rect, radius, glow.withAlpha(.08), 7);

        p.strokeRoundedRect(
            rect, radius, glow.withAlpha(.18), 5);

        p.strokeRoundedRect(
            rect, radius, glow.withAlpha(.40), 3);
    }

    p.strokeRoundedRect(
        rect, radius,
        theme.darkMode ? glow : roles.focus, 2);
}


void paintSoftGlassSelection(
    SkCanvas& canvas,
    const SkRect& bounds,
    double scale,
    Color pigment,
    const Theme& theme,
    double radius)
{
    if (bounds.isEmpty())
        return;

    SkPaint paint;
    paint.setColor(pigment.argb());

    if (!theme.palette || theme.reduceTransparency) {
        canvas.drawRect(bounds, paint);
        return;
    }

    // Give the selected glyphs a material envelope,
    // rather than tracing their exact bounds.
    SkRect body = bounds;

    body.outset(
        SkScalar(3. * scale),
        SkScalar(1.5 * scale));

    const auto rounding = SkScalar(std::max(
        0., std::min({
            radius * scale,
            double(body.width()) / 2.,
            double(body.height()) / 2.
        })));

    paint.setAntiAlias(true);

    // Contact shadow: the gel rests on the substrate.
    SkRect shadow = body;
    shadow.offset(0, SkScalar(scale));

    paint.setColor(
        Color::rgb(0).withAlpha(
            theme.darkMode ? .24 : .14).argb());

    canvas.drawRoundRect(
        shadow, rounding, rounding, paint);

    // Translucent pigmented body.
    paint.setColor(pigment.argb());

    canvas.drawRoundRect(
        body, rounding, rounding, paint);

    // Smooth optical depth, without an abrupt
    // horizontal gloss band.
    const SkPoint points[] = {
        {body.centerX(), body.top()},
        {body.centerX(), body.bottom()}
    };

    const std::vector<SkColor4f> colors = {
        SkColor4f::FromColor(
            Color::rgb(0xffffff).withAlpha(
                theme.darkMode ? .22 : .30).argb()),

        SkColor4f::FromColor(
            Color::rgb(0xffffff).withAlpha(.025).argb()),

        SkColor4f::FromColor(
            Color::rgb(0).withAlpha(.015).argb()),

        SkColor4f::FromColor(
            Color::rgb(0).withAlpha(.14).argb())
    };

    const std::vector<float> positions = {
        0.f, .32f, .65f, 1.f
    };

    const SkGradient::Colors gradient(
        SkSpan<const SkColor4f>(colors),
        SkSpan<const float>(positions),
        SkTileMode::kClamp);

    paint.setColor(SK_ColorWHITE);

    paint.setShader(
        SkShaders::LinearGradient(
            points,
            SkGradient(
                gradient,
                SkGradient::Interpolation())));

    canvas.drawRoundRect(
        body, rounding, rounding, paint);

    paint.setShader(nullptr);

    // Fine optical boundary.
    paint.setStyle(SkPaint::kStroke_Style);

    paint.setStrokeWidth(
        SkScalar(std::max(1., scale * .65)));

    paint.setColor(
        Color::rgb(0xffffff).withAlpha(
            theme.darkMode ? .18 : .32).argb());

    canvas.drawRoundRect(
        body, rounding, rounding, paint);
}

} // namespace nord::ui
