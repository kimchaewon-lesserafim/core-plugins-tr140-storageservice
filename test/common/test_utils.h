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

#ifndef __TEST_COMMON_TESTUTILS_H__
#define __TEST_COMMON_TESTUTILS_H__

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>

#include <amxo/amxo.h>

#include "test_setup_teardown.h"

void _test_trigger_wait(const char* signal);
#define test_trigger_wait(object) _test_trigger_wait("wait:" object)

void test_init_dummy_fn_resolvers(amxo_parser_t* parser);

char* read_file_to_string(const char* filename);

#endif
