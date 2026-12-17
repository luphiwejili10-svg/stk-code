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

    /** Applies to karts whose top speed is above this (m/s): only the GT3 car. */
    static const float GT3_MIN_TOP_SPEED = 50.0f;

    /** Aerodynamic downforce: F = DOWNFORCE_COEF * v^2 (newtons, v in m/s),
     *  pushing the car into the track. 0.8 is about 0.5*rho*Cl*A for a GT3
     *  (1.2 kg/m3, CL*A = 1.3): about 3.9 kN at 70 m/s. */
    static const float DOWNFORCE_COEF = 0.8f;

    /** Visual and camera body tilt from braking, acceleration and cornering. */
    static const bool  BODY_TILT = true;
    static const float PITCH_DEG_PER_G = 1.8f;   // nose dips under braking
    static const float ROLL_DEG_PER_G  = 2.4f;   // body rolls to the outside
    static const float TILT_MAX_G      = 2.5f;
    static const float TILT_RESPONSE   = 7.0f;   // 1/s, higher = snappier
}   // namespace GT3

#endif
