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

#define ME "smbcontroller"

#define SMB_FIREWALL_LISTEN_RULE      "smb-listen"
#define Max1                          (sizeof(spechar) / 3)
#define SMB_MASK                      (2)
#define READ_MASK                     (4)
#define WRITE_MASK                    (2)
#define MAX_VALID_USERS_SIZE          256

typedef struct {
    char valid_users[MAX_VALID_USERS_SIZE];
    char write_list[MAX_VALID_USERS_SIZE];
} valid_users_t;

static uint32_t smb_port = 445;
static const unsigned char spechar [] [3] = {
    { /*'a'*/ 0x61, 0xa0, 0xa6}, { /*'e'*/ 0x65, 0xa8, 0xab},
    { /*'i'*/ 0x69, 0xac, 0xaf}, { /*'c/ç'*/ 0x63, 0xa7, 0xa7},
    { /*'o'*/ 0x6f, 0xb2, 0xb6}, { /*'o'*/ 0x6f, 0xb8, 0xb8},
    { /*'u'*/ 0x75, 0xb9, 0xbc}, { /*'n'*/ 0x6e, 0xb1, 0xb1},
    { /*'y'*/ 0x79, 0xbd, 0xbd}, { /*'y'*/ 0x79, 0xbd, 0xbf},
    { /*'A'*/ 0x41, 0x80, 0x86}, { /*'B'*/ 0x42, 0x9f, 0x9f},
    { /*'E'*/ 0x45, 0x88, 0x8b}, { /*'I'*/ 0x49, 0x8c, 0x8f},
    { /*'C'*/ 0x43, 0x87, 0x87}, { /*'O'*/ 0x4f, 0x92, 0x96},
    { /*'O'*/ 0x4f, 0x98, 0x98}, { /*'U'*/ 0x55, 0x99, 0x9c},
    { /*'Y'*/ 0x59, 0x9d, 0x9d}, { /*'D'*/ 0x44, 0x90, 0x90},
    { /*'N'*/ 0x4e, 0x91, 0x91}, { /*other:'_'*/ 0x5f, 0x97, 0x97},
    { /*other:'_'*/ 0x5f, 0x9e, 0x9e}, { /*other:'_'*/ 0x5f, 0xbe, 0xbe},
    { /*other:'_'*/ 0x5f, 0xb0, 0xb0}, { /*other:'_'*/ 0x5f, 0xb7, 0xb7}
};

/**
 * Create a firewall rule for SMB.
 *
 * @param name The name of the rule.
 * @param proto The protocol (e.g., "tcp").
 * @param port The port number.
 * @param iface The network interface.
 * @param ip_ver The IP version (4 or 6).
 */
static void create_smb_firewall_rule(const char* name, const char* proto, uint32_t port, const char* iface, int ip_ver) {
    int rv = 0;
    amxc_var_t ret;
    amxc_var_t args;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    when_null_trace(name, exit, ERROR, "name is NULL");
    when_null_trace(proto, exit, ERROR, "proto is NULL");
    when_null_trace(iface, exit, ERROR, "iface is NULL");

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "id", name);
    amxc_var_add_key(cstring_t, &args, "protocol", proto);
    amxc_var_add_key(cstring_t, &args, "interface", iface);
    amxc_var_add_key(uint32_t, &args, "destination_port", port);
    amxc_var_add_key(uint32_t, &args, "ipversion", ip_ver);
    amxc_var_add_key(bool, &args, "enable", true);
    rv = amxm_execute_function("fw", "fw", "set_service", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Module failed to execute function set_service");
exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
}

/**
 * Destroy a firewall rule for SMB.
 *
 * @param id The ID of the rule to destroy.
 */
static void destroy_smb_firewall_rule(const char* id) {
    int rv = 0;
    amxc_var_t ret;
    amxc_var_t args;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    when_null_trace(id, exit, ERROR, "name is NULL");

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "id", id);
    rv = amxm_execute_function("fw", "fw", "delete_service", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Module failed to execute function delete_service");
exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
}

