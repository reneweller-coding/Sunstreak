/**
 * @file RouteTests.h
 * @brief The tests of the journey planner, called by TestMain.cpp.
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Plans journeys and checks them.
 * @param[in] check  reports a result and what was checked
 */
void routePlanTests( void ( *check )( bool, const char * ) );
