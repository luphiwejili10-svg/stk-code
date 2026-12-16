//  GT3 mod: racing-sim style HUD. Layout follows the reference picture the
//  project owner supplied (position/lap, standings, lap times + delta,
//  minimap, dashboard with RPM lights and gear, tyre panel, RPM dial).
//
//  Data that the game really has (position, laps, lap times, speed, gear
//  and RPM derived from the gear table, pedals) is shown as it is. Fuel and
//  tyre temperature/pressure are PROVISIONAL estimates until the GT3 vehicle
//  model (tyres, fuel) exists; they only exist here so the HUD is complete.

#include "gt3/gt3_hud.hpp"
#include "gt3/gt3_config.hpp"

#include "graphics/2dutils.hpp"
#include "graphics/irr_driver.hpp"
#include "guiengine/engine.hpp"
#include "guiengine/scalable_font.hpp"
#include "io/file_manager.hpp"
#include "karts/abstract_kart.hpp"
#include "karts/controller/controller.hpp"
#include "karts/kart_properties.hpp"
#include "modes/linear_world.hpp"
#include "modes/world.hpp"
#include "modes/world_with_rank.hpp"
#include "race/race_manager.hpp"
#include "tracks/track.hpp"
#include "utils/string_utils.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace irr;

namespace GT3
{
namespace
{
    const int   BINS = 300;           // lap split resolution for the delta
    const float MIN_VALID_LAP = 20.0f;

    struct State
    {
        bool  started = false;
        int   last_lap = -999;
        float lap_start = 0.0f;
        float best = -1.0f, last = -1.0f;
        std::vector<float> cur_bins, best_bins;
        int   cur_bin = 0;
        float rpm = 1500.0f;
        float fuel = 60.0f;           // litres, provisional
        float fuel_per_lap = 3.2f;
        float tyre_temp[4] = {35, 35, 35, 35};
        float last_time = 0.0f;
        float lap_fuel_start = 60.0f;
    } g;

    // ------------------------------------------------------------------
    struct Ctx
    {
        float k;                // pixels per reference pixel (1672x941)
        int   ox, oy;           // viewport origin
        int   W, H;
    };
    Ctx c;

    inline int X(float v) { return c.ox + (int)(v * c.k + 0.5f); }
    inline int Y(float v) { return c.oy + (int)(v * c.k + 0.5f); }
    inline int S(float v) { return (int)(v * c.k + 0.5f); }

    void rect(float x, float y, float w, float h, video::SColor col)
    {
        GL32_draw2DRectangle(col, core::rect<s32>(X(x), Y(y), X(x + w), Y(y + h)));
    }

    // align: 0 left, 1 centre, 2 right.  size = text height in reference px.
    void text(const core::stringw &t, float x, float y, float w, float h,
              float size, video::SColor col, int align = 0, bool bold = false)
    {
        gui::ScalableFont *font = bold ? GUIEngine::getHighresDigitFont()
                                       : GUIEngine::getFont();
        if (!font) return;
        float base = (float)GUIEngine::getFontHeight();
        if (base < 1.0f) base = 24.0f;
        font->setScale(std::max(0.3f, S(size) / base));
        core::rect<s32> r(X(x), Y(y), X(x + w), Y(y + h));
        font->draw(t, r, col, align == 1, true, NULL);
        font->setScale(1.0f);
    }

    core::stringw w(const char *s) { return core::stringw(s); }
    core::stringw f(const char *fmt, double v)
    {
        char b[64]; snprintf(b, sizeof(b), fmt, v); return core::stringw(b);
    }

    core::stringw timeStr(float t)
    {
        if (t < 0.0f) return core::stringw("--:--.---");
        int m = (int)(t / 60.0f); float s = t - m * 60.0f;
        char b[32]; snprintf(b, sizeof(b), "%d:%06.3f", m, s);
        return core::stringw(b);
    }

    video::SColor lerpCol(video::SColor a, video::SColor b, float t)
    {
        t = std::max(0.0f, std::min(1.0f, t));
        return video::SColor(255,
            (u32)(a.getRed()   + (b.getRed()   - a.getRed())   * t),
            (u32)(a.getGreen() + (b.getGreen() - a.getGreen()) * t),
            (u32)(a.getBlue()  + (b.getBlue()  - a.getBlue())  * t));
    }

