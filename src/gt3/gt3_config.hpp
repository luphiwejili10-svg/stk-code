//  GT3 mod settings.
//  One place to switch the GT3-specific changes on or off, so each feature
//  can be tested (or reverted) without hunting through the game code.
#ifndef HEADER_GT3_CONFIG_HPP
#define HEADER_GT3_CONFIG_HPP

namespace GT3
{
    /** No items on the track: bananas, bonus boxes (power-ups) and nitro
     *  pickups are not loaded, so a race is pure driving. */
    static const bool NO_ITEMS = true;
}   // namespace GT3

#endif
