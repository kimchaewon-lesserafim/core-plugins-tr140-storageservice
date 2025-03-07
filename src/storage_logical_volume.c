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

#define ME "logicalvolume"

/**
 * Generate a unique name for the logical volume.
 *
 * @param uuid A unique key to identify the logical volume.
 * @param name The name to be made unique.
 */
void get_uniq_name(char* name, char* uuid) {
    unsigned int index = 1;
    bool exist = true;
    const char* active_storage = GET_CHAR(get_config(), "active_storage");
    amxc_string_t tmp;
    amxc_string_init(&tmp, 0);

    when_null_trace(name, exit, ERROR, "name is NULL");
    when_null_trace(uuid, exit, ERROR, "name is NULL");
    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    if(strlen(name) == 0) {
        amxc_string_setf(&tmp, "%s", STORAGEVOLUME_DEFAULT);
    } else {
        amxc_string_setf(&tmp, "%s", name);
    }
    amxd_object_t* volumes = amxd_dm_findf(get_dm(), "%s.LogicalVolume.", active_storage);
    if(volumes == NULL) {
        SAH_TRACEZ_ERROR(ME, "Failed to get %s.LogicalVolume. object", active_storage);
        goto exit;
    }
    while(exist) {
        exist = false;
        amxc_llist_for_each(it, (&volumes->instances)) {
            amxd_object_t* folder = amxc_llist_it_get_data(it, amxd_object_t, it);
            char* vol_name = amxd_object_get_value(cstring_t, folder, "Name", NULL);
            char* vol_uuid = amxd_object_get_value(cstring_t, folder, "UUID", NULL);
            if((vol_name != NULL) && (vol_uuid != NULL) &&
               (strncmp(vol_uuid, uuid, strlen(uuid) + 1) != 0) &&
               (strncmp(vol_name, amxc_string_get(&tmp, 0), strlen(amxc_string_get(&tmp, 0)) + 1) == 0)) {
                exist = true;
                amxc_string_setf(&tmp, "%s_%d", name, index++);
                free(vol_name);
                free(vol_uuid);
                break;
            }
            free(vol_name);
            free(vol_uuid);
        }
    }
exit:
    strlcpy(name, amxc_string_get(&tmp, 0), strlen(amxc_string_get(&tmp, 0)) + 1);
    amxc_string_clean(&tmp);
}

/**
 * Get the partition type based on the file system.
 *
 * @param fileSystem The file system type.
 * @return The partition type.
 */
const char* get_part_type(const char* fileSystem) {
    if(fileSystem == NULL) {
        return "";
    }
    if((strncmp(fileSystem, "FAT16", strlen("FAT16") + 1) == 0) || (strncmp(fileSystem, "FAT32", strlen("FAT32") + 1) == 0)) {
        return "vfat";
    } else if(strncmp(fileSystem, "EXT2", strlen("EXT2") + 1) == 0) {
        return "ext2";
    } else if(strncmp(fileSystem, "EXT3", strlen("EXT3") + 1) == 0) {
        return "ext3";
    } else if(strncmp(fileSystem, "EXT4", strlen("EXT4") + 1) == 0) {
        return "ext4";
    } else if(strncmp(fileSystem, "EXTFAT", strlen("EXTFAT") + 1) == 0) {
        return "extfat";
    } else if(strncmp(fileSystem, "NTFS", strlen("NTFS") + 1) == 0) {
        return "ntfs";
    } else if(strncmp(fileSystem, "HFS", strlen("HFS") + 1) == 0) {
        return "hfs";
    } else if(strncmp(fileSystem, "HFSPLUS", strlen("HFSPLUS") + 1) == 0) {
        return "hfsplus";
    } else {
        return "";
    }
}

/**
 * Calculate the size in MB from block size and number of blocks.
 *
 * @param block_size The size of each block.
 * @param nr_blocks The number of blocks.
 * @return The size in MB.
 */
static uint32_t get_size(unsigned long block_size, fsblkcnt_t nr_blocks) {
    unsigned long long size = 0;
    uint32_t result = 0;
    size = ((unsigned long long) nr_blocks * block_size) >> 20;
    if(size > UINT32_MAX) {
        return result;
    }
    result = size;
    return result;
}

