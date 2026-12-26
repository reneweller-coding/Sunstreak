/**
 * @file CareerTests.h
 * @brief The tests of the courier career, called by TestMain.cpp.
 * @author Rene Weller
 */
#pragma once

/**
 * @brief Checks the goods, the boards, the parts, the save and the balance.
 * @param[in] check  reports a result and what was checked
 */
void careerTests( void ( *check )( bool, const char * ) );
