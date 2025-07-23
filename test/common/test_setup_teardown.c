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
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_object_event.h>
#include <amxd/amxd_transaction.h>

#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>
#include <amxut/amxut_macros.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "../mocks/mock.h"
#include "test_setup_teardown.h"
#include "test_utils.h"

#include "storage.h"
#include "storage-dm.h"
#define ARRAY_SIZE(array) (int) (sizeof(array) / sizeof(array[0]))

static test_setup_teardown_t test_default_state = {
    .app_start = true,
    .load_netmodel = true,
};

static void test_init_storage_fn_resolvers(amxo_parser_t* parser) {
    struct {
        const char* name;
        amxo_fn_ptr_t impl;
    } func[] = {
        {"app_start", AMXO_FUNC(_app_start)},
        {"smb_conf_changed", AMXO_FUNC(_smb_conf_changed)},
        {"logicalvolume_changed", AMXO_FUNC(_logicalvolume_changed)},
        {"folder_changed", AMXO_FUNC(_folder_changed)},
        {"user_access_changed", AMXO_FUNC(_user_access_changed)},
        {"useraccount_removed", AMXO_FUNC(_useraccount_removed)},
        {"useraccount_added", AMXO_FUNC(_useraccount_added)},
        {"user_info_changed", AMXO_FUNC(_user_info_changed)},
        {"useraccount_changed", AMXO_FUNC(_useraccount_changed)},
    };

    //events
    for(int i = 0; i < ARRAY_SIZE(func); i++) {
        assert_int_equal(amxo_resolver_ftab_add(parser, func[i].name, func[i].impl), 0);
    }
    assert_int_equal(amxo_resolver_import_open(parser, "/usr/lib/amx/modules/mod-dmext.so", "mod-dmext", 0), 0);
}

int test_setup(void** state) {
    amxd_object_t* root = NULL;
    amxd_dm_t* dm = NULL;
    amxo_parser_t* parser = NULL;
    int retval = 0;
    test_setup_teardown_t* test_state = NULL;
    const char* odl =
        "%config {"
        "    include-dirs = ["
        "        \"../../odl/\""
        "    ];"
        "    modules = {"
        "        storage-directory = \"" MOD_DIR "\","
        "        fw-directory = \"../common/modules/\""
        "    };"
        "    ip_intf_lan = \"Device.IP.Interface.2.\";"
        "    active_storage = \"StorageService.1\";"
        "}"
        "include \"tr140-storageservice_definition.odl\";";

    if(*state == NULL) {
        *state = &test_default_state;
    }
    test_state = *state;

    amxut_bus_setup(NULL);
    sahTraceSetLevel(TRACE_LEVEL_INFO);
    sahTraceAddZone(TRACE_LEVEL_INFO, "storage");
    sahTraceAddZone(TRACE_LEVEL_INFO, "physicalmedium");
    sahTraceAddZone(TRACE_LEVEL_INFO, "logicalvolume");
    sahTraceAddZone(TRACE_LEVEL_INFO, "user");
    sahTraceAddZone(TRACE_LEVEL_INFO, "smbcontroller");
    sahTraceAddZone(TRACE_LEVEL_INFO, "smb");

    dm = amxut_bus_dm();
    parser = amxut_bus_parser();
    assert_non_null(dm);
    assert_non_null(parser);
    root = amxd_dm_get_root(dm);
    assert_non_null(root);

    test_init_dummy_fn_resolvers(parser);
    test_init_storage_fn_resolvers(parser);


    amxp_sigmngr_enable(&(dm->sigmngr), false);
    if(test_state->load_netmodel) {
        amxut_dm_load_odl("../odl/test_ip.odl");
        amxut_dm_load_odl("../odl/test_netmodel.odl");
    }
    amxp_sigmngr_enable(&(dm->sigmngr), true);
    if(test_state->load_netmodel) {
        test_trigger_wait("NetModel.");
    }
    if(test_state->load_netmodel) {
        test_trigger_wait("done");
    }

    retval = amxo_parser_parse_string(parser, odl, root);
    printf("PARSER MESSAGE = %s\n", amxc_string_get(&parser->msg, 0));
    assert_int_equal(retval, 0);

    assert_int_equal(_main(AMXO_START, dm, amxut_bus_parser()), 0);

    if(test_state->app_start) {
        amxd_object_emit_signal(amxd_dm_get_object(dm, "StorageService"), "app:start", NULL);
    }

    retval = amxo_parser_parse_file(parser, "../../odl/defaults.d/00_tr140-storageservice_default.odl", root);
    printf("PARSER MESSAGE = %s\n", amxc_string_get(&parser->msg, 0));
    assert_int_equal(retval, 0);

    amxut_bus_handle_events();

    return 0;
}

int test_teardown(UNUSED void** state) {
    amxd_object_emit_signal(amxd_dm_get_object(amxut_bus_dm(), "StorageService"), "app:stop", NULL);
    assert_int_equal(_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser()), 0);
    amxut_bus_handle_events();
    amxut_bus_teardown(NULL);
    return 0;
}