/**
 * Set the used space of the file system.
 *
 * @param logicalVolume The logical volume object.
 * @param mountPoint The mount point of the file system.
 */
void set_fs_usedspace(amxd_object_t* logicalVolume, const char* mountPoint) {
    struct statvfs stat;
    fsblkcnt_t usedblocks;

    when_null_trace(logicalVolume, exit, ERROR, "logicalVolume is NULL");
    when_null_trace(mountPoint, exit, ERROR, "mountPoint is NULL");

    if(statvfs(mountPoint, &stat) == 0) {
        usedblocks = stat.f_blocks - stat.f_bfree;
        uint32_t usedspace = get_size(stat.f_bsize, usedblocks);
        amxd_object_set_value(uint32_t, logicalVolume, "UsedSpace", usedspace);
    } else {
        SAH_TRACEZ_ERROR(ME, "Failed getting filesystem used space");
    }
exit:
    return;
}

/**
 * Clean up ghost logical volumes.
 */
void clean_ghost_logicalvolume(void) {
    amxd_object_t* logicalvolume = NULL;
    while((logicalvolume = amxd_dm_findf(get_dm(), "%s.LogicalVolume.[PhysicalReference==\'\']", GET_CHAR(get_config(), "active_storage"))) != NULL) {
        logicalvolume_delete_object(logicalvolume);
    }
}

/**
 * Delete a folder object.
 *
 * @param logicalvolume The logical volume object.
 * @param folder The folder object to delete.
 * @return 0 on success, non-zero on failure.
 */
int folder_delete_object(amxd_object_t* logicalvolume, amxd_object_t* folder) {
    int rv = 0;
    int index = amxd_object_get_index(folder);
    const char* active_storage = GET_CHAR(get_config(), "active_storage");
    amxd_trans_t trans;
    amxd_trans_init(&trans);

    SAH_TRACEZ_NOTICE(ME, "Removing %s.LogicalVolume.%d.Folder.%d.", active_storage, amxd_object_get_index(logicalvolume), index);

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    amxd_trans_select_pathf(&trans, "%s.LogicalVolume.%d.Folder.", active_storage, amxd_object_get_index(logicalvolume));
    amxd_trans_del_inst(&trans, index, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);


exit:
    amxd_trans_clean(&trans);
    return rv;
}

/**
 * Create a folder object.
 *
 * @param logicalvolume The logical volume object.
 * @param name The name of the folder.
 * @return The newly created folder object, or NULL on failure.
 */
amxd_object_t* folder_create_object(amxd_object_t* logicalvolume, const char* name) {
    int rv = 0;
    amxd_trans_t trans;
    amxc_string_t search;
    amxd_object_t* obj = NULL;
    uint32_t index = amxd_object_get_index(logicalvolume);
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    amxc_string_init(&search, 0);
    amxd_trans_init(&trans);

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    SAH_TRACEZ_NOTICE(ME, "Create %s.LogicalVolume.%d.Folder. %s...", active_storage, index, name);
    amxd_trans_select_pathf(&trans, "%s.LogicalVolume.%d.Folder.", active_storage, index);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_set_value(cstring_t, &trans, "Name", name);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    amxc_string_setf(&search, "%s.LogicalVolume.%d.Folder.[Name=='%s']", active_storage, index, name);
    obj = amxd_dm_findf(get_dm(), "%s", amxc_string_get(&search, 0));
    when_null_trace(obj, exit, ERROR, "Problem amxd_dm_findf ");

exit:
    amxd_trans_clean(&trans);
    amxc_string_clean(&search);
    return obj;
}

#ifdef STORAGE_FEATURE_FOLDER_AUTO_ADD_DEVICE_ROOT
/**
 * Add a root folder to the logical volume.
 *
 * @param logicalVolume The logical volume object.
 * @param name The name of the root folder.
 */
