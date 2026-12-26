/**
 * @file SplitTests.h
 * @brief Tests of two players on a split screen, and that one player's drive stayed exactly as it was.
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Runs the tests.
 * @param[in] check  reports one result
 */
void splitTests( void ( *check )( bool, const char * ) );
