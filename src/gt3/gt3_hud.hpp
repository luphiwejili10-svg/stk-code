//  GT3 mod: racing-sim style HUD (replaces the stock kart-racer HUD).
#ifndef HEADER_GT3_HUD_HPP
#define HEADER_GT3_HUD_HPP

#include "irrlicht.h"

class AbstractKart;

namespace GT3
{
    /** Draws the whole in-race HUD for one player. Must be called between
     *  FontDrawer::startBatching() and endBatching().
     *  \param viewport  The player's viewport in screen pixels.
     *  \param dt        Frame time (for the smoothed gauges). */
    void renderHud(const AbstractKart *kart, const irr::core::recti &viewport,
                   float dt);

    /** Forget lap times, tyre and fuel state (new race). */
    void resetHud();
}   // namespace GT3

#endif