void add_root_folder(amxd_object_t* logicalVolume, const char* name) {
    amxd_object_t* folders = amxd_dm_findf(get_dm(), "%s.LogicalVolume.%d.Folder.", GET_CHAR(get_config(), "active_storage"), amxd_object_get_index(logicalVolume));
    bool found = false;
    amxc_llist_for_each(it, (&folders->instances)) {
        amxd_object_t* folder = amxc_llist_it_get_data(it, amxd_object_t, it);
        amxd_object_set_value(cstring_t, folder, "Name", name);
        found = true;
    }
    if(found == false) {
        amxd_object_t* root_folder = folder_create_object(logicalVolume, name);
        if(root_folder) {
            char* mountPoint = amxd_object_get_value(cstring_t, logicalVolume, "MountPoint", NULL);
            if(mountPoint != NULL) {
                amxd_object_set_value(cstring_t, root_folder, "Name", mountPoint);
                amxd_object_set_value(uint8_t, root_folder, "UserAccountAccess", 0);
                amxd_object_set_value(bool, root_folder, "Enable", true);
                free(mountPoint);
            }
        }
    }
}

/**
 * Delete the root folder from the logical volume.
 *
 * @param logicalVolume The logical volume object.
 */
void del_root_folder(amxd_object_t* logicalVolume) {
    amxd_object_t* folders = amxd_dm_findf(get_dm(), "%s.LogicalVolume.%d.Folder.", GET_CHAR(get_config(), "active_storage"), amxd_object_get_index(logicalVolume));
    amxc_llist_for_each(it, (&folders->instances)) {
        amxd_object_t* folder = amxc_llist_it_get_data(it, amxd_object_t, it);
        folder_delete_object(logicalVolume, folder);
    }
}
#endif

/**
 * Delete a logical volume object.
 *
 * @param logicalvolume The logical volume object to delete.
 * @return 0 on success, non-zero on failure.
 */
int logicalvolume_delete_object(amxd_object_t* logicalvolume) {
    int rv = 0;
    int index = 0;
    amxd_trans_t trans;
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    when_null_trace(logicalvolume, exit, ERROR, "logicalvolume is NULL");
    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    index = amxd_object_get_index(logicalvolume);
    SAH_TRACEZ_NOTICE(ME, "Removing %s.LogicalVolume.%d...", active_storage, index);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "%s.LogicalVolume.", active_storage);
    amxd_trans_del_inst(&trans, index, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

exit:
    amxd_trans_clean(&trans);
    return rv;
}

/**
 * Create a logical volume object.
 *
 * @param uuid The UUID of the logical volume.
 * @return The newly created logical volume object, or NULL on failure.
 */
amxd_object_t* logicalvolume_create_object(const char* uuid) {
    int rv = 0;
    amxd_trans_t trans;
    amxc_string_t search;
    amxd_object_t* obj = NULL;
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    amxc_string_init(&search, 0);
    amxd_trans_init(&trans);

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    SAH_TRACEZ_NOTICE(ME, "Create %s.LogicalVolume. %s...", active_storage, uuid);
    amxd_trans_select_pathf(&trans, "%s.LogicalVolume.", active_storage);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_set_value(cstring_t, &trans, "UUID", uuid);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    amxc_string_setf(&search, "%s.LogicalVolume.[UUID=='%s']", active_storage, uuid);
    obj = amxd_dm_findf(get_dm(), "%s", amxc_string_get(&search, 0));
    when_null_trace(obj, exit, ERROR, "Problem amxd_dm_findf ");

exit:
    amxd_trans_clean(&trans);
    amxc_string_clean(&search);
    return obj;
}

/**
 * @brief Find a logical volume object by UUID.
 *
 * @param uuid The UUID of the logical volume.
 * @return The logical volume object, or NULL if not found.
 */
amxd_object_t* find_logicalvolume(const char* uuid) {
    SAH_TRACEZ_INFO(ME, "Search logicalVolume uuid: %s in Data Model", uuid);
    return amxd_dm_findf(get_dm(), "%s.LogicalVolume.[UUID==\'%s\']", GET_CHAR(get_config(), "active_storage"), uuid);
}

/**
 * @brief Update the volume Folders of with the logicalVolume information
 *
 * @param logicalVolume The object pointer to update its folders.
 */
