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
#include "storage-dm.h"

#define ME "storage"

/**
 * Handle User account add new instance.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _useraccount_added(UNUSED const char* const sig_name,
                        const amxc_var_t* data,
                        UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }

    SAH_TRACEZ_NOTICE(ME, "Useraccount added");
    user_added(data);
}

/**
 * Handle changes to the UserAccount Password.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _user_info_changed(UNUSED const char* const sig_name,
                        const amxc_var_t* const data,
                        UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "Useraccount info changed");
    user_info_changed(data);
}

/**
 * Handle changes to the UserAccount object.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _useraccount_changed(UNUSED const char* const sig_name,
                          const amxc_var_t* const data,
                          UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "Useraccount changed");
    useraccount_changed(data);
}

/**
 * Handle User account delete instance.
 *
 * @param object The pointer to the deleted user object.
 * @param param The user object parameters.
 * @param reason The event reason.
 * @param data The data associated with the event.
 * @param retval The returned values container variable.
 * @param priv Private data.
 */
amxd_status_t _useraccount_removed(amxd_object_t* object,
                                   UNUSED amxd_param_t* param,
                                   amxd_action_t reason,
                                   const amxc_var_t* const data,
                                   UNUSED amxc_var_t* const retval,
                                   UNUSED void* priv) {
    amxd_status_t rv = amxd_status_invalid_action;
    amxc_var_t ret;
    amxc_var_t args;

    amxc_var_init(&ret);
    amxc_var_init(&args);

    if((data == NULL) || (get_dm() == NULL)) {
        goto exit;
    }
    when_false_trace(reason == action_object_destroy, exit, ERROR, "Wrong reason: got %d, expected %d", reason, action_object_destroy);
    rv = amxd_status_invalid_function_argument;
    when_null_trace(object, exit, ERROR, "Object is null");
    when_false_status(object->type == amxd_object_instance, exit, rv = amxd_status_ok);

    amxd_object_get_params(object, &args, amxd_dm_access_protected);
    rv = amxm_execute_function("smb", "smb", "delete-user", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Failed run delete-user for smb controller rv=%d", rv);

exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    return rv;
}

/**
 * Handle changes to the LogicalVolume object.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _logicalvolume_changed(UNUSED const char* const sig_name,
                            const amxc_var_t* const data,
                            UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "Logicalvolume changed");
    logicalvolume_changed(data);
}

/**
 * Handle changes to the Folder object.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _folder_changed(UNUSED const char* const sig_name,
                     const amxc_var_t* const data,
                     UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "Folder changed");
    folder_changed(data);
}

/**
 * Handle changes to the UserAccess object.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _user_access_changed(UNUSED const char* const sig_name,
                          const amxc_var_t* const data,
                          UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "Useraccess changed");
    user_access_changed(data);
}

/**
 * Handle changes to the SMB configuration.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _smb_conf_changed(UNUSED const char* const sig_name,
                       const amxc_var_t* const data,
                       UNUSED void* const priv) {
    if((data == NULL) || (get_dm() == NULL)) {
        return;
    }
    SAH_TRACEZ_NOTICE(ME, "SMB configuration changed");
    smb_start_stop();
}

/**
 * Debugging function to print events.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _print_event(const char* const sig_name,
                  const amxc_var_t* const data,
                  UNUSED void* const priv) {
    SAH_TRACEZ_NOTICE(ME, "Event received - %s\n", sig_name);
    if(data != NULL) {
        printf("Event data = \n");
        fflush(stdout);
        amxc_var_dump(data, STDOUT_FILENO);
    }
}
