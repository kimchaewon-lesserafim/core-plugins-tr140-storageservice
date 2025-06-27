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
 * Perform a disk check for errors.
 *
 * @param logicalVolume The logical volume object to check.
 */
void do_disk_check(amxd_object_t* logicalVolume) {
    FILE* fp = NULL;
    char results[1024] = {0};
    char* mountPoint = NULL;
    char* name = NULL;
    amxc_string_t cmd;
    amxc_string_init(&cmd, 0);

    when_null_trace(logicalVolume, exit, ERROR, "%s.LogicalVolume. object is NULL", GET_CHAR(get_config(), "active_storage"));

    mountPoint = amxd_object_get_value(cstring_t, logicalVolume, "MountPoint", NULL);
    name = amxd_object_get_value(cstring_t, logicalVolume, "Name", NULL);
    when_null_trace(mountPoint, exit, ERROR, "Problem get MountPoint ");
    when_null_trace(name, exit, ERROR, "Problem get Name ");

    SAH_TRACEZ_NOTICE(ME, "Run Disk Check process on %s", mountPoint);

    amxc_string_setf(&cmd, "%s %s", CHECK_DISK_BIN_NAME, mountPoint);
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, error, ERROR, "Failed to run Disk Check process on %s", mountPoint);
    while(fgets(results, sizeof(results), fp) != NULL) {
        int rv = atoi(results);
        when_false(rv == 0, error);
    }
    pclose(fp);
    SAH_TRACEZ_NOTICE(ME, "Disk of Logical Volume (%s) is error free ", mountPoint);
    amxd_object_set_value(cstring_t, logicalVolume, "Status", "Online");
    goto exit;
error:
    SAH_TRACEZ_ERROR(ME, "%s or some of its subdirectories are inaccessible due to data corruption on disk", mountPoint);
    SAH_TRACEZ_ERROR(ME, "Set status of Logical Volume (%s) to ERROR ", name);
    amxd_object_set_value(cstring_t, logicalVolume, "Status", "Error");
exit:
    free(mountPoint);
    free(name);
    amxc_string_clean(&cmd);
}

/**
 * Clean up ghost logical volumes.
 */
