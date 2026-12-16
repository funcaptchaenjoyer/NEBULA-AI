#pragma once
#include <stdint.h>

// RGB565 theme tokens. Indices are stable because they are stored in NVS.
constexpr uint16_t rgb565(uint32_t rgb) {
    return uint16_t(((rgb >> 8) & 0xF800u) | ((rgb >> 5) & 0x07E0u) | ((rgb >> 3) & 0x001Fu));
}
struct NebulaTheme {
    const char* name;
    uint16_t bg, header, accent, accent2, userBubble, aiBubble, errorBubble;
    uint16_t text, dim, key, keyHi, keySpecial, field, selected, green, red, line, core, onAccent;
};
#define RGB(x) rgb565(0x##x)
static constexpr NebulaTheme THEMES[] = {
    {"Purple", RGB(080B13), RGB(161B2B), RGB(7650C9), RGB(70DFFF), RGB(40305F), RGB(1C2435), RGB(542032), RGB(F5F2FF), RGB(A5AFC4), RGB(242D40), RGB(6846B4), RGB(343A50), RGB(101624), RGB(323B52), RGB(6DE5AE), RGB(FF8295), RGB(39435C), RGB(B28AFF), RGB(FFFFFF)},
    {"Dark",   RGB(090C10), RGB(171D25), RGB(385B83), RGB(8AC8FF), RGB(233D58), RGB(1C252F), RGB(50252C), RGB(F2F5F8), RGB(A8B4C2), RGB(242D38), RGB(34506C), RGB(303D4C), RGB(11171F), RGB(30455B), RGB(6DE5AE), RGB(FF8295), RGB(3B4A5B), RGB(91BFFF), RGB(FFFFFF)},
    {"Light",  RGB(F3F5FA), RGB(E0E5EF), RGB(6142B5), RGB(31588B), RGB(E1D9F7), RGB(FFFFFF), RGB(F9DCE2), RGB(20283A), RGB(505F73), RGB(E5EAF3), RGB(D4C6F4), RGB(D5DDEA), RGB(FFFFFF), RGB(D8E1F2), RGB(166A47), RGB(A8213B), RGB(B4C0D2), RGB(9570E4), RGB(FFFFFF)},
    {"Green",  RGB(07110E), RGB(11251E), RGB(216E4E), RGB(77EBC0), RGB(194C37), RGB(162C25), RGB(54252D), RGB(ECFFF5), RGB(A0C1B2), RGB(1D382E), RGB(245D45), RGB(294C3E), RGB(0B1D16), RGB(28533F), RGB(73F2AE), RGB(FF8595), RGB(385E4C), RGB(72E6A3), RGB(FFFFFF)}
};
#undef RGB
static constexpr int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);
static constexpr int DEFAULT_THEME = 0;
inline int validTheme(int index) {
    return index >= 0 && index < THEME_COUNT ? index : DEFAULT_THEME;
}
// Linear interpolation in native RGB565 channels; amount is 0..255.
inline uint16_t blend565(uint16_t a, uint16_t b, uint8_t amount) {
    const unsigned inv = 255u - amount;
    unsigned r = (((a >> 11) & 31u) * inv + ((b >> 11) & 31u) * amount + 127u) / 255u;
    unsigned g = (((a >> 5) & 63u) * inv + ((b >> 5) & 63u) * amount + 127u) / 255u;
    unsigned bl = ((a & 31u) * inv + (b & 31u) * amount + 127u) / 255u;
    return uint16_t((r << 11) | (g << 5) | bl);
}