void update_folders(amxd_object_t* logicalVolume) {
    amxd_object_t* folders = NULL;
    char* mountPoint = NULL;
    amxc_string_t path;
    amxc_string_init(&path, 0);

    when_null_trace(logicalVolume, exit, ERROR, "logicalVolume is NULL");

    mountPoint = amxd_object_get_value(cstring_t, logicalVolume, "MountPoint", NULL);
    when_null_trace(mountPoint, exit, ERROR, "Problem get MountPoint");

    folders = amxd_dm_findf(get_dm(), "%s.LogicalVolume.%d.Folder.", GET_CHAR(get_config(), "active_storage"), amxd_object_get_index(logicalVolume));
    when_null_trace(folders, exit, ERROR, "folders is NULL");

    amxc_llist_for_each(it, (&folders->instances)) {
        amxd_object_t* folder = amxc_llist_it_get_data(it, amxd_object_t, it);
        char* name = amxd_object_get_value(cstring_t, folder, "Name", NULL);
        bool enable = amxd_object_get_value(bool, folder, "Enable", NULL);
        if((name == NULL) || (enable && (strlen(name) == 0))) {
            folder_delete_object(logicalVolume, folder);
            free(name);
            continue;
        }
        /* Check if mountPoint is in the folder name.
         * In some cases the mountPoint changes when unplugging the device.
         * Example: /mnt/sda1 --> /mnt/sdb1
         */
        if(strstr(name, mountPoint) == NULL) {
            char* ptr = name;
            int slash_count = 3;
            while(slash_count && (ptr = strstr(ptr, "/")) != NULL) {
                ptr++;
                slash_count--;
            }
            if(slash_count) {
                amxc_string_setf(&path, "%s", mountPoint);
            } else if(ptr) {
                amxc_string_setf(&path, "%s/%s", mountPoint, ptr);
            }
            amxd_object_set_value(cstring_t, folder, "Name", amxc_string_get(&path, 0));
        }
        free(name);
    }
exit:
    free(mountPoint);
    amxc_string_clean(&path);
}

/**
 * @brief Update a logical volume in StorageService.*.LogicalVolume.
 *
 * @param phyMedium The physical medium to be referenced by this logical volume.
 * @param logicalVolume The object pointer to update.
 * @param fields An array containing the logical volume parameters.
 */