/**
 * Create firewall rules for SMB.
 */
static void smb_create_firewall_rules(void) {
    const char* iface = GET_CHAR(get_config(), "ip_intf_lan");
    create_smb_firewall_rule(SMB_FIREWALL_LISTEN_RULE, "6", smb_port, iface, 4);
    create_smb_firewall_rule(SMB_FIREWALL_LISTEN_RULE "6", "6", smb_port, iface, 6);
}

void smb_destroy_firewall_rules(void) {
    destroy_smb_firewall_rule(SMB_FIREWALL_LISTEN_RULE);
    destroy_smb_firewall_rule(SMB_FIREWALL_LISTEN_RULE "6");
}

void smb_start_stop(void) {
    int rv = 0;
    bool smb_enable = false;
    amxc_var_t args;
    amxc_var_t ret;

    SAH_TRACEZ_ERROR(ME, "smb conf changed");

    amxc_var_init(&ret);
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);

    amxd_object_t* obj = amxd_dm_findf(get_dm(), "%s.NetworkServer.", GET_CHAR(get_config(), "active_storage"));
    when_null_trace(obj, exit, ERROR, "Failed to find %s.NetworkServer. object", GET_CHAR(get_config(), "active_storage"));

    smb_enable = amxd_object_get_value(bool, obj, "SMBEnable", NULL);
    if(smb_enable) {
        smb_create_firewall_rules();
    } else {
        smb_destroy_firewall_rules();
    }

    amxc_var_add_key(bool, &args, "SMBEnable", smb_enable);
    rv = amxm_execute_function("smb", "smb", "smb-start-stop", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Module failed to execute function smb-start-stop");
exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
}

/**
 * @brief Replace special characters in a UTF-8 string and return the resulting string.
 *
 * @param _str The input UTF-8 string.
 * @return char* The resulting string with special characters replaced.
 */
static void replace_special_char_utf8(char* str) {
    unsigned int len = 0;
    unsigned char* tmp = NULL;
    unsigned char* volname = NULL;
    unsigned int i, j, f = 0;

    when_null_trace(str, exit, ERROR, "str is NULL");
    len = strlen(str);

    tmp = (unsigned char*) malloc(len * sizeof(unsigned char));
    when_null_trace(tmp, exit, ERROR, "tmp is NULL");
    memset(tmp, 0, len);

    volname = (unsigned char*) malloc((len + 1) * sizeof(unsigned char));
    when_null_trace(volname, exit, ERROR, "volname is NULL");
    memset(volname, 0, len);
    memcpy(volname, (unsigned char*) str, len);

    for(i = 0; i < len; i++) {
        if(volname [i] == 0xc3) {
            for(j = 0; j < Max1; j++) {
                if((volname[1 + i] >= spechar [j] [1] ) && ( volname[1 + i] <= spechar [j] [2] )) {
                    volname[i + 1] = spechar [j] [0];
                    f++;
                    break;
                }
            }
        } else if((volname [i] >= 0xc2) && (volname [i] <= 0xdf)) {
            volname[i + 1] = 0x5f; // '_'
            f++;
        } else if((volname [i] >= 0xe0) && (volname [i] <= 0xef)) {
            volname[i + 1] = 0xc2;
            f++;
        } else if((volname [i] >= 0xf0) && (volname [i] <= 0xfe)) {
            volname[i + 1] = 0xe0;
            f++;
        } else {
            tmp [i - f] = volname[i];
        }
    }

    memset(str, 0, len);
    memcpy(str, tmp, (len - f));
exit:
    free(tmp);
    free(volname);
}

/**
 * @brief Convert an input string from one encoding type to another and return the resulting string.
 *
 * @param input The input string to convert.
 * @param from The original encoding type of the input string.
 * @param to The target encoding type for the output string.
 * @return char* The resulting string after conversion.
 */