    const video::SColor WHITE(255, 255, 255, 255);
    const video::SColor DIM(255, 170, 176, 186);
    const video::SColor PANEL(165, 6, 8, 12);
    const video::SColor PANEL2(205, 6, 8, 12);
    const video::SColor AMBER(255, 255, 176, 0);
    const video::SColor BLUE(255, 40, 140, 255);

    // ------------------------------------------------------------------
    /** Gear (1-6) and engine RPM from the speed and the kart's gear table. */
    void gearAndRpm(const AbstractKart *kart, float dt, int *gear, float *rpm)
    {
        const KartProperties *kp = kart->getKartProperties();
        std::vector<float> ratios = kp->getGearSwitchRatio();
        float vmax = kp->getEngineMaxSpeed();
        float v = std::max(0.0f, kart->getSpeed());
        int gr = (int)ratios.size() - 1;
        for (unsigned i = 0; i < ratios.size(); i++)
            if (v <= ratios[i] * vmax) { gr = (int)i; break; }
        float top = std::min(ratios[gr], 1.02f) * vmax;
        float lo  = gr > 0 ? std::min(ratios[gr - 1], 1.0f) * vmax : 0.0f;
        float frac = top > lo ? (v - lo) / (top - lo) : 0.0f;
        frac = std::max(0.0f, std::min(1.0f, frac));
        float target = gr == 0 ? 1500.0f + 6700.0f * (v / std::max(top, 1.0f))
                               : 6200.0f + 2300.0f * frac;
        g.rpm += (target - g.rpm) * std::min(1.0f, dt * 14.0f);
        *gear = gr + 1;
        *rpm  = g.rpm;
    }

    void updateTyresAndFuel(const AbstractKart *kart, float dt)
    {
        float v = std::max(0.0f, kart->getSpeed());
        float steer = std::fabs(kart->getControls().getSteer());
        float brake = kart->getControls().getBrake() ? 1.0f : 0.0f;
        float accel = std::max(0.0f, kart->getControls().getAccel());
        for (int i = 0; i < 4; i++)
        {
            bool front = i < 2;
            float heat = 2.5f * (0.7f * steer * v / 10.0f
                               + brake * v / 20.0f * (front ? 1.2f : 0.8f)
                               + accel * v / 40.0f * (front ? 0.3f : 1.0f));
            float cool = (g.tyre_temp[i] - 30.0f) * 0.02f * (1.0f + v / 60.0f);
            g.tyre_temp[i] += (heat - cool) * dt;
        }
        g.fuel = std::max(0.0f, g.fuel - v * dt * (0.0005f + 0.0006f * accel));
    }

