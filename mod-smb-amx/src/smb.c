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

#include "smb.h"

#define ME "smb"

#define string_empty(X) ((X == NULL) || (*X == '\0'))
#define Max1            (sizeof(spechar) / 3)

typedef struct share_info_s {
    char* name;
    char* path;
    char* nls_encoding;
    char* valid_users;
    char* write_list;
    bool readonly;
    uint8_t user_access;
    amxc_llist_it_t it;
} share_info_t;

enum {
    KSMBD_STOPPED,
    KSMBD_STOPPING,
    KSMBD_STARTING,
    KSMBD_STARTED
};

static amxm_module_t* mod = NULL;
static amxp_subproc_t* ksmbd_proc = NULL;
static amxp_timer_t* daemon_timer = NULL;
static netmodel_query_t* lan_query = NULL;
static char* lan_ifname = NULL;
static char* workgroup = NULL;
static uint8_t ksmbd_proc_status = KSMBD_STOPPED;
static int user_configured = false;
static bool smb_enabled = false;
static bool auth_global_policy = false;
static bool readOnly_global_policy = false;
static amxc_llist_t share_list;

/**
 * @brief Retrieves the NetBIOS name from the DNS host.
 *
 * @return const char* The NetBIOS name.
 */
static const char* get_netbios_name_from_dns_host(void) {
    return SMB_DEFAULT_NETBIOS_NAME;
}

/**
 * @brief Prepare ksmbd configuration files.
 */
static int prepare_ksmbd_conf_files(void) {
    int rv = -1;
    FILE* fp = NULL;
    amxc_string_t file;
    amxc_string_init(&file, 0);

    SAH_TRACEZ_NOTICE(ME, "Create ksmbd  directory if doesn't exist");
    rv = mkdir(SMB_CONF_FILE_PATH, S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);

    if((rv < 0) && (errno != EEXIST)) {
        SAH_TRACEZ_ERROR(ME, "Could not create ksmbd directory (errno=%d)", errno);
        goto exit;
    }

    SAH_TRACEZ_NOTICE(ME, "Create ksmbd user management file if doesn't exist");
    amxc_string_setf(&file, "%s/%s", SMB_CONF_FILE_PATH, SMB_PSWD_FILE_NAME);
    if(access(amxc_string_get(&file, 0), F_OK) == -1) {

        fp = fopen(amxc_string_get(&file, 0), "w+");
        when_null_trace(fp, exit, ERROR, "Could not create ksmbd user DB file: %s (errno=%d)", amxc_string_get(&file, 0), errno);

        // add the user "nobody" that will be used for guest clients access
        fprintf(fp, "nobody:NULL\n");
        fclose(fp);
    }

    SAH_TRACEZ_NOTICE(ME, "Create ksmbd configuration file if doesn't exist");
    amxc_string_setf(&file, "%s/%s", SMB_CONF_FILE_PATH, SMB_CONF_FILE_NAME);

    if(access(amxc_string_get(&file, 0), F_OK) == -1) {

        fp = fopen(amxc_string_get(&file, 0), "w+");
        when_null_trace(fp, exit, ERROR, "Could not open CIFSD conf file: %s (errno=%d)", amxc_string_get(&file, 0), errno);
        fclose(fp);
    }
    rv = 0;
exit:
    amxc_string_clean(&file);
    return rv;
}

/**
 * @brief Writes the SMB shares configuration to the specified file pointer.
 *
 * @param fp The file pointer to write the configuration to.
 */