static char* convert_encoding(char* input, const char* from, const char* to) {
    if(input == NULL) {
        return NULL;
    }
    if((from == NULL) || (to == NULL)) {
        return input;
    }
    return strdup(input);
}

/**
 * @brief Get the encoding type of the logical volume filesystem.
 *
 * @param volume The logical volume object.
 * @return const char* The encoding type of the filesystem.
 */
static char* get_encoding_iconv(amxd_object_t* volume) {
    char* fs = NULL;
    when_null_trace(volume, exit, ERROR, "volume is null");
    fs = amxd_object_get_value(cstring_t, volume, "FileSystem", NULL);
    when_null_trace(fs, exit, ERROR, "Problem get FileSystem");
    if((strncmp(fs, "FAT16", strlen("FAT16") + 1) == 0) || (strncmp(fs, "FAT32", strlen("FAT32") + 1) == 0)) {
        return strdup("ISO-8859-1");
    }
exit:
    free(fs);
    return strdup("UTF-8");
}

/**
 * @brief Get the NLS (Native Language Support) of the logical volume filesystem.
 *
 * @param volume The logical volume object.
 * @return const char* The NLS of the filesystem.
 */
static char* get_encoding_nls(amxd_object_t* volume) {
    char* fs = NULL;
    when_null_trace(volume, exit, ERROR, "volume is null");
    fs = amxd_object_get_value(cstring_t, volume, "FileSystem", NULL);
    when_null_trace(volume, exit, ERROR, "Problem get FileSystem");
    if((strncmp(fs, "FAT16", strlen("FAT16") + 1) == 0) || (strncmp(fs, "FAT32", strlen("FAT32") + 1) == 0)) {
        free(fs);
        fs = strdup("iso8859-1");
    }
exit:
    free(fs);
    return strdup("utf8");
}

/**
 * @brief Retrieves the folder name from the specified path.
 *
 * @param path The folder path.
 * @return char* The folder name.
 */
static char* get_folder_name_from_path(const char* path) {
    when_null_trace(path, exit, ERROR, "Folder Path is null");
    if(strlen(path)) {
        char* tmp = strdup(path);
        char* token = NULL;
        char* name = NULL;
        if(tmp[strlen(tmp) - 1] == '/') {
            tmp[strlen(tmp) - 1] = '\0';
        }
        token = strtok(tmp, "/");
        name = tmp;
        while(token != NULL) {
            name = token;
            token = strtok(NULL, "/");
        }
        return name;
    }
exit:
    return strdup("");
}

/**
 * @brief Retrieves the volume name.
 *
 * @param volume The volume object.
 * @return char* The volume name.
 */
static char* get_volume_name(amxd_object_t* volume) {
    char* share_name = NULL;

    // Handle the case where the volume is NULL
    if(volume == NULL) {
        share_name = strdup("unknown");
    } else {
        char* name = amxd_object_get_value(cstring_t, volume, "Name", NULL);
        if((name != NULL) && strlen(name)) {
            share_name = strdup(name);
        } else {
            char* smb_name = amxd_object_get_value(cstring_t, volume, "SambaShareName", NULL);
            if((smb_name != NULL) && strlen(smb_name)) {
                share_name = strdup(smb_name);
            } else {
                char* uuid = amxd_object_get_value(cstring_t, volume, "UUID", NULL);
                if((uuid != NULL) && strlen(uuid)) {
                    share_name = strdup(uuid);
                } else {
                    char* device = amxd_object_get_value(cstring_t, volume, "Device", NULL);
                    if((device != NULL) && strlen(device)) {
                        share_name = strdup(device + sizeof("/dev/"));
                    }
                    free(device);
                }
                free(uuid);
            }
            free(smb_name);
        }
        free(name);
    }

    if(share_name != NULL) {
        // Sanitize share_name: replace punctuation and control characters with '_'
        for(size_t i = 0; i < strlen(share_name); i++) {
            if(ispunct(share_name[i]) || iscntrl(share_name[i])) {
                share_name[i] = '_';
            }
        }
    }

    return share_name;
}

