#include "ui/softglass_palette.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace nord::ui {
namespace {

struct Palette {
    const char* name;
    unsigned light, mid, stone, dark, mainAccent, soft, earth, atmosphere;
};

// Nord HIG v0.12, §3. Roles are derived from these pigment families so
// text, selection and focus retain contrast on both sides of the palette.
constexpr std::array palettes{
    Palette{"Boreal", 0xE7E9E5, 0xCDD4CF, 0x9EA9A2, 0x343E3B, 0x526C60, 0x91A68A, 0x9C8875, 0xA5C4CB},
    Palette{"Arctic", 0xE5E9EF, 0xCDD8DF, 0x97A7B5, 0x343F4B, 0x587B91, 0xA3B5A4, 0xB4A493, 0xA5CAD7},
    Palette{"Tundra", 0xE9E6DE, 0xD5D3C9, 0xABA99C, 0x3C403C, 0x637763, 0xA2AE91, 0xA18B77, 0x9DB5BA}
};
Color mix(Color a, Color b, double t) {
    auto channel = [t](int x, int y) { return static_cast<uint8_t>(std::lround(x + (y - x) * t)); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b), 255};
}
Color blend(unsigned first, unsigned second, int amount) {
    return mix(Color::rgb(first), Color::rgb(second), amount / 100.);
}



// Raise chroma in the active material using a pigment from each source
// palette. Inactive buttons are intentionally closer to the local housing.
Color illuminate(unsigned pigment, unsigned light) {
    auto c = Color::rgb(pigment);
    const double mean = (c.r + c.g + c.b) / 3.;
    auto channel = [mean](double v) {
        return static_cast<uint8_t>(std::clamp(std::lround(mean + (v - mean) * 2.85 + 23.), 0L, 255L));
    };
    return mix({channel(c.r),channel(c.g),channel(c.b),255}, Color::rgb(light), .105);
}

SoftGlassColors colors(const Palette& p, bool dark) {
    SoftGlassColors r;
    const auto light = Color::rgb(p.light), mid = Color::rgb(p.mid), darkStone = Color::rgb(p.dark);
    const auto charcoal = blend(p.dark, 0, 55);
    const auto pigment = p.name == std::string_view("Arctic") ? p.atmosphere
                       : p.name == std::string_view("Tundra") ? p.earth : p.soft;
    r.emission = illuminate(pigment, p.light);
    // The resin absorbs a little of the main color even when its light is
    // off. Tundra's earth pigment shifts its optical body toward amber.
    const Color bodyTint = illuminate(p.name == std::string_view("Tundra") ? p.earth : p.mainAccent, p.mid);
    r.pigment = mix(bodyTint,Color::rgb(p.mainAccent),.28);
    r.atmosphere = Color::rgb(p.atmosphere);
    r.engraved = charcoal;
    r.paper = dark ? blend(p.dark, 0, 32) : mix(Color::rgb(0xFBF3E4), light, .20);
    r.matte = dark ? blend(p.dark, 0, 52) : mix(mid, Color::rgb(p.mainAccent), .08);
    r.rail = dark ? darkStone : mix(mid, light, .58);
    r.ink = dark ? light : blend(p.dark, 0, 36);
    r.secondary = dark ? blend(p.light, p.stone, 60) : blend(p.dark, p.stone, 5);
    r.border = dark ? blend(p.stone,p.dark,22) : blend(p.stone,p.dark,50);
    r.accent = dark ? mix(r.emission,light,.23) : blend(p.mainAccent,p.dark,62);
    r.selectedText = dark ? charcoal : Color::rgb(0xFAF9F4);
    r.surface = dark ? blend(p.dark,p.mainAccent,9) : mix(light,r.pigment,.16);
    r.well = dark ? mix(charcoal,darkStone,.20) : blend(p.stone,p.mid,64);
    const Color deep = mix(darkStone,r.pigment,.26);
    r.navigation = mix(deep,charcoal,dark ? .62 : .18);
    r.navSelection = mix(r.navigation,r.emission,dark ? .19 : .15);
    r.navText = mix(light,Color::rgb(0xFFFFFC),.65);
    r.navMuted = mix(light, mid, .34);
    r.focus = dark ? blend(p.atmosphere,p.light,26) : blend(p.dark,p.atmosphere,7);
    r.rim = dark ? blend(p.atmosphere,p.mid,35) : mix(light,Color::rgb(0xFFFFFF),.45);
    r.shadow = charcoal;
    r.success = dark ? blend(p.soft,p.light,55) : blend(p.soft,p.dark,75);
    return r;
}



} // namespace

SoftGlassColors softGlassColors(
    SoftGlassPalette palette, bool dark)
{
    return colors(
        palettes.at(static_cast<size_t>(palette)), dark
    );
}

Theme softGlassTheme(
    Theme base, SoftGlassPalette palette, bool dark)
{
    const auto roles = softGlassColors(palette, dark);

    base.themeId.clear();
    base.palette = palette;
    base.darkMode = dark;
    base.background = roles.matte;
    base.secondBackground = roles.paper;
    base.alternateBackground = roles.rail;
    base.text = roles.ink;
    base.disabledText = roles.secondary;
    base.highlight = roles.accent;
    base.highlightedText = roles.selectedText;

    return base;
}

} // namespace nord::ui
