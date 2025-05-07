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
#include "storage.h"
#include <yajl/yajl_gen.h>
#include <amxj/amxj_variant.h>

#define ME "user"

#define USERNAME "Username"
#define PASSWORD_EMPTY_STR ""
#define STRING_EMPTY(TEXT) ((TEXT == NULL) || (*TEXT == 0))

/**
 * @brief Find all user accounts at startup and add them to smb controller
 *
 */
void init_user_accounts(void) {
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    amxd_object_t* users = amxd_dm_findf(get_dm(), "%s.UserAccount.", active_storage);

    when_null_trace(users, exit, ERROR, "Problem get %s.UserAccount.", active_storage);

    amxc_llist_for_each(it, (&users->instances)) {
        amxd_object_t* user = amxc_llist_it_get_data(it, amxd_object_t, it);
        char* username = amxd_object_get_value(cstring_t, user, "Username", NULL);
        char* password = amxd_object_get_value(cstring_t, user, "Password", NULL);
        if((username != NULL) && (password != NULL) && strcmp(password, PASSWORD_EMPTY_STR)) {

            // Clear Password must not be saved
            amxd_object_set_value(cstring_t, user, "Password", PASSWORD_EMPTY_STR);
        }
        free(username);
        free(password);
    }
exit:
    return;
}

void user_added(const amxc_var_t* data) {
    const char* user_path = NULL;
    amxd_object_t* user_object = NULL;
    const amxc_var_t* username_var = NULL;
    const amxc_var_t* password_var = NULL;
    const char* username = NULL;
    const char* password = NULL;
    const amxc_var_t* user_parameters = NULL;

    when_null_trace(data, exit, ERROR, "data is NULL");

    user_path = GET_CHAR(data, "object");
    when_null_trace(user_path, exit, ERROR, "object is NULL");

    user_object = amxd_dm_findf(get_dm(), "%s", user_path);
    when_null_trace(user_object, exit, ERROR, "user object is NULL");

    user_parameters = amxc_var_get_path(data, "parameters", AMXC_VAR_FLAG_DEFAULT);

    username_var = amxc_var_get_key(user_parameters, "Username", AMXC_VAR_FLAG_DEFAULT);
    password_var = amxc_var_get_key(user_parameters, "Password", AMXC_VAR_FLAG_DEFAULT);
    when_null_trace(username_var, exit, ERROR, "Failed to get username");
    when_null_trace(password_var, exit, ERROR, "Failed to get password");
    username = GET_CHAR(username_var, NULL);
    password = GET_CHAR(password_var, NULL);
    when_null_trace(username, exit, ERROR, "Failed to get username");
    when_null_trace(password, exit, ERROR, "Failed to get password");

    SAH_TRACEZ_ERROR(ME, "User added [%s,*****]", username);

    // Clear Password must not be saved
    amxd_object_set_value(cstring_t, user_object, "Password", PASSWORD_EMPTY_STR);

exit:
    return;
}

void user_info_changed(const amxc_var_t* data) {
    const char* user_path = NULL;
    amxd_object_t* user_object = NULL;
    const char* old_username = NULL;
    const char* new_username = NULL;
    const char* password = NULL;
    const amxc_var_t* user_parameters = NULL;
    const amxc_var_t* username_var = NULL;

    SAH_TRACEZ_ERROR(ME, "user_info_changed");
    when_null_trace(data, exit, ERROR, "data is NULL");

    user_parameters = amxc_var_get_path(data, "parameters", AMXC_VAR_FLAG_DEFAULT);
    when_null_trace(user_parameters, exit, ERROR, "parameters is NULL");

    user_path = GET_CHAR(data, "path");
    when_null_trace(user_path, exit, ERROR, "path is NULL");

    user_object = amxd_dm_findf(get_dm(), "%s", user_path);
    when_null_trace(user_object, exit, ERROR, "user object is NULL");

    password = GET_CHAR(amxd_object_get_param_value(user_object, "Password"), NULL);
    when_null_trace(password, exit, ERROR, "Failed to get password");

    username_var = GET_ARG(user_parameters, USERNAME);
    if(username_var != NULL) {
        old_username = GET_CHAR(username_var, "from");
        new_username = GET_CHAR(username_var, "to");
        SAH_TRACEZ_ERROR(ME, "Username updated [%s to %s]", old_username, new_username);
    } else {
        old_username = GET_CHAR(amxd_object_get_param_value(user_object, "Username"), NULL);
        new_username = old_username;
        SAH_TRACEZ_ERROR(ME, "Password updated for [%s,*****]", old_username);
    }

    if(username_var == NULL) {
        // Clear Password must not be saved
        amxd_object_set_value(cstring_t, user_object, "Password", PASSWORD_EMPTY_STR);
    }

exit:
    return;
}
