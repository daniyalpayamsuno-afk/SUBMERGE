#pragma once
#include <array>

namespace submerge
{
struct Preset { const char* name; float depth, pressure, mix; };

inline constexpr std::array<const char*, 5> categories {
    "Surface", "Vocals", "Drums & Bass", "Keys & Texture", "Deep Water"
};

inline constexpr std::array<Preset, 50> presets {{
    {"TIDELINE",          45, 28, 73},
    {"First Dip",         16, 11, 78},
    {"Shore Glass",       20, 33, 54},
    {"Poolside Air",      13, 44, 64},
    {"Blue Hour",         32, 18, 83},
    {"Surface Ripple",    25, 59, 52},
    {"Soft Immersion",    39, 38, 68},
    {"Shallow Draft",     28, 10, 96},
    {"Frosted Window",    43, 19, 57},
    {"Rain on Glass",     34, 64, 46},

    {"Behind Glass",      55, 24, 81},
    {"Vocal Descent",     69, 37, 91},
    {"Distant Adlib",     63, 53, 78},
    {"Muted Verse",       48, 12, 88},
    {"Under the Hook",    57, 48, 45},
    {"Drifting Doubles",  47, 62, 57},
    {"Deep Intercom",     77, 42, 94},
    {"Silent Room",       58, 31, 98},
    {"Far Whisper",       71, 66, 76},
    {"Sunken Choir",      61, 81, 80},

    {"Soft Kick",         24, 36, 68},
    {"Buried Break",      72, 22, 89},
    {"Velvet Hats",       46, 13, 73},
    {"Damped Snare",      39, 56, 76},
    {"Diver's Drum Bus",  41, 46, 43},
    {"Wet Percussion",    33, 83, 61},
    {"Sub Tunnel",        81, 15, 87},
    {"Heavy Water",       76, 63, 82},
    {"Ghost Break",       65, 69, 49},
    {"Crushed Current",   59, 92, 83},

    {"Glass Keys",        29, 66, 67},
    {"Drowned Piano",     67, 45, 89},
    {"Foam Guitar",       37, 55, 53},
    {"Sinking Pluck",     64, 27, 83},
    {"Soft Wurlitzer",    43, 30, 79},
    {"Coral Pad",         49, 74, 75},
    {"Pearl Strings",     36, 48, 69},
    {"Sleepless Rhodes",  55, 60, 86},
    {"Liquid Drone",      75, 85, 78},
    {"Diffused Arp",      52, 79, 58},

    {"Midwater",          68, 51, 96},
    {"Dark Current",      79, 68, 91},
    {"Seafloor",          86, 38, 97},
    {"Pressure Dome",     80, 95, 92},
    {"Hadopelagic",       94, 73, 99},
    {"Abyss Glass",       87, 86, 94},
    {"Bathysphere",       89, 57, 96},
    {"Blackwater",        97, 34, 100},
    {"Last Light",        92, 89, 97},
    {"Total Descent",    100, 100, 100}
}};

constexpr bool validPresets()
{
    for (const auto& p : presets)
        if (p.depth < 0 || p.depth > 100 || p.pressure < 0 || p.pressure > 100
            || p.mix < 0 || p.mix > 100)
            return false;
    return presets.size() == categories.size() * 10;
}
static_assert(validPresets());
}
