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
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxo/amxo.h>
#include <amxm/amxm.h>

#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>
#include <amxut/amxut_macros.h>
#include <yajl/yajl_gen.h>
#include <amxj/amxj_variant.h>

#include "storage-dm.h"
#include "storage.h"
#include "test_start_stop.h"
#include "test_utils.h"
#include "../mocks/mock.h"

#define ARRAY_SIZE(array) (int) (sizeof(array) / sizeof(array[0]))

void test_storage_can_be_started_and_stopped(UNUSED void** state) {
    amxut_dm_param_equals(bool, "StorageService.1.", "Enable", true);
}

void test_storage_addStorage(UNUSED void** state) {
    amxc_var_t ret;
    amxc_var_init(&ret);

    // Create a PhysicalMedium
    amxut_dm_load_odl("../odl/test_tr140-storageservice_physical_medium.odl");

    // Check PhysicalMedium Device Parameter
    amxut_dm_param_equals(cstring_t, "StorageService.1.PhysicalMedium.1.", "Device", "/dev/sda");

    // display PhysicalMedium data model
    if(amxb_get(amxb_be_who_has("StorageService."), "StorageService.1.PhysicalMedium.", 20, &ret, 10) == AMXB_STATUS_OK) {
        amxc_var_cast(&ret, AMXC_VAR_ID_JSON);
        const char* ret_str = amxc_var_constcast(jstring_t, &ret);
        SAH_TRACEZ_ERROR("TEST", "\nPhysical Mediumes : \n%s\n", ret_str);
    }

    // Create a LogicalVolume
    amxut_dm_load_odl("../odl/test_tr140-storageservice_logical_volume.odl");

    // Check PhysicalMedium Device Parameter
    amxut_dm_param_equals(cstring_t, "StorageService.1.LogicalVolume.1.", "Device", "/dev/sda1");
    amxut_dm_param_equals(cstring_t, "StorageService.1.LogicalVolume.1.", "MountPoint", "/mnt/KINGSTON");

    // display PhysicalMedium data model
    if(amxb_get(amxb_be_who_has("StorageService."), "StorageService.1.LogicalVolume.", 20, &ret, 10) == AMXB_STATUS_OK) {
        amxc_var_cast(&ret, AMXC_VAR_ID_JSON);
        const char* ret_str = amxc_var_constcast(jstring_t, &ret);
        SAH_TRACEZ_ERROR("TEST", "\nLogical Volumes : \n%s\n", ret_str);
    }

    amxut_bus_handle_events();
    amxc_var_clean(&ret);
}

void test_storage_addShare(UNUSED void** state) {
    int rv = 0;
    amxc_var_t net_args;
    amxc_var_t ret;
    amxc_var_init(&net_args);
    amxc_var_init(&ret);

    // Create a Folder
    amxut_dm_load_odl("../odl/test_tr140-storageservice_shared_folder.odl");

    // Check Folder Parameter
    amxut_dm_param_equals(cstring_t, "StorageService.1.LogicalVolume.1.Folder.1.", "Name", "/mnt/KINGSTON");

    // display PhysicalMedium data model
    if(amxb_get(amxb_be_who_has("StorageService."), "StorageService.1.LogicalVolume.1.Folder.", 20, &ret, 10) == AMXB_STATUS_OK) {
        amxc_var_cast(&ret, AMXC_VAR_ID_JSON);
        const char* ret_str = amxc_var_constcast(jstring_t, &ret);
        SAH_TRACEZ_ERROR("TEST", "\nFolders : \n%s\n", ret_str);
    }

    // Enable SMB
    amxc_var_set_type(&net_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &net_args, "SMBEnable", 1);
    if((rv = amxb_set(amxb_be_who_has("StorageService."), "StorageService.1.NetworkServer.", &net_args, &ret, 5)) != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR("TEST", "Enable smb Failed rv (%d)", rv);
        goto exit;
    }

    // Check SMBEnable Parameter
    amxut_dm_param_equals(bool, "StorageService.1.NetworkServer.", "SMBEnable", true);

exit:
    amxut_bus_handle_events();
    amxc_var_clean(&net_args);
    amxc_var_clean(&ret);
}

void test_storage_checkSMBConfig(UNUSED void** state) {
    char* expected_config = NULL;
    char* smb_config = NULL;

    // Read the expected SMB config
    expected_config = read_file_to_string("../common/expected_ksmbd.conf");

    // Read the created SMB config
    smb_config = read_file_to_string("/etc/ksmbd/ksmbd.conf");
    if(smb_config == NULL) {
        SAH_TRACEZ_ERROR("TEST", "Failed to loead created SMB Configuration");
        goto exit;
    }

    SAH_TRACEZ_ERROR("TEST", "\n SMB Configuration: \n%s\n", smb_config);
    // Compare the created config against the expected one
    _assert_string_equal(smb_config, expected_config, __FILE__, __LINE__);
exit:
    free(smb_config);
    free(expected_config);
}
