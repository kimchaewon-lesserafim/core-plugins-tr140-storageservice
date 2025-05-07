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

#include <stdlib.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include "../mocks/mock.h"
#include "../common/test_utils.h"
#include "test_start_stop.h"

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_storage_can_be_started_and_stopped, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_storage_addStorage, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_storage_addShare, test_setup, test_teardown),
        cmocka_unit_test_setup_teardown(test_storage_checkSMBConfig, test_setup, test_teardown),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