void write_shares_conf(FILE* fp) {

    user_configured = false;
    amxc_llist_it_t* share = amxc_llist_get_first(&share_list);
    while(share != NULL) {
        share_info_t* share_info = amxc_llist_it_get_data(share, share_info_t, it);
        fprintf(fp, "[%s]\n", share_info->name);
        fprintf(fp, "\tcomment = Share %s directory\n", share_info->name);
        fprintf(fp, "\tpath = %s\n", share_info->path);
        fprintf(fp, "\tbrowseable = yes\n");
        fprintf(fp, "\tfollow symlinks = no\n");
        fprintf(fp, "\tencoding = %s\n", share_info->nls_encoding);
        // if Auth is required as global policy OR THIS share need Auth
        if(auth_global_policy || (share_info->user_access & SMB_MASK)) {
            fprintf(fp, "\tvalid users = %s\n", share_info->valid_users);
            if(share_info->readonly == true) {
                // Set as read only, it is weakest right so every valid users will have at least this right
                fprintf(fp, "\tread only = yes\n");
                // And if we are not in Read only for all shares add all users who have write right access to write list
                if(readOnly_global_policy == false) {
                    fprintf(fp, "\twrite list = %s\n", share_info->write_list);
                }
            } else {
                fprintf(fp, "\twriteable = yes\n");
            }
        } else {
            fprintf(fp, "\tguest ok = yes\n");
            fprintf(fp, "\tguest only = yes\n");
            if(share_info->readonly == true) {
                //here we do not take care of account, so check global policy to choose between read only and writable permission
                if(readOnly_global_policy == false) {
                    fprintf(fp, "\twriteable = yes\n");
                } else {
                    fprintf(fp, "\tread only = yes\n");
                }
            } else {
                fprintf(fp, "\twriteable = yes\n");
            }
        }
        share = amxc_llist_it_get_next(share);
    }
}

/**
 * @brief Creates the ksmbd configuration file.
 */
void create_ksmbd_conf_file(void) {
    int rv = 0;
    FILE* fp = NULL;
    const char* netbios_name = NULL;
    amxc_string_t file;
    amxc_string_init(&file, 0);

    rv = prepare_ksmbd_conf_files();
    when_false(rv == 0, exit);

    amxc_string_setf(&file, "%s/%s", SMB_CONF_FILE_PATH, SMB_CONF_FILE_NAME);
    fp = fopen(amxc_string_get(&file, 0), "w+");
    when_null_trace(fp, exit, ERROR, "Could not open CIFSD conf file: %s (errno=%d)", amxc_string_get(&file, 0), errno);

    SAH_TRACEZ_NOTICE(ME, "Write cifsd configuration file");

    netbios_name = get_netbios_name_from_dns_host();
    amxc_string_t server_string;
    amxc_string_init(&server_string, 0);
    amxc_string_setf(&server_string, SMB_DEFAULT_SERVER_STRING, netbios_name);

    fprintf(fp, "[global]\n");
    fprintf(fp, "\tnetbios name = %s\n", (netbios_name != NULL) ? netbios_name : "");
    fprintf(fp, "\tworkgroup = %s\n", (workgroup != NULL) ? workgroup : "workgroup");
    fprintf(fp, "\tserver min protocol = SMB2_02\n");
    fprintf(fp, "\tserver string = %s\n", amxc_string_get(&server_string, 0));
    if(lan_ifname) {
        fprintf(fp, "\tinterfaces = %s\n", lan_ifname);
        fprintf(fp, "\tbind interfaces only = yes\n");
    }
    fprintf(fp, "\tipc timeout = 10\n");
    fprintf(fp, "\tdeadtime = 15\n");
    amxc_string_clean(&server_string);
    if(auth_global_policy == false) {
        fprintf(fp, "\tmap to guest = bad user\n");
    }
    write_shares_conf(fp);

    fclose(fp);
exit:
    amxc_string_clean(&file);
}

/**
 * @brief Add a user to the SMB database.
 *
 * @param old_username The old username to add/update.
 * @param new_username The username to add/update.
 * @param password The password for the user.
 * @return unsigned int 0 if successful, otherwise an error code.
 */
unsigned int add_user_to_db(const char* username, const char* password) {
    int rv = -1;
    FILE* fp = NULL;
    amxc_string_t pwd_file;
    amxc_string_t cmd;
    amxc_string_init(&pwd_file, 0);
    amxc_string_init(&cmd, 0);
    when_null_trace(username, exit, ERROR, "username must be not null");
    when_null_trace(password, exit, ERROR, "Password must be not null");

    prepare_ksmbd_conf_files();

    amxc_string_setf(&cmd, "%s -a %s -p \"%s\"", SMBADMIN_BINARY, username, password);
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to run %s", SMBADMIN_BINARY);
    pclose(fp);
    rv = 0;
exit:
    amxc_string_clean(&pwd_file);
    amxc_string_clean(&cmd);
    return rv;
}

