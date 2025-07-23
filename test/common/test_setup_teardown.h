/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: 2025 Sagemcom
**
** This code is subject to the terms of the BSD+Patent license.
**
** See LICENSE file for more details.
**
****************************************************************************/

#ifndef __TEST_COMMON_TEST_SETUP_TEARDOWN_H__
#define __TEST_COMMON_TEST_SETUP_TEARDOWN_H__

typedef struct {
    bool app_start;
    bool load_netmodel;
} test_setup_teardown_t;

int test_setup(void** state);
int test_teardown(void** state);

#endif