void clean_ghost_logicalvolume(void) {
    amxd_object_t* logicalvolume = NULL;
    while((logicalvolume = amxd_dm_findf(get_dm(), "%s.LogicalVolume.[PhysicalReference==\'\'].", GET_CHAR(get_config(), "active_storage"))) != NULL) {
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

    // reload smb config
    smb_reload_conf();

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

    amxc_string_setf(&search, "%s.LogicalVolume.%d.Folder.[Name=='%s'].", active_storage, index, name);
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
 * Check if Volume is Mounted.
 *
 * @param device The system device path.
 * @param mount_point The mount point.
 * @return 1 if mounted, zero otherwise failure.
 */
static int is_mounted(const char* device, const char* mount_point) {
    FILE* mounts;
    struct mntent* ent;

    // Open /proc/mounts to read the list of mounted filesystems
    mounts = setmntent("/proc/mounts", "r");
    if(!mounts) {
        SAH_TRACEZ_ERROR(ME, "Failed to do setmntent");
        return 0;
    }

    // Iterate through each mounted filesystem
    while((ent = getmntent(mounts)) != NULL) {
        // Check if the device matches
        if(strcmp(ent->mnt_fsname, device) == 0) {
            // Optionally, check if the mount point matches
            if((mount_point == NULL) || (strcmp(ent->mnt_dir, mount_point) == 0)) {
                endmntent(mounts);
                return 1; // Device is mounted
            }
        }
    }

    endmntent(mounts);
    return 0; // Device is not mounted
}

/**
 * Mount a volume.
 *
 * @param phyMedium The physical medium object.
 * @param logicalVolume The logical volume object.
 * @param name The name of the volume.
 * @return 0 on success, non-zero on failure.
 */
int mount_volume(UNUSED amxd_object_t* phyMedium, amxd_object_t* logicalVolume, const char* name) {
    int ret = 0;
    FILE* fp = NULL;
    char umask[20] = {0};
    char options[64] = {0};
    char* fileSystem = amxd_object_get_value(cstring_t, logicalVolume, "FileSystem", NULL);
    char* device = amxd_object_get_value(cstring_t, logicalVolume, "Device", NULL);
    char* status = amxd_object_get_value(cstring_t, logicalVolume, "Status", NULL);
    amxc_string_t cmd;
    amxc_string_t mountPoint;
    amxc_string_init(&cmd, 0);
    amxc_string_init(&mountPoint, 0);

    when_null_trace(phyMedium, error, ERROR, "phyMedium is NULL");
    when_null_trace(logicalVolume, error, ERROR, "logicalVolume is NULL");
    when_null_trace(name, error, ERROR, "name is NULL");
    when_null_trace(fileSystem, error, ERROR, "Problem get FileSystem ");
    when_null_trace(device, error, ERROR, "Problem get Device ");
    when_null_trace(status, error, ERROR, "Problem get Status ");

    strlcpy(umask, "umask=0000", sizeof(umask));

    amxc_string_setf(&mountPoint, "/mnt/%s", name);
    amxd_object_set_value(cstring_t, logicalVolume, "MountPoint", amxc_string_get(&mountPoint, 0));

    if(is_mounted(device, amxc_string_get(&mountPoint, 0))) {
        if(strncmp(status, "Offline", strlen("Offline") + 1) == 0) {
            amxd_object_set_value(cstring_t, logicalVolume, "Status", "Online");
        }
        SAH_TRACEZ_ERROR(ME, "Volume already mounted");
        goto mounted;
    }

    SAH_TRACEZ_NOTICE(ME, "Mount partition %s...", device);

    // Create mount point directory
    ret = mkdir(amxc_string_get(&mountPoint, 0),
                S_IRWXU | S_IRWXG | S_IROTH | S_IWOTH | S_IXOTH);
    if((ret != 0) && (errno != EEXIST)) {
        SAH_TRACEZ_ERROR(ME, "mkdir failed creating directory : %d", errno);
        goto error;
    }
    // Get UID from username
    struct passwd* pwd = getpwnam(STORAGE_MOUNT_DIR_USER);
    if(pwd == NULL) {
        SAH_TRACEZ_ERROR(ME, "Failed to do getpwnam : %d", errno);
        goto error;
    }
    uid_t uid = pwd->pw_uid;

    // Get GID from groupname
    struct group* grp = getgrnam(STORAGE_MOUNT_DIR_GROUP);
    if(grp == NULL) {
        SAH_TRACEZ_ERROR(ME, "Failed to do getgrnam : %d", errno);
        goto error;
    }
    gid_t gid = grp->gr_gid;
    if(strlen(umask)) {
        snprintf(options, sizeof(options), "%s,gid=%d,uid=%d", umask, gid, uid);
    } else {
        snprintf(options, sizeof(options), "gid=%d,uid=%d", gid, uid);
    }

    ret = chown(amxc_string_get(&mountPoint, 0), uid, gid);
    if(ret) {
        SAH_TRACEZ_ERROR(ME, "Failed to do chown : %d", errno);
        goto error;
    }

    if(strncmp(fileSystem, "NTFS", strlen("NTFS") + 1) == 0) {
        // Mount NTFS disk
#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 15, 0)
        ret = mount(device,
                    amxc_string_get(&mountPoint, 0),
                    NTFS_3G_PARTTYPE, MS_MGC_VAL | MS_NOSUID | MS_NOEXEC | MS_NODEV, options);
#else
        amxc_string_setf(&cmd, "ntfs-3g -o nosuid,noexec,nodev,big_writes %s %s", device, amxc_string_get(&mountPoint, 0));
        SAH_TRACEZ_NOTICE(ME, "Running %s", amxc_string_get(&cmd, 0));
        fp = popen(amxc_string_get(&cmd, 0), "r");
        if(fp == NULL) {
            SAH_TRACEZ_ERROR(ME, "Failed to do ntfs-3g mount >> try system mount");
            ret = mount(device,
                        amxc_string_get(&mountPoint, 0),
                        get_part_type(fileSystem), MS_MGC_VAL | MS_NOSUID | MS_NOEXEC | MS_NODEV, options);
        }
        pclose(fp);
#endif
    } else if((strncmp(fileSystem, "HFS", strlen("HFS") + 1) == 0) || (strncmp(fileSystem, "HFSPLUS", strlen("HFSPLUS") + 1) == 0)) {
        // Perform HFS disk check
        amxc_string_setf(&cmd, "%s %s %s", FSCK_HFSPLUS, FSCK_HFSPLUS_OPT, device);
        SAH_TRACEZ_NOTICE(ME, "Running %s", amxc_string_get(&cmd, 0));
        fp = popen(amxc_string_get(&cmd, 0), "r");
        when_null_trace(fp, error, ERROR, "Failed to do %s ", FSCK_HFSPLUS);
        pclose(fp);
        // Mount HFS disk
        if(strncmp(fileSystem, "HFSPLUS", strlen("HFSPLUS") + 1) == 0) {
            amxc_string_setf(&cmd, "mount -t hfsplus -o nosuid,noexec,nodev,force,rw,noatime,%s %s %s", options, device, amxc_string_get(&mountPoint, 0));
            SAH_TRACEZ_NOTICE(ME, "Running %s", amxc_string_get(&cmd, 0));
            fp = popen(amxc_string_get(&cmd, 0), "r");
            when_null_trace(fp, error, ERROR, "Failed to do %s ", FSCK_HFSPLUS);
            pclose(fp);
            chmod(amxc_string_get(&mountPoint, 0), S_IRWXU | S_IRWXG | S_IROTH | S_IWOTH | S_IXOTH);
        } else {
            ret = mount(device,
                        amxc_string_get(&mountPoint, 0),
                        get_part_type(fileSystem),
                        MS_MGC_VAL | MS_NOSUID | MS_NOEXEC | MS_NODEV, options);
        }
    } else if(strncmp(fileSystem, "EXFAT", strlen("EXFAT") + 1) == 0) {
        // Mount EXFAT disk
        SAH_TRACEZ_NOTICE(ME, "Mounting %s with type: %s, with options: %s", amxc_string_get(&mountPoint, 0), fileSystem, options);
        ret = mount(device,
                    amxc_string_get(&mountPoint, 0),
                    EXFAT_PARTTYPE, MS_MGC_VAL | MS_NOSUID | MS_NOEXEC | MS_NODEV, options);
    } else {
        if((strncmp(fileSystem, "EXT2", strlen("EXT2") + 1) == 0) ||
           (strncmp(fileSystem, "EXT3", strlen("EXT3") + 1) == 0) ||
           (strncmp(fileSystem, "EXT4", strlen("EXT4") + 1) == 0)) {
            options[0] = '\0'; // ext mount do not use umask option
            SAH_TRACEZ_NOTICE(ME, "Clearing options for EXT2/EXT3/EXT4 options: %s", options);
        }
        // Mount OTHER FS disk
        SAH_TRACEZ_NOTICE(ME, "Mounting %s with type: %s, with options: %s", amxc_string_get(&mountPoint, 0), fileSystem, options);
        ret = mount(device,
                    amxc_string_get(&mountPoint, 0),
                    get_part_type(fileSystem), MS_MGC_VAL | MS_NOSUID | MS_NOEXEC | MS_NODEV, options);
        if(ret == 0) {
            ret |= chown(amxc_string_get(&mountPoint, 0), uid, gid);
            ret |= chmod(amxc_string_get(&mountPoint, 0), S_IRWXU | S_IRWXG | S_IRWXO);
        }
    }
    when_false(ret == 0, error);

    SAH_TRACEZ_NOTICE(ME, "Partition %s has been mounted correctly", device);
    set_fs_usedspace(logicalVolume, amxc_string_get(&mountPoint, 0));

mounted:
    // Do disk check
    do_disk_check(logicalVolume);

    update_folders(logicalVolume);

#ifdef STORAGE_FEATURE_FOLDER_AUTO_ADD_DEVICE_ROOT
    add_root_folder(logicalVolume, amxc_string_get(&mountPoint, 0));
#endif
    goto exit;
error:
    SAH_TRACEZ_ERROR(ME, "Failed mounting %s", device);
    // Remove mount point directory
    ret |= rmdir(amxc_string_get(&mountPoint, 0));
exit:
    free(fileSystem);
    free(device);
    free(status);
    amxc_string_clean(&mountPoint);
    amxc_string_clean(&cmd);
    return ret;
}

/**
 * Unmount a volume.
 *
 * @param logicalVolume The logical volume object.
 * @return 0 on success, non-zero on failure.
 */
int umount_volume(amxd_object_t* logicalVolume) {
    int ret = 0;
    char* mountPoint = amxd_object_get_value(cstring_t, logicalVolume, "MountPoint", NULL);
    char* device = amxd_object_get_value(cstring_t, logicalVolume, "Device", NULL);
    char* fileSystem = amxd_object_get_value(cstring_t, logicalVolume, "FileSystem", NULL);
    when_null_trace(logicalVolume, exit, ERROR, "logicalVolume is NULL");
    when_null_trace(mountPoint, exit, ERROR, "Problem get MountPoint ");
    when_null_trace(device, exit, ERROR, "Problem get Device ");
    when_null_trace(fileSystem, exit, ERROR, "Problem get FileSystem ");
    if(strlen(mountPoint) == 0) {
        SAH_TRACEZ_NOTICE(ME, "Volume is not mounted");
        goto exit;
    }

    SAH_TRACEZ_NOTICE(ME, "Umount %s...", mountPoint);
    if(strncmp(fileSystem, "HFS", strlen("HFS") + 1) == 0) {
        FILE* fp = NULL;
        amxc_string_t cmd;
        amxc_string_init(&cmd, 0);
        // Sometimes umount2 may fail for HFS. Try to use mount
        amxc_string_setf(&cmd, "umount %s -fl --fake", mountPoint);
        SAH_TRACEZ_NOTICE(ME, "Running %s", amxc_string_get(&cmd, 0));
        fp = popen(amxc_string_get(&cmd, 0), "r");
        amxc_string_clean(&cmd);
        if(fp == NULL) {
            SAH_TRACEZ_ERROR(ME, "Failed to umount %s ", mountPoint);
            ret = -1;
        } else {
            pclose(fp);
            ret = 0;
        }
    } else {
        ret = umount2(mountPoint, MNT_DETACH);
    }
    if(ret < 0) {
        SAH_TRACEZ_ERROR(ME, "Failed umount partition %s", device);
        goto exit;
    }
    rmdir(mountPoint);
    amxd_object_set_value(cstring_t, logicalVolume, "MountPoint", "");
    amxd_object_set_value(cstring_t, logicalVolume, "Status", "Offline");

#ifdef STORAGE_FEATURE_FOLDER_AUTO_ADD_DEVICE_ROOT
    del_root_folder(logicalVolume);
#endif
exit:
    free(fileSystem);
    free(device);
    free(mountPoint);
    return ret;
}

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
    // First umount volume
    umount_volume(logicalvolume);

    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "%s.LogicalVolume.", active_storage);
    amxd_trans_del_inst(&trans, index, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    // reload smb config
    smb_reload_conf();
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
    amxd_trans_set_value(bool, &trans, "Enable", true);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    amxc_string_setf(&search, "%s.LogicalVolume.[UUID=='%s'].", active_storage, uuid);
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
    return amxd_dm_findf(get_dm(), "%s.LogicalVolume.[UUID==\'%s\'].", GET_CHAR(get_config(), "active_storage"), uuid);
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

    if(strncmp(label, "unknown", strlen("unknown") + 1) == 0) {
        strlcpy(label, fileSystem, sizeof(label));
    }
    get_uniq_name(label, fields[LSBLK_UUID_FIELD]);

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