/**
 * @brief Update a user to the SMB database.
 *
 * @param old_username The old username to add/update.
 * @param new_username The username to add/update.
 * @param password The password for the user.
 * @return unsigned int 0 if successful, otherwise an error code.
 */
unsigned int update_user_in_db(const char* old_username, const char* new_username, const char* password) {
    int rv = -1;
    FILE* fp = NULL;
    amxc_string_t pwd_file;
    amxc_string_t cmd;
    amxc_string_init(&pwd_file, 0);
    amxc_string_init(&cmd, 0);
    when_null_trace(old_username, exit, ERROR, "old_username must be not null");
    when_null_trace(new_username, exit, ERROR, "new_username must be not null");
    when_null_trace(password, exit, ERROR, "Password must be not null");

    prepare_ksmbd_conf_files();

    // Case the old username is the new username : this the case of password update
    if(strcmp(old_username, new_username) == 0) {
        rv = del_user_from_db(old_username);
        when_false(rv == 0, exit);

        amxc_string_setf(&cmd, "%s -a %s -p \"%s\"", SMBADMIN_BINARY, new_username, password);
        fp = popen(amxc_string_get(&cmd, 0), "r");
        when_null_trace(fp, exit, ERROR, "Failed to run %s", SMBADMIN_BINARY);
        pclose(fp);
    } else {
        // Case of username update
        char buffer[SMB_DB_ENTRY_SIZE] = {0};
        long pos = 0;
        int found = 0;

        fp = fopen(amxc_string_get(&pwd_file, 0), "r+");
        when_null_trace(fp, exit, ERROR, "Failed to open %s", amxc_string_get(&pwd_file, 0));

        while(fgets(buffer, SMB_DB_ENTRY_SIZE, fp)) {
            if(strstr(buffer, old_username)) {
                pos = ftell(fp) - strlen(buffer);
                found = 1;
                break;
            }
        }

        if(found) {
            fseek(fp, pos, SEEK_SET);
            fprintf(fp, "%s", new_username);
            fseek(fp, pos + strlen(new_username), SEEK_SET);
            fprintf(fp, "%s", buffer + strlen(old_username));
        } else {
            SAH_TRACEZ_ERROR(ME, "No Username entry found for %s found in %s", old_username, amxc_string_get(&pwd_file, 0));
        }
        fclose(fp);
    }
    rv = 0;
exit:
    amxc_string_clean(&pwd_file);
    amxc_string_clean(&cmd);
    return rv;
}

/**
 * @brief Deletes a user from the SMB database.
 *
 * @param name The username to be deleted.
 * @return unsigned int 0 if successful, otherwise an error code.
 */
unsigned int del_user_from_db(const char* name) {
    int rv = -1;
    FILE* fp = NULL;
    amxc_string_t cmd;
    amxc_string_init(&cmd, 0);

    when_null_trace(name, exit, ERROR, "Username must be not null");
    amxc_string_setf(&cmd, "%s -d %s", SMBADMIN_BINARY, name);
    SAH_TRACEZ_NOTICE(ME, "%s", amxc_string_get(&cmd, 0));
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to run %s", SMBADMIN_BINARY);
    pclose(fp);
    rv = 0;
exit:
    amxc_string_clean(&cmd);
    return rv;
}

/**
 * @brief Loads the ksmbd kernel module.
 */
static void load_ksmbd_mod(void) {
    FILE* fp = NULL;
    amxc_string_t cmd;
    amxc_string_init(&cmd, 0);
    // Load ksmbd kernel module
    amxc_string_setf(&cmd, "%s start", KSMBD_MOD);
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to run %s start", KSMBD_MOD);
    pclose(fp);
exit:
    amxc_string_clean(&cmd);
}

/**
 * @brief Unloads the ksmbd kernel module.
 */
static void unload_ksmbd_mod(void) {
    FILE* fp = NULL;
    amxc_string_t cmd;
    amxc_string_init(&cmd, 0);

    // Unload ksmbd kernel module
    amxc_string_setf(&cmd, "%s stop", KSMBD_MOD);
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to run %s stop", KSMBD_MOD);
    pclose(fp);
exit:
    amxc_string_clean(&cmd);
}

/**
 * @brief Callback function for when ksmbd stops.
 *
 * @param event_name The name of the event.
 * @param event_data The data associated with the event.
 * @param priv Private data.
 */