/**
 * @brief Add an element to a list.
 *
 * @param list The list to which the element will be added.
 * @param elem The element to add to the list.
 */
static void add_to_list(char* list, const char* elem) {

    when_null_trace(list, exit, ERROR, "list is NULL");
    when_null_trace(elem, exit, ERROR, "elem is NULL");

    if(strlen(list) == 0) {
        strlcpy(list, elem, MAX_VALID_USERS_SIZE);
    } else {
        bool found = false;
        char* token = strtok(list, ",");
        while(token != NULL) {
            if(strncmp(token, elem, strlen(elem) + 1) == 0) {
                found = true;
                break;
            }
            token = strtok(NULL, ",");
        }
        if(found == false) {
            char buf[1024] = {0};
            snprintf(buf, sizeof(buf), "%s,%s", list, elem);
            strlcpy(list, buf, MAX_VALID_USERS_SIZE);
        }
    }
exit:
    return;
}

/**
 * @brief Retrieves the username by the specified path.
 *
 * @param user_reference The user reference path.
 * @return const char* The username.
 */
static char* get_username_by_path(const char* user_reference) {
    when_null_trace(user_reference, exit, ERROR, "Failed user_reference is NULL");
    amxd_object_t* user = amxd_dm_findf(get_dm(), "%s.", user_reference);
    when_null_trace(user, exit, ERROR, "Failed to get %s", user_reference);
    bool enable = amxd_object_get_value(bool, user, "Enable", NULL);
    bool smb_access = amxd_object_get_value(bool, user, "AllowSMBAccess", NULL);
    if(enable && smb_access) {
        return amxd_object_get_value(cstring_t, user, "Username", NULL);
    }
exit:
    return strdup("");
}

/**
 * @brief Retrieves the valid users for a specified folder.
 *
 * @param folder The folder object.
 * @param valid_users The structure to store the valid users.
 */
static void get_valid_users(amxd_object_t* folder, valid_users_t* valid_users) {
    amxd_object_t* users = NULL;
    char* folder_path = NULL;
    bool readonly = false;

    when_null_trace(folder, exit, ERROR, "folder is NULL");
    when_null_trace(valid_users, exit, ERROR, "valid_users is NULL");
    folder_path = amxd_object_get_path(folder, AMXD_OBJECT_INDEXED);
    when_null_trace(folder_path, exit, ERROR, "Failed to get folder path");
    users = amxd_dm_findf(get_dm(), "%s.UserAccess.", folder_path);
    when_null_trace(users, exit, ERROR, "Problem get UserAccess");

    readonly = amxd_object_get_value(bool, folder, "ReadOnly", NULL);
    amxc_llist_for_each(it, (&users->instances)) {
        amxd_object_t* user = amxc_llist_it_get_data(it, amxd_object_t, it);
        bool enable = amxd_object_get_value(bool, user, "Enable", NULL);
        uint8_t permissions = amxd_object_get_value(uint8_t, user, "Permissions", NULL);
        if(enable && (permissions & READ_MASK)) {
            char* user_ref = amxd_object_get_value(cstring_t, user, "UserReference", NULL);
            if(user_ref != NULL) {
                char* ptr = NULL;
                if((ptr = strstr(user_ref, "Storage")) != NULL) {
                    char* username = get_username_by_path(ptr);
                    add_to_list(valid_users->valid_users, username);
                    if((readonly == false) && permissions & WRITE_MASK) {
                        add_to_list(valid_users->write_list, username);
                    }
                    free(username);
                }
                free(user_ref);
            }
        }
    }
exit:
    free(folder_path);
    return;
}

