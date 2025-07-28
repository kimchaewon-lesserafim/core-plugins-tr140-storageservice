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

#ifndef __TEST_START_STOP_H__
#define __TEST_START_STOP_H__

void test_storage_can_be_started_and_stopped(void** state);
void test_storage_addStorage(void** state);
void test_storage_addShare(void** state);
void test_storage_checkSMBConfig(void** state);

#endif // __TEST_START_STOP_H__
