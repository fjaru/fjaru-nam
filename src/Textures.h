#pragma once

#include "fjaru_ui/Texture.h"

#include <vector>

/** fjaru-nam's own textures (2026-12-18, exploring an identity: "most of the look comes from the
    background texture"). Each paints one grid block from the kit's Block (level 0..1 = quiet .. the
    most detail, colour, alpha, a seed fixed per place), so they drop in with texture::setCurrent.
    The kit's CODEC / DITHER / FLAT are listed too, for the comparison sheet. */
namespace namtex
{
const fjaru::ui::texture::Texture& staticGrain(); // STATIC: grain, dots of random size and brightness
const fjaru::ui::texture::Texture& scan();        // SCAN: broken horizontal scan lines
const fjaru::ui::texture::Texture& halftone();    // HALFTONE: print dots, a 4 x 4 screen, bigger with the level
const fjaru::ui::texture::Texture& grille();      // GRILLE: woven like speaker cloth (basket weave)
const fjaru::ui::texture::Texture& hatch();       // HATCH: diagonal lines, finer with the level, crossed near the top

struct Named
{
    const char* name;
    const fjaru::ui::texture::Texture* texture;
};
/** Every texture to compare: the kit's three, then these. */
std::vector<Named> all();
} // namespace namtex