    // ------------------------------------------------------------------
    void drawTiming(const AbstractKart *kart, LinearWorld *lw, float now)
    {
        int id = kart->getWorldKartId();
        int lap = lw->getLapForKart(id);
        if (!g.started)
        {
            g.started = true; g.last_lap = lap; g.lap_start = now;
            g.cur_bins.assign(BINS, -1.0f);
            g.lap_fuel_start = g.fuel;
        }
        if (lap > g.last_lap)
        {
            float lt = now - g.lap_start;
            if (lt > MIN_VALID_LAP)
            {
                g.last = lt;
                if (g.best < 0.0f || lt < g.best)
                {
                    g.best = lt; g.best_bins = g.cur_bins;
                }
                g.fuel_per_lap = std::max(0.5f, g.lap_fuel_start - g.fuel);
            }
            g.lap_start = now; g.last_lap = lap;
            g.cur_bins.assign(BINS, -1.0f);
            g.lap_fuel_start = g.fuel;
        }
        float cur = now - g.lap_start;

        float len = Track::getCurrentTrack()->getTrackLength();
        float d = lw->getDistanceDownTrackForKart(id, false);
        int bin = len > 1.0f ? (int)(d / len * BINS) : 0;
        bin = std::max(0, std::min(BINS - 1, bin));
        if (!g.cur_bins.empty() && cur > 1.0f)
            for (int b = g.cur_bin; b <= bin && b < BINS; b++)
                if (g.cur_bins[b] < 0.0f) g.cur_bins[b] = cur;
        g.cur_bin = bin;

        const float x = 1200, lw_ = 215;
        rect(x - 14, 20, 245, 108, PANEL);
        text(w("BEST"),    x, 26, 100, 30, 22, WHITE);
        text(w("LAST"),    x, 56, 100, 30, 22, WHITE);
        text(w("CURRENT"), x, 86, 110, 30, 22, WHITE);
        text(timeStr(g.best), x + 60, 26, lw_ - 60 + 10, 30, 22, WHITE, 2);
        text(timeStr(g.last), x + 60, 56, lw_ - 60 + 10, 30, 22, WHITE, 2);
        text(timeStr(cur),    x + 60, 86, lw_ - 60 + 10, 30, 22, WHITE, 2);

        if (!g.best_bins.empty() && g.best_bins[bin] > 0.0f && cur > 1.0f)
        {
            float delta = cur - g.best_bins[bin];
            video::SColor col = delta <= 0 ? video::SColor(235, 24, 140, 40)
                                           : video::SColor(235, 170, 30, 30);
            rect(x + 66, 132, 156, 36, col);
            char b[32]; snprintf(b, sizeof(b), "%+.3f %s", delta,
                                 delta <= 0 ? "v" : "^");
            text(core::stringw(b), x + 66, 132, 156, 36, 26, WHITE, 1);
        }
    }

    void drawPositionAndStandings(const AbstractKart *kart, World *world,
                                  LinearWorld *lw)
    {
        int n = (int)world->getNumKarts();
        int pos = kart->getPosition();
        rect(22, 14, 158, 86, PANEL);
        text(w("POSITION"), 40, 16, 130, 26, 20, WHITE, 0);
        text(core::stringw(StringUtils::toString(pos).c_str()), 40, 40, 70, 56, 50, WHITE, 0, true);
        text(core::stringw(("/ " + StringUtils::toString(n)).c_str()), 100, 52, 78, 40, 32, DIM, 0);

        int laps = RaceManager::get()->getNumLaps();
        int lap = std::max(0, std::min(laps - 1, lw->getLapForKart(kart->getWorldKartId()))) + 1;
        rect(208, 14, 125, 86, PANEL);
        text(w("LAP"), 226, 16, 80, 26, 20, WHITE, 0);
        text(core::stringw(StringUtils::toString(lap).c_str()), 226, 40, 40, 56, 50, WHITE, 0, true);
        text(core::stringw(("/ " + StringUtils::toString(laps)).c_str()), 270, 52, 60, 40, 32, DIM, 0);

        // standings window around the player
        WorldWithRank *wr = dynamic_cast<WorldWithRank*>(world);
        if (!wr) return;
        int rows = std::min(9, n);
        int first = std::max(1, std::min(pos - 5, n - rows + 1));
        const AbstractKart *leader = wr->getKartAtPosition(1);
        float lead_t = leader ? lw->getEstimatedFinishTime(leader->getWorldKartId()) : 0.0f;
        for (int i = 0; i < rows; i++)
        {
            int p = first + i;
            AbstractKart *k = wr->getKartAtPosition(p);
            if (!k) continue;
            float y = 122 + i * 31;
            bool me = (k == kart);
            rect(22, y, 295, 29, me ? video::SColor(215, 215, 220, 225) : PANEL);
            video::SColor tc = me ? video::SColor(255, 10, 10, 14) : WHITE;
            text(core::stringw(StringUtils::toString(p).c_str()), 22, y, 40, 29, 20, tc, 1);
            core::stringw name = k->getController() ? k->getController()->getName(false)
                                                    : k->getName();
            text(name, 72, y, 170, 29, 19, tc, 0);
            if (p == 1)
                text(w("--:---"), 232, y, 82, 29, 19, tc, 2);
            else
            {
                float gap = lw->getEstimatedFinishTime(k->getWorldKartId()) - lead_t;
                if (gap < 0 || gap > 999) gap = 0;
                text(f("+%.3f", gap), 232, y, 82, 29, 19, tc, 2);
            }
        }
    }

