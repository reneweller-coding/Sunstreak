/**
 * @file SledTests.h
 * @brief The tests of the snowmobile and of the way to Antarctica, called by TestMain.cpp.
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Checks the snowmobile, who chooses no place of the ice, and the crossings there and back.
 * @param[in] check  reports a result and what was checked
 */
void sledTests( void ( *check )( bool, const char * ) );

/**
 * @brief The way through Antarctica is never empty: what the bake of whole stages places (--way runs it alone).
 * @param[in] check  reports a result and what was checked
 */
void wayTests( void ( *check )( bool, const char * ) );
