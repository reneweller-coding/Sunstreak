/**
 * @file Input.h
 * @brief Keyboard and gamepad (the Steam Deck's controls arrive as a gamepad) mapped to driving and menu actions.
 *
 * Driving: throttle RT / A / Up / W, brake LT / X / Down / S, steer left stick / d-pad / arrows / A D,
 * boost B / Space / Shift, gears LB RB / Q E, camera Y / C, look back (held) R3 / B, pause Start / Esc / P,
 * radio station M / View, next track N.
 *
 * @author Rene Weller
 */
#pragma once

#include "Car.h"
#include "Split.h"

namespace sunstreak
{

/** @brief Menu actions of one frame. */
struct MenuInput
{
    bool m_up = false;       ///< move up
    bool m_down = false;     ///< move down
    bool m_left = false;     ///< change value down
    bool m_right = false;    ///< change value up
    bool m_accept = false;   ///< confirm
    bool m_back = false;     ///< back / cancel
};

/** @brief One player's buttons on a split screen. */
struct SeatButtons
{
    bool m_camera = false;     ///< camera switch pressed
    bool m_lookBack = false;   ///< looking back while held
    bool m_flash = false;      ///< a flash of the headlights
    bool m_horn = false;       ///< the horn
};

/** @brief The input devices. */
class Input
{
public:
    /** @brief Reads the devices (once per frame). */
    void update();

    /**
     * @brief The driving controls.
     * @return the car input
     */
    CarInput car() const { return m_car; }

    /**
     * @brief The menu controls.
     * @return the menu input
     */
    MenuInput menu() const { return m_menu; }

    /**
     * @brief A player's driving controls on a split screen (m_twoSeats).
     * @param[in] seat  0 or 1
     * @return the car input
     */
    CarInput car( int seat ) const { return m_seatCar[seat]; }

    /**
     * @brief A player's menu controls on a split screen (m_twoSeats).
     * @param[in] seat  0 or 1
     * @return the menu input
     */
    MenuInput menu( int seat ) const { return m_seatMenu[seat]; }

    bool        m_twoSeats = false;   ///< read two players' controls apart (seatDevice())
    int         m_pads = 0;           ///< gamepads connected (up to two are used)
    SeatButtons m_buttons[2];         ///< each player's buttons

    bool m_pause = false;         ///< pause pressed
    bool m_camera = false;        ///< camera switch pressed
    bool m_lookBack = false;      ///< B or the right stick pressed in: looking back while held
    bool m_flash = false;         ///< F or the left stick pressed in: a flash of the headlights
    bool m_horn = false;          ///< H or the d-pad up: the horn
    bool m_stats = false;         ///< F3: the performance overlay
    bool m_fullscreen = false;    ///< F11 or Alt+Enter pressed
    bool m_nextStation = false;   ///< M or the View button: the next radio station
    bool m_nextTrack = false;     ///< N: the next track
    bool m_reload = false;        ///< F5: read the data files again
    bool m_viewer = false;        ///< F6: the landmark viewer
    bool m_gamepad = false;       ///< a gamepad is connected

private:
    /** @brief Reads the two players' controls apart. */
    void updateSeats();

    CarInput  m_seatCar[2];       ///< each player's driving
    MenuInput m_seatMenu[2];      ///< and menus
    int       m_padAt[2] = { -1, -1 };                                ///< the two gamepads' numbers
    bool      m_trigger[2][2] = {};                                   ///< their triggers seen at rest
    float     m_seatRepeat[2] = {};                                   ///< stick repeat timers
    int       m_seatStick[2] = {};                                    ///< last stick directions
    CarInput  m_car;              ///< driving
    MenuInput m_menu;             ///< menus
    int       m_pad = -1;         ///< the gamepad in use
    bool      m_rtSeen = false;   ///< the right trigger has reported its rest position
    bool      m_ltSeen = false;   ///< the left trigger too
    float     m_repeat = 0.0f;    ///< stick repeat timer for menus
    int       m_stickDir = 0;     ///< last stick direction in menus
};

}   // namespace sunstreak