void update_logicalvolume(amxd_object_t* phyMedium, amxd_object_t* logicalVolume, char** fields) {
    int rv = -1;
    long long bytes = 0;
    char fsType[10] = {0};
    char label[256] = {0};
    char uuid[64] = {0};
    char partType[10] = {0};
    uint32_t capacity = 0;
    char fileSystem[20] = {0};
    char* tmpLabel = NULL;
    char* phyMedium_path = NULL;
    char* logicalVolume_path = NULL;
    amxd_trans_t trans;
    amxc_string_t value;

    amxd_trans_init(&trans);
    amxc_string_init(&value, 0);

    when_null_trace(phyMedium, exit, ERROR, "phyMediumphyMedium is NULL");
    when_null_trace(logicalVolume, exit, ERROR, "logicalVolume is NULL");
    when_null_trace(fields, exit, ERROR, "fields is NULL");

    phyMedium_path = amxd_object_get_path(phyMedium, AMXD_OBJECT_INDEXED);
    logicalVolume_path = amxd_object_get_path(logicalVolume, AMXD_OBJECT_INDEXED);
    when_null_trace(phyMedium_path, exit, ERROR, "Failed to get phyMediumphyMedium path");
    when_null_trace(logicalVolume_path, exit, ERROR, "Failed to get logicalVolume path");

    // Get Part Info
    strlcpy(fsType, "unknown", sizeof(fsType));
    strlcpy(partType, "unknown", sizeof(partType));
    strlcpy(uuid, "unknown", sizeof(uuid));
    strlcpy(label, "unknown", sizeof(label));

    if(fields[LSBLK_SIZE_FIELD]) {
        bytes = strtoull(fields[LSBLK_SIZE_FIELD], NULL, 10);
        capacity = (bytes / 1024) / 1024;
    }
    if(fields[LSBLK_FSTYPE_FIELD]) {
        strlcpy(fsType, fields[LSBLK_FSTYPE_FIELD], sizeof(fsType));
    }
    if(fields[LSBLK_PARTTYPE_FIELD]) {
        strlcpy(partType, fields[LSBLK_PARTTYPE_FIELD], sizeof(partType));
    }
    if(fields[LSBLK_UUID_FIELD]) {
        strlcpy(uuid, fields[LSBLK_UUID_FIELD], sizeof(uuid));
    }
    if(fields[LSBLK_LABEL_FIELD]) {
        strlcpy(label, fields[LSBLK_LABEL_FIELD], sizeof(label));
    }
    for(size_t i = 0; i < strlen(label); i++) {
        if((label[i] == '\\') || (label[i] == '/')) {
            label[i] = '_';
        }
    }
    tmpLabel = label;
    strlcpy(label, trim_str(tmpLabel), sizeof(label));
    get_uniq_name(label, fields[LSBLK_UUID_FIELD]);

    if(strncmp(fsType, "unknown", strlen("unknown") + 1) == 0) {
        SAH_TRACEZ_ERROR(ME, "BLKID error : partition type not found");
        strlcpy(fileSystem, "FAT32", sizeof(fileSystem));
    } else if(strncmp(fsType, "vfat", strlen("vfat") + 1) == 0) {
        if(strncmp(partType, "0x6", strlen("0x6") + 1) == 0) {
            strlcpy(fileSystem, "FAT16", sizeof(fileSystem));
        } else {
            strlcpy(fileSystem, "FAT32", sizeof(fileSystem));
        }
    } else if(strncmp(fsType, "ntfs", strlen("ntfs") + 1) == 0) {
        strlcpy(fileSystem, "NTFS", sizeof(fileSystem));
    } else if(strncmp(fsType, "ext2", strlen("ext2") + 1) == 0) {
        strlcpy(fileSystem, "EXT2", sizeof(fileSystem));
    } else if(strncmp(fsType, "ext3", strlen("ext3") + 1) == 0) {
        strlcpy(fileSystem, "EXT3", sizeof(fileSystem));
    } else if(strncmp(fsType, "hfs", strlen("hfs") + 1) == 0) {
        strlcpy(fileSystem, "HFS", sizeof(fileSystem));
    } else if(strncmp(fsType, "hfsplus", strlen("hfsplus") + 1) == 0) {
        strlcpy(fileSystem, "HFSPLUS", sizeof(fileSystem));
    } else if(strncmp(fsType, "ext4", strlen("ext4") + 1) == 0) {
        strlcpy(fileSystem, "EXT4", sizeof(fileSystem));
    } else if(strncmp(fsType, "exfat", strlen("exfat") + 1) == 0) {
        strlcpy(fileSystem, "EXFAT", sizeof(fileSystem));
    } else {
        SAH_TRACEZ_ERROR(ME, "Filesystem not supported : %s", fsType);
    }

    amxd_trans_select_pathf(&trans, "%s.", logicalVolume_path);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxc_string_setf(&value, "/dev/%s", fields[LSBLK_NAME_FIELD]);
    amxd_trans_set_value(cstring_t, &trans, "Device", amxc_string_get(&value, 0));
    //amxd_trans_set_value(bool, &trans, "Enable", false);
    amxd_trans_set_value(uint32_t, &trans, "Capacity", capacity);
    amxd_trans_set_value(cstring_t, &trans, "FileSystem", fileSystem);
    amxd_trans_set_value(cstring_t, &trans, "Name", label);
    amxd_trans_set_value(cstring_t, &trans, "SambaShareName", label);
    amxc_string_setf(&value, "Device.Services.%s.", phyMedium_path);
    amxd_trans_set_value(cstring_t, &trans, "PhysicalReference", amxc_string_get(&value, 0));
    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);
exit:
    free(phyMedium_path);
    free(logicalVolume_path);
    amxd_trans_clean(&trans);
    amxc_string_clean(&value);
}