    void drawDashboard(const AbstractKart *kart, int gear, float rpm,
                       LinearWorld *lw)
    {
        float v = std::max(0.0f, kart->getSpeed()) * 3.6f;
        // RPM lights
        for (int i = 0; i < 12; i++)
        {
            float on = (rpm - 5600.0f) / (8500.0f - 5600.0f) * 12.0f;
            video::SColor col = i < 5 ? video::SColor(255, 40, 200, 60)
                              : i < 9 ? video::SColor(255, 240, 200, 20)
                                      : video::SColor(255, 230, 40, 30);
            if (i >= on) col = video::SColor(255, 30, 34, 40);
            rect(708 + i * 21, 556, 12, 12, col);
        }
        rect(595, 578, 530, 220, PANEL2);
        text(w("RACE 1"), 612, 596, 120, 30, 22, AMBER);
        rect(994, 596, 70, 30, video::SColor(255, 8, 30, 60));
        text(w("DRY"), 994, 596, 70, 30, 22, BLUE, 1);
        // left column
        float laps_left = g.fuel / std::max(0.5f, g.fuel_per_lap);
        const char *l1[] = {"Fuel", "Laps", "Fuel/Lap", "Time"};
        float y0 = 636;
        for (int i = 0; i < 4; i++)
            text(w(l1[i]), 612, y0 + i * 32, 100, 30, 21, WHITE);
        text(f("%.1f L", g.fuel), 690, y0, 80, 30, 21, WHITE, 2);
        text(f("%.1f", laps_left), 690, y0 + 32, 80, 30, 21, WHITE, 2);
        text(f("%.1f L", g.fuel_per_lap), 690, y0 + 64, 80, 30, 21, WHITE, 2);
        text(timeStr(g.started ? (World::getWorld()->getTime() - g.lap_start) : 0.0f),
             670, y0 + 96, 100, 30, 21, WHITE, 2);
        // gear
        rect(780, 606, 95, 172, video::SColor(235, 14, 18, 24));
        text(core::stringw(StringUtils::toString(gear).c_str()), 780, 606, 95, 172,
             120, WHITE, 1, true);
        // right column
        text(w("Speed"), 892, y0, 80, 30, 21, WHITE);
        text(f("%.0f km/h", v), 960, y0, 120, 30, 21, WHITE, 2);
        text(w("ABS"), 892, y0 + 32, 80, 30, 21, WHITE);
        text(w("6"), 1000, y0 + 32, 80, 30, 21, WHITE, 2);
        text(w("TC"), 892, y0 + 64, 80, 30, 21, WHITE);
        text(w("3"), 1000, y0 + 64, 80, 30, 21, WHITE, 2);
        text(w("MAP"), 892, y0 + 96, 80, 30, 21, WHITE);
        text(w("1"), 1000, y0 + 96, 80, 30, 21, WHITE, 2);
        // throttle / brake
        float th = std::max(0.0f, std::min(1.0f, kart->getControls().getAccel()));
        float br = kart->getControls().getBrake() ? 1.0f : 0.0f;
        rect(612, 780, 140, 6, video::SColor(255, 40, 44, 50));
        rect(612, 780, 140 * th, 6, video::SColor(255, 60, 200, 70));
        rect(900, 780, 140, 6, video::SColor(255, 40, 44, 50));
        rect(900, 780, 140 * br, 6, video::SColor(255, 220, 50, 40));
    }