static void ksmbd_stopped(UNUSED const char* const event_name,
                          const amxc_var_t* const event_data,
                          UNUSED void* const priv) {
    uint32_t exit_code = GET_UINT32(event_data, "ExitCode");

    SAH_TRACEZ_NOTICE(ME, "ksmbd stopped (code=%d)", exit_code);
    if(exit_code != 0) {
        SAH_TRACEZ_ERROR(ME, "Unexpected stop state (%d)", exit_code);
    }
    remove(SMB_LOCK_FILE_PATH);
    ksmbd_proc_status = KSMBD_STOPPED;

    // restart ksmbd if start is needed
    if(smb_enabled) {
        ksmbd_proc_status = KSMBD_STARTING;
        amxp_timer_start(daemon_timer, KSMBD_START_INTERVAL * 1000);
    } else {
        unload_ksmbd_mod();
    }
}

/**
 * @brief Callback function for the daemon timer.
 *
 * @param timer The timer object.
 * @param priv Private data.
 */
static void daemon_timer_cb(UNUSED amxp_timer_t* timer, UNUSED void* priv) {
    int retval = 1;
    const char* args[] = {SMB_BINARY, "--n", "--config="SMB_CONF_FILE, NULL};
    SAH_TRACEZ_NOTICE(ME, "wait-timer-expired start ksmbd");
    retval = amxp_subproc_vstart(ksmbd_proc, (char**) args);
    switch(retval) {
    case -1:
        SAH_TRACEZ_ERROR(ME, "Error calling ksmbd process");
        amxp_timer_start(daemon_timer, KSMBD_START_INTERVAL * 1000);
        break;
    case 1:
        SAH_TRACEZ_ERROR(ME, "Killing ksmbd process that timed out");
        amxp_subproc_kill(ksmbd_proc, SIGKILL);
        amxp_timer_start(daemon_timer, KSMBD_START_INTERVAL * 1000);
        break;
    default:
        retval = amxp_slot_connect(ksmbd_proc->sigmngr, "stop", NULL, ksmbd_stopped, NULL);
        if(retval != 0) {
            SAH_TRACEZ_ERROR(ME, "cannot connect slot to ksmbd %d", retval);
            ksmbd_proc_status = KSMBD_STOPPED;
        } else {
            SAH_TRACEZ_NOTICE(ME, "Started ksmbd with pid %d", amxp_subproc_get_pid(ksmbd_proc));
            ksmbd_proc_status = KSMBD_STARTED;
        }
    }
}

/**
 * @brief Starts the ksmbd process.
 */
static void start_ksmbd(void) {
    SAH_TRACEZ_NOTICE(ME, "Starting ksmbd ... status(%d)", ksmbd_proc_status);
    if((ksmbd_proc_status == KSMBD_STOPPED)) {
        load_ksmbd_mod();
        // Wait a while to the kernel module to be ready
        ksmbd_proc_status = KSMBD_STARTING;
        amxp_timer_start(daemon_timer, KSMBD_START_INTERVAL * 1000);
    }
}

/**
 * @brief Stops the ksmbd process.
 */
static void stop_ksmbd(void) {
    int rv = -1;
    SAH_TRACEZ_NOTICE(ME, "Stopping ksmbd ... status(%d)", ksmbd_proc_status);
    if(ksmbd_proc_status == KSMBD_STARTING) {
        amxp_timer_stop(daemon_timer);
    }
    if((ksmbd_proc_status == KSMBD_STARTED) || (ksmbd_proc_status == KSMBD_STARTING)) {
        amxp_subproc_kill(ksmbd_proc, SIGTERM);
        ksmbd_proc_status = KSMBD_STOPPING;
        rv = amxp_subproc_wait(ksmbd_proc, 3);
        SAH_TRACEZ_NOTICE(ME, "ksmbd amxp_subproc_wait (rv: %d)", rv);
        if(rv == 0) {
            ksmbd_proc_status = KSMBD_STOPPED;
            remove(SMB_LOCK_FILE_PATH);
            unload_ksmbd_mod();
        }
    }
}

/**
 * @brief Reloads the ksmbd configuration.
 */
static void reload_conf(void) {
    if(smb_enabled) {
        stop_ksmbd();
        create_ksmbd_conf_file();
        start_ksmbd();
    }
}

