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
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxm/amxm.h>
#include <amxb/amxb.h>

static amxc_var_t* set_service_args = NULL;
static amxc_var_t* delete_service_args = NULL;
static amxm_module_t* mod = NULL;

static int set_service(UNUSED const char* function_name,
                       amxc_var_t* args,
                       amxc_var_t* ret) {
    amxc_var_t* var = NULL;

    amxc_var_set_type(ret, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, ret, "id", GET_CHAR(args, "id"));

    if(set_service_args == NULL) {
        amxc_var_new(&set_service_args);
        amxc_var_set_type(set_service_args, AMXC_VAR_ID_LIST);
    }

    var = amxc_var_add_new(set_service_args);
    amxc_var_move(var, args);

    return 0;
}

static int delete_service(UNUSED const char* function_name,
                          amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {
    amxc_var_t* var = NULL;

    if(delete_service_args == NULL) {
        amxc_var_new(&delete_service_args);
        amxc_var_set_type(delete_service_args, AMXC_VAR_ID_LIST);
    }

    var = amxc_var_add_new(delete_service_args);
    amxc_var_move(var, args);
    return 0;
}

static int test_get_set_service_args(UNUSED const char* function_name,
                                     UNUSED amxc_var_t* args,
                                     amxc_var_t* ret) {
    amxc_var_move(ret, set_service_args); // test should call 'test_get_set_service_args' to avoid memory leak
    amxc_var_delete(&set_service_args);
    return 0;
}

static int test_get_delete_service_args(UNUSED const char* function_name,
                                        UNUSED amxc_var_t* args,
                                        amxc_var_t* ret) {
    amxc_var_move(ret, delete_service_args); // test should call 'test_get_delete_service_args' to avoid memory leak
    amxc_var_delete(&delete_service_args);
    return 0;
}

static AMXM_CONSTRUCTOR module_start(void) {
    amxm_shared_object_t* so = amxm_so_get_current();

    amxm_module_register(&mod, so, "fw");
    amxm_module_add_function(mod, "set_service", set_service);
    amxm_module_add_function(mod, "delete_service", delete_service);

    // helpers for the unit tests
    amxm_module_add_function(mod, "test_get_set_service_args", test_get_set_service_args);
    amxm_module_add_function(mod, "test_get_delete_service_args", test_get_delete_service_args);

    return 0;
}

static AMXM_DESTRUCTOR module_stop(void) {
    amxc_var_delete(&set_service_args);
    amxc_var_delete(&delete_service_args);
    amxm_module_deregister(&mod);
    return 0;
}
