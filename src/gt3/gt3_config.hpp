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

    /** First person (cockpit) camera instead of the chase camera. */
    static const bool FIRST_PERSON = true;

    /** Driver eye position in kart space (x right, y up, z forward), metres.
     *  From the car's dimension sheet: eye 1.00 m high, 0.12 m behind the
     *  centre, 0.12 m left of the centreline. */
    static const float EYE_X = -0.12f;
    static const float EYE_Y =  1.00f;
    static const float EYE_Z = -0.12f;

    /** Replace the stock HUD with the GT3 HUD (src/gt3/gt3_hud.cpp). */
    static const bool NEW_HUD = true;
}   // namespace GT3

#endif
