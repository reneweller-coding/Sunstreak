/**
 * @file GameCareer.h
 * @brief What the game keeps of the courier career while it is played (the screens and the drive are in GameCareer.cpp).
 * @author Rene Weller
 */
#pragma once

#include "Career.h"

#include <string>
#include <vector>

namespace sunstreak
{

/** @brief The rows of the board besides the offers (those are 0..CareerOffers-1). */
enum class CareerRowE : int
{
    CONTINUE = 100,   ///< go on with the job under way
    ABANDON,          ///< give it up
    SPECIAL,          ///< the special contract
    WORKSHOP,         ///< to the workshop
    ANEW,             ///< forget the career and begin another
    BACK              ///< to the title
};

/** @brief The courier career as the game plays it. */
struct CareerPlay
{
    Career                 m_c;                     ///< the career
    bool                   m_loaded = false;        ///< the save has been read
    bool                   m_noSave = false;        ///< testing: the save file is not written
    bool                   m_bound = false;         ///< the player's vehicle is the career's, not the garage's
    std::vector<CareerJob> m_board;                 ///< the offers here
    bool                   m_hasSpecial = false;    ///< a special contract is open
    CareerJob              m_special;               ///< it
    CareerResult           m_result;                ///< the last delivery
    CareerJob              m_done;                  ///< and its job
    float                  m_doneElapsed = 0.0f;    ///< how long it took
    float                  m_doneCondition = 1.0f;  ///< and what was left of the goods
    float                  m_time = 0.0f;           ///< the job's time
    double                 m_length = 0.0;          ///< its metres
    int                    m_home = 0;              ///< beginning: the town (careerHomes().size(): surprise)
    bool                   m_startBike = false;     ///< beginning: on the 125
    int                    m_shopTyre = 0;          ///< workshop: the set looked at
    int                    m_shopVehicle = 0;       ///< and the vehicle
    bool                   m_crashed = false;       ///< a crash is being counted
    float                  m_talkIn = 0.0f;         ///< seconds until a passenger may speak again
    float                  m_armedUntil = 0.0f;     ///< the second press of "a new career"
};

}   // namespace sunstreak