/**
 * @brief Callback function for when the LAN interface changes.
 *
 * @param sig_name The name of the signal.
 * @param data The data associated with the signal.
 * @param priv Private data.
 */
static void lan_intf_changed(UNUSED const char* sig_name, const amxc_var_t* data, UNUSED void* priv) {
    free(lan_ifname);
    if((amxc_var_type_of(data) != AMXC_VAR_ID_NULL) && !string_empty(GET_CHAR(data, NULL))) {
        lan_ifname = strdup(GET_CHAR(data, NULL));
    } else {
        lan_ifname = NULL;
    }
    SAH_TRACEZ_NOTICE(ME, "LAN interface changed: %s", lan_ifname);
    reload_conf();
}

/**
 * @brief Starts the netmodel callback.
 */
static void start_netmodel_callback(void) {
    lan_query = netmodel_openQuery_getFirstParameter("lan", MOD_NAME, "NetDevName", "netdev-bound", "down", lan_intf_changed, NULL);
}

/**
 * @brief Stops the netmodel callback.
 */
static void stop_netmodel_callback(void) {
    netmodel_closeQuery(lan_query);
    lan_query = NULL;
}

/**
 * @brief Clean SMB share list
 */
static void share_list_clean(amxc_llist_it_t* it) {
    share_info_t* info = amxc_container_of(it, share_info_t, it);
    if(info && info->name) {
        free(info->name);
    }
    if(info && info->path) {
        free(info->path);
    }
    if(info && info->nls_encoding) {
        free(info->nls_encoding);
    }
    if(info && info->valid_users) {
        free(info->valid_users);
    }
    if(info && info->write_list) {
        free(info->write_list);
    }
    free(info);
}

/**
 * @brief Reset the SMB configuration.
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int smb_reset_conf(UNUSED const char* function_name,
                          UNUSED amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {

    amxc_llist_clean(&share_list, share_list_clean);
    amxc_llist_init(&share_list);

    return 0;
}

/**
 * @brief Reloads the SMB configuration.
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int smb_reload_conf(UNUSED const char* function_name,
                           amxc_var_t* args,
                           UNUSED amxc_var_t* ret) {

    int rv = -1;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");
    SAH_TRACEZ_NOTICE(ME, "smb reload conf");
    smb_enabled = amxc_var_dyncast(bool, GET_ARG(args, "SMBEnable"));
    auth_global_policy = amxc_var_dyncast(bool, GET_ARG(args, "RequireAuthentication"));
    readOnly_global_policy = amxc_var_dyncast(bool, GET_ARG(args, "GlobalReadOnly"));
    free(workgroup);
    workgroup = amxc_var_dyncast(cstring_t, GET_ARG(args, "WorkGroup"));
    reload_conf();

    rv = 0;
exit:
    return rv;
}

/**
 * @brief Add SMB user config
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int add_user(UNUSED const char* function_name,
                    amxc_var_t* args,
                    UNUSED amxc_var_t* ret) {
    int rv = -1;
    const char* username = NULL;
    const char* password = NULL;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");

    username = GET_CHAR(args, "username");
    password = GET_CHAR(args, "password");
    SAH_TRACEZ_NOTICE(ME, "Add user info [%s,****] to smbpwd.db", username);
    add_user_to_db(username, password);
    reload_conf();

    rv = 0;
exit:
    return rv;
}

/**
 * @brief Update SMB user config
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int update_user(UNUSED const char* function_name,
                       amxc_var_t* args,
                       UNUSED amxc_var_t* ret) {
    int rv = -1;
    const char* old_username = NULL;
    const char* new_username = NULL;
    const char* password = NULL;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");

    old_username = GET_CHAR(args, "old_username");
    new_username = GET_CHAR(args, "new_username");
    password = GET_CHAR(args, "password");
    SAH_TRACEZ_NOTICE(ME, "Update user info [%s,%s,****] in smbpwd.db", old_username, new_username);
    update_user_in_db(old_username, new_username, password);
    reload_conf();

    rv = 0;
exit:
    return rv;
}

/**
 * @brief Delete SMB user config
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int delete_user(UNUSED const char* function_name,
                       amxc_var_t* args,
                       UNUSED amxc_var_t* ret) {
    int rv = -1;
    const char* username = NULL;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");

    username = GET_CHAR(args, "Username");
    SAH_TRACEZ_NOTICE(ME, "Delete user info [%s] from smbpwd.db", username);
    del_user_from_db(username);
    reload_conf();

    rv = 0;
exit:
    return rv;
}

/**
 * @brief Add SMB share config
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int add_share(UNUSED const char* function_name,
                     amxc_var_t* args,
                     UNUSED amxc_var_t* ret) {
    int rv = -1;
    share_info_t* new_shareinfo = NULL;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");
    new_shareinfo = (share_info_t*) calloc(1, sizeof(share_info_t));
    new_shareinfo->name = amxc_var_dyncast(cstring_t, GET_ARG(args, "Name"));
    new_shareinfo->path = amxc_var_dyncast(cstring_t, GET_ARG(args, "Path"));
    new_shareinfo->nls_encoding = amxc_var_dyncast(cstring_t, GET_ARG(args, "NLSEncoding"));
    new_shareinfo->readonly = amxc_var_dyncast(bool, GET_ARG(args, "ReadOnly"));
    new_shareinfo->user_access = amxc_var_dyncast(uint8_t, GET_ARG(args, "UserAccess"));
    new_shareinfo->valid_users = amxc_var_dyncast(cstring_t, GET_ARG(args, "ValidUsers"));
    new_shareinfo->write_list = amxc_var_dyncast(cstring_t, GET_ARG(args, "WriteList"));
    SAH_TRACEZ_INFO(ME, "Add share %s", new_shareinfo->name);
    amxc_llist_it_init(&new_shareinfo->it);
    amxc_llist_append(&share_list, &new_shareinfo->it);
    rv = 0;
exit:
    return rv;
}

/**
 * @brief Starts or stops the SMB service.
 *
 * @param function_name The name of the function.
 * @param args The arguments for the function.
 * @param ret The return value of the function.
 * @return int 0 if successful, otherwise an error code.
 */
