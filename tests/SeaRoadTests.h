/**
 * @file SeaRoadTests.h
 * @brief Tests of the tide over a causeway, the ice road and hairpins in tunnels.
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Runs the tests.
 * @param[in] check  reports one result
 */
void seaRoadTests( void ( *check )( bool, const char * ) );
