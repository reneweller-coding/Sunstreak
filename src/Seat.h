/**
 * @file Seat.h
 * @brief What belongs to one player of a split screen. The game keeps its members as player one's; a second player's are
 *        kept here, and while that one's turn lasts the two are swapped (Game::SeatTurn), so that everything written for
 *        one player serves the other as it is.
 * @author Rene Weller
 */
#pragma once

#include "Game.h"

namespace sunstreak
{

/** @brief The second player's own things; each member stands for the Game member of the same name. */
struct Seat
{
    PlayerCar   m_car;                  ///< the car
    int         m_carIndex = 0;         ///< which
    int         m_paintIndex = 0;       ///< and its paint
    TrafficEvents m_ev;                 ///< traffic events of the frame
    RaceEvents  m_raceEv;               ///< rival events of the frame
    float       m_crash = 0.0f;         ///< roadside hit
    bool        m_scraping = false;     ///< scraping along a rail
    bool        m_wasScraping = false;  ///< and last frame
    float       m_scrapeSide = 0.0f;    ///< on which side
    bool        m_landed = false;       ///< landed this frame
    float       m_landImpact = 0.0f;    ///< how hard
    int         m_bumpEvent = 0;        ///< a speed bump
    bool        m_shifted = false;      ///< changed gear
    bool        m_backfire = false;     ///< popped
    bool        m_wasBoosting = false;  ///< boosted last frame
    bool        m_wasInFord = false;    ///< in the water last step
    float       m_greetBack = 0.0f;     ///< the rider greets
    float       m_greetRest = 0.0f;     ///< and rests from it
    float       m_driftRun = 0.0f;      ///< metres of the drift
    float       m_driftCalm = 0.0f;     ///< since it faded
    float       m_lastDraft = -99.0f;   ///< last in a slipstream
    float       m_draftShown = -99.0f;  ///< last said so
    float       m_aquaShown = -100.0f;  ///< aquaplaning last said
    float       m_brakeHeat = 0.0f;     ///< glow of the brakes
    float       m_headFlash = 0.0f;     ///< headlights flashing
    float       m_flashCool = 0.0f;     ///< until the next flash
    float       m_hornCool = 0.0f;      ///< until the next horn
    bool        m_skidOn[2] = {};       ///< a mark is being left
    Vec3d       m_skidLast[2];          ///< where it was
    float       m_monsoon = 0.0f;       ///< monsoon strength here
    Environment m_lastEnv{};            ///< the sky here
    CameraView  m_cam;                  ///< camera
    float       m_camX = 0.0f;          ///< its offset
    double      m_camY = 0.0;           ///< its height
    float       m_camLean = 0.0f;       ///< its lean
    bool        m_lookingBack = false;  ///< looking back
    bool        m_cockpit = false;      ///< in the cockpit
    float       m_seat = 1.0f;          ///< the driver's side
    float       m_swing = 0.0f;         ///< the ornament
    float       m_swingVel = 0.0f;      ///< its speed
    float       m_fov = 60.0f;          ///< field of view
    bool        m_camInit = false;      ///< camera placed
    float       m_blur = 0.0f;          ///< speed blur
    float       m_aberration = 0.0f;    ///< colour fringes
    bool        m_finished = false;     ///< over the line
    float       m_finishedFor = 0.0f;   ///< for how long
    int         m_place = 0;            ///< place at the line
    float       m_ownTime = 0.0f;       ///< time at the line
    double      m_score = 0.0;          ///< points
    double      m_lastS = 0.0;          ///< distance last scored
    int         m_overtakes = 0;        ///< overtaken
    int         m_nearMisses = 0;       ///< close passes
    int         m_combo = 1;            ///< score factor
    float       m_comboTimer = 0.0f;    ///< until it lapses
    float       m_topSpeed = 0.0f;      ///< fastest (m/s)
    std::vector<Popup> m_popups;        ///< messages on this half
    Pedestrians m_pedestrians;          ///< people around this car
    Critters    m_critters;             ///< birds and dogs
    Roamers     m_roamers;              ///< park animals
    FieldHands  m_fieldHands;           ///< field work
    Players     m_players;              ///< village games
    PedestrianEvents m_pedEv;           ///< what happened to people
    Haptics     m_haptics;              ///< the second pad's vibration
    Models::PlayerMeshes m_dress;              ///< the second vehicle's meshes
    int         m_camera = 0;           ///< the camera chosen (stands for the setting)
    bool        m_lookBack = false;     ///< the look-back key held (stands for Input::m_lookBack)
};

}   // namespace sunstreak