/**
 * @brief Find all shareed folders and send share config to smb controller
 *
 * @param share_conf The pointer to the global share config
 */
static void prepare_smb_share_config(amxc_var_t* share_conf) {
    bool auth_global_policy = false;
    bool readOnly_global_policy = false;
    bool smb_enable = false;
    char* workgroup = NULL;
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    amxd_object_t* smb_conf = amxd_dm_findf(get_dm(), "%s.NetworkServer.SMB.", active_storage);
    amxd_object_t* volumes = amxd_dm_findf(get_dm(), "%s.LogicalVolume.", active_storage);
    amxd_object_t* netSrv = amxd_dm_findf(get_dm(), "%s.NetworkServer.", active_storage);

    when_null_trace(smb_conf, exit, ERROR, "Failed to get %s.NetworkServer.SMB.", active_storage);
    when_null_trace(volumes, exit, ERROR, "Problem get %s.LogicalVolume.", active_storage);
    when_null_trace(netSrv, exit, ERROR, "Problem get %s.NetworkServer.", active_storage);

    smb_enable = amxd_object_get_value(bool, netSrv, "SMBEnable", NULL);
    auth_global_policy = amxd_object_get_value(bool, smb_conf, "RequireAuthentication", NULL);
    readOnly_global_policy = amxd_object_get_value(bool, smb_conf, "GlobalReadOnly", NULL);
    workgroup = amxd_object_get_value(cstring_t, smb_conf, "WorkGroup", NULL);

    amxc_var_set_type(share_conf, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, share_conf, "SMBEnable", smb_enable);
    amxc_var_add_key(bool, share_conf, "RequireAuthentication", auth_global_policy);
    amxc_var_add_key(bool, share_conf, "GlobalReadOnly", readOnly_global_policy);
    amxc_var_add_key(cstring_t, share_conf, "WorkGroup", workgroup);


    amxc_llist_for_each(it, (&volumes->instances)) {
        amxd_object_t* volume = amxc_llist_it_get_data(it, amxd_object_t, it);
        bool vol_smb_enable = amxd_object_get_value(bool, volume, "EnableSMB", NULL);
        bool enable = amxd_object_get_value(bool, volume, "Enable", NULL);
        char* status = amxd_object_get_value(cstring_t, volume, "Status", NULL);
        if((status != NULL) && vol_smb_enable && enable && (strncmp(status, "Online", strlen("Online") + 1) == 0)) {
            char* volume_path = amxd_object_get_path(volume, AMXD_OBJECT_INDEXED);
            if(volume_path == NULL) {
                continue;
            }
            amxd_object_t* folders = amxd_dm_findf(get_dm(), "%s.Folder.", volume_path);
            amxc_llist_for_each(it1, (&folders->instances)) {
                amxd_object_t* folder = amxc_llist_it_get_data(it1, amxd_object_t, it);
                char* path = amxd_object_get_value(cstring_t, folder, "Name", NULL);
                bool access = amxd_object_get_value(bool, folder, "SMBAccess", NULL);
                bool folder_enable = amxd_object_get_value(bool, folder, "Enable", NULL);
                char* encoded_path = NULL;

                if(access && folder_enable && (path != NULL) && strlen(path)) {
                    uint8_t user_access = amxd_object_get_value(uint8_t, folder, "UserAccountAccess", NULL);
                    bool readonly = amxd_object_get_value(bool, folder, "ReadOnly", NULL);
                    char* folder_share_name = NULL;
                    char* iconv_encoding = NULL;
                    char* nls_encoding = NULL;
                    char* real_path = NULL;
                    int count = 0;
                    size_t i = 0;
                    while(i < strlen(path)) {
                        if(path[i++] == '/') {
                            count++;
                        }
                    }
                    if(count >= 3) {
                        // The share name must be compatible UTF-8 and ISO. So we need to remove the special chars.
                        folder_share_name = get_folder_name_from_path(path);
                    } else {
                        folder_share_name = get_volume_name(volume);
                    }

                    replace_special_char_utf8(folder_share_name);
                    // Path is stored in UTF-8 in the configuration. Convert to the encoding used by the FS
                    iconv_encoding = get_encoding_iconv(volume);
                    encoded_path = convert_encoding(path, XSTR_ENCODING_UTF8, iconv_encoding);
                    nls_encoding = get_encoding_nls(volume);
                    real_path = realpath(encoded_path, NULL);
                    amxd_object_set_value(cstring_t, folder, "FolderShareName", folder_share_name);
                    amxc_var_t share;
                    amxc_var_init(&share);
                    amxc_var_set_type(&share, AMXC_VAR_ID_HTABLE);
                    amxc_var_add_key(cstring_t, &share, "Name", folder_share_name);
                    amxc_var_add_key(cstring_t, &share, "Path", real_path);
                    amxc_var_add_key(cstring_t, &share, "NLSEncoding", nls_encoding);
                    amxc_var_add_key(bool, &share, "ReadOnly", readonly);
                    amxc_var_add_key(uint8_t, &share, "UserAccess", user_access);

                    valid_users_t validUsers;
                    validUsers.valid_users[0] = '\0';
                    validUsers.write_list[0] = '\0';
                    get_valid_users(folder, &validUsers);
                    amxc_var_add_key(cstring_t, &share, "ValidUsers", validUsers.valid_users);
                    amxc_var_add_key(cstring_t, &share, "WriteList", validUsers.write_list);

                    smb_add_share(&share);
                    amxc_var_clean(&share);

                    free(folder_share_name);
                    free(iconv_encoding);
                    free(nls_encoding);
                    free(real_path);
                }
                free(path);
                free(encoded_path);
            }
            free(volume_path);
        }
        free(status);
    }
exit:
    free(workgroup);
    return;
}

