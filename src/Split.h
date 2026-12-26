/**
 * @file Split.h
 * @brief The plain rules of two players on a split screen: who steers with what, how far apart they may get, and where
 *        on the window each one's picture goes. No state, so that tests can ask.
 * @author Rene Weller
 */
#pragma once

#include <algorithm>

namespace sunstreak
{

/** @brief What a player drives with. */
enum class SeatDeviceE
{
    PAD_ONE,       ///< the first gamepad (the Steam Deck's own controls)
    PAD_TWO,       ///< the second gamepad
    KEYS_ALL,      ///< the keyboard, arrows and W A S D alike
    KEYS_ARROWS,   ///< the arrow keys' half of the keyboard
    KEYS_WASD      ///< the W A S D half of the keyboard
};

/**
 * @brief What a seat drives with: two pads for two players; with one the keyboard is player two's; with none the
 *        keyboard is shared.
 * @param[in] seat  0 player one, 1 player two
 * @param[in] pads  gamepads connected
 * @return the device
 */
inline SeatDeviceE seatDevice( int seat, int pads )
{
    if ( pads >= 2 ) return seat == 0 ? SeatDeviceE::PAD_ONE : SeatDeviceE::PAD_TWO;
    if ( pads == 1 ) return seat == 0 ? SeatDeviceE::PAD_ONE : SeatDeviceE::KEYS_ALL;
    return seat == 0 ? SeatDeviceE::KEYS_ARROWS : SeatDeviceE::KEYS_WASD;
}

/**
 * @brief The pad a device is.
 * @param[in] d  the device
 * @return 0 or 1, or -1 for the keyboard
 */
inline int padOf( SeatDeviceE d )
{
    return d == SeatDeviceE::PAD_ONE ? 0 : d == SeatDeviceE::PAD_TWO ? 1 : -1;
}

constexpr double GapFree = 150.0;        ///< up to this gap nothing pulls (m)
constexpr double GapFull = 900.0;        ///< from this gap on the pull is at its strongest (m)
constexpr double GapMost = 1200.0;       ///< beyond it the trailing car is set back on the road (m)
constexpr double GapBack = 250.0;        ///< so far behind the leader (m)
constexpr float  CatchUpAccel = 2.5f;    ///< the strongest pull (m/s^2)
constexpr float  CaughtUpGrace = 2.5f;   ///< seconds of grace after being set back

/** @brief What the gap asks for. */
struct GapRule
{
    float m_accel = 0.0f;       ///< extra acceleration of the trailing car (m/s^2)
    bool  m_setBack = false;    ///< it is set back behind the leader
};

/**
 * @brief The rule for the gap between the two cars. The road is only there around them, so it is always limited; the
 *        gentle pull before that is CATCH-UP's.
 * @param[in] gap      leader's distance less the trailing car's (m, not negative)
 * @param[in] catchUp  CATCH-UP is on
 * @return what to do with the trailing car
 */
inline GapRule gapRule( double gap, bool catchUp )
{
    GapRule r;
    r.m_setBack = gap > GapMost;
    if ( catchUp )
        r.m_accel = CatchUpAccel * static_cast<float>( std::clamp( ( gap - GapFree ) / ( GapFull - GapFree ), 0.0, 1.0 ) );
    return r;
}

/** @brief A part of the window, in pixels from its top left corner. */
struct ViewRect
{
    int m_x = 0;   ///< left
    int m_y = 0;   ///< top
    int m_w = 0;   ///< width
    int m_h = 0;   ///< height
};

/**
 * @brief A player's part of the window. Both parts are the same size, so that the renderer's targets serve both.
 * @param[in] seat        0 player one (top or left), 1 player two
 * @param[in] sideBySide  side by side instead of one above the other
 * @param[in] width       the window's width
 * @param[in] height      the window's height
 * @return the part
 */
inline ViewRect seatRect( int seat, bool sideBySide, int width, int height )
{
    if ( sideBySide ) return { seat == 0 ? 0 : width - width / 2, 0, width / 2, height };
    return { 0, seat == 0 ? 0 : height - height / 2, width, height / 2 };
}

/** @brief What the two chose on the set-up screen (kept while the program runs, not saved). */
struct TwoSetup
{
    bool m_tour = false;           ///< the world tour together instead of a duel
    int  m_place = 0;              ///< the duel's place: 0 a random one, else one of the places offered, from 1
    int  m_length = 1;             ///< 5, 10 or 20 km
    bool m_rivals = false;         ///< with ten rivals
    int  m_traffic = 2;            ///< off, light, normal, dense
    bool m_side = false;           ///< side by side instead of top and bottom
    bool m_catchUp = true;         ///< the trailing car is pulled along
    int  m_car[2] = { 0, 0 };      ///< each one's vehicle
    int  m_paint[2] = { 0, 1 };    ///< and paint
};

}   // namespace sunstreak