    void drawTyres()
    {
        rect(1148, 610, 205, 192, PANEL);
        const float px[4] = {1160, 1292, 1160, 1292};
        const float py[4] = {618, 618, 712, 712};
        // car outline
        rect(1228, 640, 3, 120, DIM);
        rect(1268, 640, 3, 120, DIM);
        rect(1228, 640, 43, 3, DIM);
        rect(1228, 757, 43, 3, DIM);
        for (int i = 0; i < 4; i++)
        {
            float T = g.tyre_temp[i];
            // blue (cold) - green (working range) - red (overheated)
            video::SColor col = T < 75.0f
                ? lerpCol(video::SColor(255, 70, 110, 230), video::SColor(255, 60, 200, 70), (T - 35.0f) / 40.0f)
                : lerpCol(video::SColor(255, 60, 200, 70), video::SColor(255, 230, 50, 40), (T - 85.0f) / 30.0f);
            bool left = (i % 2 == 0);
            float tx = left ? 1160 : 1325;   // temperature text x
            float bx = left ? 1196 : 1296;   // bar column x
            float by = i < 2 ? 622 : 716;
            core::stringw ts = f("%.0f", T);
            ts += L"\u00B0C";
            text(ts, left ? 1156 : 1270, by - 4, 80, 24, 17, WHITE, left ? 0 : 2);
            for (int s = 0; s < 3; s++)
                rect(bx + s * 9, by + 22, 7, 42, col);
            float bar = 1.22f + 0.0018f * (T - 30.0f);
            text(f("%.2f bar", bar), left ? 1152 : 1262, by + 66, 90, 22, 16, DIM, left ? 0 : 2);
            (void)tx; (void)px; (void)py;
        }
    }

    video::ITexture *g_dial = NULL, *g_needle = NULL;

    void drawDial(int gear, float rpm, float speed_kmh)
    {
        if (!g_dial)
        {
            g_dial   = irr_driver->getTexture(FileManager::GUI_ICON, "gt3_dial.png");
            g_needle = irr_driver->getTexture(FileManager::GUI_ICON, "gt3_needle.png");
        }
        // dial is a 235 px square at (1395, 590)
        core::rect<s32> dst(X(1395), Y(590), X(1630), Y(825));
        if (g_dial)
        {
            core::rect<s32> src(core::position2d<s32>(0, 0), g_dial->getSize());
            draw2DImage(g_dial, dst, src, NULL, NULL, true);
        }
        if (g_needle)
        {
            core::rect<s32> src(core::position2d<s32>(0, 0), g_needle->getSize());
            float ang = (-135.0f + 270.0f * std::max(0.0f, std::min(8200.0f, rpm)) / 8000.0f)
                      * 3.14159265f / 180.0f;
            draw2DImageRotationColor(g_needle, dst, src, NULL, ang, WHITE);
        }
        text(core::stringw(StringUtils::toString(gear).c_str()), 1445, 640, 135, 90, 96, WHITE, 1, true);
        text(f("%.0f", speed_kmh), 1445, 724, 135, 50, 48, WHITE, 1, true);
        text(w("km/h"), 1445, 768, 135, 30, 24, WHITE, 1);
        text(w("x1000 RPM"), 1445, 822, 135, 24, 15, DIM, 1);

        // TC / ABS indicators
        text(w("TC:"),  1495, 858, 60, 30, 22, WHITE, 2);
        rect(1562, 862, 30, 20, BLUE); rect(1596, 862, 30, 20, BLUE);
        text(w("ABS:"), 1495, 892, 60, 30, 22, WHITE, 2);
        rect(1562, 896, 30, 20, BLUE);
    }
}   // anonymous namespace

// ----------------------------------------------------------------------------
void resetHud()
{
    State fresh;
    g = fresh;
}

// ----------------------------------------------------------------------------
void renderHud(const AbstractKart *kart, const core::recti &viewport, float dt)
{
    World *world = World::getWorld();
    LinearWorld *lw = dynamic_cast<LinearWorld*>(world);
    if (!kart || !world || !lw) return;

    c.W = viewport.getWidth(); c.H = viewport.getHeight();
    c.ox = viewport.UpperLeftCorner.X; c.oy = viewport.UpperLeftCorner.Y;
    c.k = std::min(c.W / 1672.0f, c.H / 941.0f);
    // centre the 16:9 layout horizontally if the screen is wider
    c.ox += (int)((c.W - 1672.0f * c.k) * 0.5f);

    updateTyresAndFuel(kart, dt);
    int gear; float rpm;
    gearAndRpm(kart, dt, &gear, &rpm);
    float kmh = std::max(0.0f, kart->getSpeed()) * 3.6f;

    drawTiming(kart, lw, world->getTime());
    drawPositionAndStandings(kart, world, lw);
    drawDashboard(kart, gear, rpm, lw);
    drawTyres();
    drawDial(gear, rpm, kmh);
}

}   // namespace GT3