static int smb_start_stop(UNUSED const char* function_name,
                          amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {

    int rv = -1;
    when_null_trace(args, exit, ERROR, "Failed args is NULL");
    smb_enabled = GET_BOOL(args, "SMBEnable");
    SAH_TRACEZ_NOTICE(ME, "SMB %s", smb_enabled? "Enabled": "Disabled");
    if(smb_enabled) {
        start_netmodel_callback();
        start_ksmbd();
    } else {
        stop_ksmbd();
        stop_netmodel_callback();
    }
    rv = 0;
exit:
    return rv;
}

/**
 * @brief Module initialization function.
 *
 * @return int 0 if successful, otherwise an error code.
 */
static AMXM_CONSTRUCTOR module_init(void) {
    amxm_shared_object_t* so = NULL;
    int rv = -1;
    so = amxm_so_get_current();
    when_null(so, exit);

    rv = amxm_module_register(&mod, so, "smb");
    when_false(0 == rv, exit);

    rv = amxm_module_add_function(mod, "add-user", add_user);
    rv = amxm_module_add_function(mod, "update-user", update_user);
    rv = amxm_module_add_function(mod, "delete-user", delete_user);
    rv = amxm_module_add_function(mod, "add-share", add_share);
    rv += amxm_module_add_function(mod, "smb-start-stop", smb_start_stop);
    rv += amxm_module_add_function(mod, "smb-reset-conf", smb_reset_conf);
    rv += amxm_module_add_function(mod, "smb-reload-conf", smb_reload_conf);
    if(rv != 0) {
        SAH_TRACEZ_ERROR(ME, "Failed to add functions to module");
    }
    amxp_subproc_new(&ksmbd_proc);
    amxp_timer_new(&daemon_timer, daemon_timer_cb, NULL);
exit:
    return rv;
}

/**
 * @brief Module exit function.
 *
 * @return int 0 if successful, otherwise an error code.
 */
static AMXM_DESTRUCTOR module_exit(void) {
    free(lan_ifname);
    free(workgroup);
    amxc_llist_clean(&share_list, share_list_clean);
    amxc_llist_init(&share_list);
    amxp_subproc_delete(&ksmbd_proc);
    amxm_module_deregister(&mod);
    return 0;
}