/**
 * @brief Send add user to the SMB controller
 *
 * @param args The pointer to the user config
 */
void smb_add_user(amxc_var_t* args) {
    amxc_var_t ret;
    amxc_var_init(&ret);
    when_failed_trace(amxm_execute_function("smb", "smb", "add-user", args, &ret), exit, ERROR, "Failed run add-user for smb controller");

exit:
    amxc_var_clean(&ret);
}

/**
 * @brief Send update user to the SMB controller
 *
 * @param args The pointer to the user config
 */
void smb_update_user(amxc_var_t* args) {
    amxc_var_t ret;
    amxc_var_init(&ret);
    when_failed_trace(amxm_execute_function("smb", "smb", "update-user", args, &ret), exit, ERROR, "Failed run update-user for smb controller");

exit:
    amxc_var_clean(&ret);
}

/**
 * @brief Add share to the SMB controller
 *
 * @param args The pointer to the share config
 */
void smb_add_share(amxc_var_t* args) {
    amxc_var_t ret;
    amxc_var_init(&ret);
    when_failed_trace(amxm_execute_function("smb", "smb", "add-share", args, &ret), exit, ERROR, "Failed run add-share for smb controller");

exit:
    amxc_var_clean(&ret);
}

void smb_reset_conf(void) {
    int rv = 0;
    amxc_var_t args;
    amxc_var_t ret;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    rv = amxm_execute_function("smb", "smb", "smb-reset-conf", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Module failed to execute function smb-reset-conf");
exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
}

void smb_reload_conf(void) {
    int rv = 0;
    amxc_var_t args;
    amxc_var_t ret;
    amxc_var_init(&args);
    amxc_var_init(&ret);

    smb_reset_conf();
    prepare_smb_share_config(&args);

    rv = amxm_execute_function("smb", "smb", "smb-reload-conf", &args, &ret);
    when_failed_trace(rv, exit, ERROR, "Module failed to execute function smb-reload-conf");
exit:
    amxc_var_clean(&args);
    amxc_var_clean(&ret);
}
