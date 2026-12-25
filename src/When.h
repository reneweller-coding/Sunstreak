/**
 * @file When.h
 * @brief When a "drives" or "home" line holds (Customs.h reads and asks it).
 * @author Rene Weller
 */
#pragma once

#include <cstdint>

namespace sunstreak
{

/** @brief When a "drives" or "home" line holds. All zero: always. */
struct When
{
    uint8_t m_days = 0;          ///< "on": a bit per weekday, Monday first (0: any)
    int8_t  m_from = -1;         ///< "from H to H": the first hour (-1: any)
    int8_t  m_to = -1;           ///< and the hour it ends before
    bool    m_winter = false;    ///< "winter": snow lies or falls
    bool    m_term = false;      ///< "term": a school day

    /**
     * @brief Whether there is any condition at all.
     * @return true if the line holds only at its time
     */
    bool any() const { return m_days != 0 || m_from >= 0 || m_winter || m_term; }
};

}   // namespace sunstreak
