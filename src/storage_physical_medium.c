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

#define ME "physicalmedium"

static amxp_timer_t* lsblk_timer = NULL;
static int nbRetry = 0;
static const char* LSBLK_FEILDS[] = {
    "LABEL", "VENDOR"
};

typedef struct lsblk_info_s {
    amxd_object_t* phyMedium;
    amxc_var_t* dev;
} lsblk_info_t;

/**
 * Check if the given fields represent a partition.
 *
 * @param fields The fields to check.
 * @return True if the fields represent a partition, false otherwise.
 */
static bool is_partition(char** fields) {
    if(fields == NULL) {
        return false;
    }
    if(fields[LSBLK_TYPE_FIELD] && fields[LSBLK_FSTYPE_FIELD] &&
       (strncmp(fields[LSBLK_TYPE_FIELD], "part", strlen("part") + 1) == 0)) {
        return true;
    } else {
        return false;
    }
}

/**
 * Get the size of the device.
 *
 * @param fields The fields containing the device size information.
 * @return The size of the device.
 */
static unsigned long long get_dev_size(char** fields) {
    unsigned long long dev_size = 0;
    char* endptr = NULL;
    dev_size = strtoull(fields[LSBLK_SIZE_FIELD], &endptr, 10);
    if(endptr != NULL) {
        return dev_size;
    }
    return 0;
}

/**
 * Get the USB port number for the given physical medium.
 *
 * @param phyMedium The physical medium object.
 * @return The USB port number.
 */
uint32_t get_port(amxd_object_t* phyMedium) {
    char* usb_version = NULL;
    char* device_ref = NULL;
    uint32_t port = 0;

    when_null_trace(phyMedium, exit, ERROR, "Problem get USBVersion");
    usb_version = amxd_object_get_value(cstring_t, phyMedium, "USBVersion", NULL);
    device_ref = amxd_object_get_value(cstring_t, phyMedium, "DeviceReference", NULL);

    when_null_trace(usb_version, exit, ERROR, "Problem get USBVersion");
    when_null_trace(device_ref, exit, ERROR, "Problem get DeviceReference");

    if((strncmp(usb_version, "1.00", strlen("1.00") + 1) == 0) ||
       (strncmp(usb_version, "1.10", strlen("1.10") + 1) == 0) ||
       (strncmp(usb_version, "2.00", strlen("2.00") + 1) == 0) ||
       (strncmp(usb_version, "3.00", strlen("3.00") + 1) == 0) ||
       (strncmp(usb_version, "3.10", strlen("3.10") + 1) == 0) ||
       (strncmp(usb_version, "2.10", strlen("2.10") + 1) == 0)) {
        amxd_object_t* obj = NULL;
        obj = amxd_dm_findf(get_dm(), "%s", device_ref);
        when_null_trace(obj, exit, ERROR, "Problem amxd_dm_findf ");
        port = amxd_object_get_value(uint32_t, obj, "Port", NULL);
    }
exit:
    free(usb_version);
    free(device_ref);
    return port;
}

/**
 * Find the physical medium object with the given ID.
 *
 * @param id The ID of the physical medium.
 * @return The physical medium object, or NULL if not found.
 */
amxd_object_t* find_physicalmedium(amxc_string_t* id) {
    amxc_string_t search;
    amxd_object_t* obj = NULL;
    when_null_trace(id, exit, ERROR, "Failed: id is NULL");
    amxc_string_init(&search, 0);
    amxc_string_setf(&search, "%s.PhysicalMedium.[InternalID==\'%s\'].", GET_CHAR(get_config(), "active_storage"), amxc_string_get(id, 0));
    obj = amxd_dm_findf(get_dm(), "%s", amxc_string_get(&search, 0));
    when_null_trace(obj, exit, ERROR, "Failed to find %s", amxc_string_get(&search, 0));
exit:
    return obj;
}

/**
 * Delete the given physical medium object.
 *
 * @param physicalmedium The physical medium object to delete.
 * @return 0 on success, non-zero on failure.
 */
int physicalmedium_delete_object(amxd_object_t* physicalmedium) {
    int rv = 0;
    int index;
    char* physicalmedium_path = NULL;
    amxd_object_t* logicalvolumes = NULL;
    amxd_trans_t trans;
    amxc_string_t search;
    amxc_string_init(&search, 0);

    when_null_trace(physicalmedium, exit, ERROR, "physicalmedium is NULL");
    physicalmedium_path = amxd_object_get_path(physicalmedium, AMXD_OBJECT_INDEXED);
    when_null_trace(physicalmedium_path, exit, ERROR, "Failed to get phyMedium path");

    amxc_string_setf(&search, "%s.", physicalmedium_path);
    SAH_TRACEZ_NOTICE(ME, "Try to delete %s ...", amxc_string_get(&search, 0));

    // Remove associated logical volumes
    logicalvolumes = amxd_dm_findf(get_dm(), "%s.LogicalVolume.", GET_CHAR(get_config(), "active_storage"));
    amxc_llist_for_each(it, (&logicalvolumes->instances)) {
        amxd_object_t* logicalvolume = amxc_llist_it_get_data(it, amxd_object_t, it);

        char* phy_ref = amxd_object_get_value(cstring_t, logicalvolume, "PhysicalReference", NULL);
        if((phy_ref != NULL) && (strstr(phy_ref, amxc_string_get(&search, 0)) != NULL)) {
            SAH_TRACEZ_NOTICE(ME, "Found linked %s.LogicalVolume.%d. --> umount it", GET_CHAR(get_config(), "active_storage"), amxd_object_get_index(logicalvolume));
            umount_volume(logicalvolume);
            // reload smb config
            smb_reload_conf();
        }
        free(phy_ref);

    }
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, "%s.PhysicalMedium.", GET_CHAR(get_config(), "active_storage"));
    index = amxd_object_get_index(physicalmedium);
    amxd_trans_del_inst(&trans, index, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

exit:
    free(physicalmedium_path);
    amxd_trans_clean(&trans);
    amxc_string_clean(&search);
    return rv;
}

/**
 * Create a new physical medium object with the given ID.
 *
 * @param id The ID of the physical medium.
 * @return The newly created physical medium object, or NULL on failure.
 */
amxd_object_t* physicalmedium_create_object(amxc_string_t* id) {
    int rv = 0;
    amxd_trans_t trans;
    amxc_string_t search;
    amxd_object_t* obj = NULL;
    const char* active_storage = GET_CHAR(get_config(), "active_storage");

    amxc_string_init(&search, 0);
    amxd_trans_init(&trans);

    when_null_trace(active_storage, exit, ERROR, "Failed to get active_storage config");

    SAH_TRACEZ_NOTICE(ME, "Create %s.PhysicalMedium. %s...", active_storage, amxc_string_get(id, 0));
    amxd_trans_select_pathf(&trans, "%s.PhysicalMedium.", active_storage);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_set_value(cstring_t, &trans, "InternalID", amxc_string_get(id, 0));

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    amxc_string_setf(&search, "%s.PhysicalMedium.[InternalID=='%s'].", active_storage, amxc_string_get(id, 0));
    obj = amxd_dm_findf(get_dm(), "%s", amxc_string_get(&search, 0));
    when_null_trace(obj, exit, ERROR, "Problem amxd_dm_findf ");

exit:
    amxd_trans_clean(&trans);
    amxc_string_clean(&search);
    return obj;
}

/**
 * Fill the physical medium object with the given device information.
 *
 * @param phyMedium The physical medium object.
 * @param dev The device information.
 */
void fill_physicalmedium(amxd_object_t* phyMedium, amxc_var_t* dev) {
    int rv = -1;
    uint32_t vendorID = 0;
    uint32_t productID = 0;
    char* serialNumber = NULL;
    char* manufacturer = NULL;
    char* device = NULL;
    char* productClass = NULL;
    char* USBVersion = NULL;
    char* devXPath = NULL;
    char* physicalmedium_path = NULL;
    amxc_string_t value;
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxc_string_init(&value, 0);

    when_null_trace(phyMedium, exit, ERROR, "phyMedium is NULL");
    when_null_trace(dev, exit, ERROR, "dev is null");
    physicalmedium_path = amxd_object_get_path(phyMedium, AMXD_OBJECT_INDEXED);
    when_null_trace(physicalmedium_path, exit, ERROR, "Failed to get phyMedium path");

    amxd_trans_select_pathf(&trans, "%s.", physicalmedium_path);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    vendorID = amxc_var_dyncast(uint32_t, GET_ARG(dev, "vendorID"));
    productID = amxc_var_dyncast(uint32_t, GET_ARG(dev, "productID"));
    serialNumber = amxc_var_dyncast(cstring_t, GET_ARG(dev, "serialNumber"));
    manufacturer = amxc_var_dyncast(cstring_t, GET_ARG(dev, "manufacturer"));
    device = amxc_var_dyncast(cstring_t, GET_ARG(dev, "device"));
    productClass = amxc_var_dyncast(cstring_t, GET_ARG(dev, "productClass"));
    USBVersion = amxc_var_dyncast(cstring_t, GET_ARG(dev, "USBVersion"));
    devXPath = amxc_var_dyncast(cstring_t, GET_ARG(dev, "devXPath"));
    SAH_TRACEZ_INFO(ME, "vendorID: %d", vendorID);
    SAH_TRACEZ_INFO(ME, "productID: %d", productID);
    SAH_TRACEZ_INFO(ME, "serialNumber: %s", serialNumber);
    SAH_TRACEZ_INFO(ME, "manufacturer: %s", manufacturer);
    SAH_TRACEZ_INFO(ME, "device: %s", device);
    SAH_TRACEZ_INFO(ME, "productClass: %s", productClass);
    SAH_TRACEZ_INFO(ME, "USBVersion: %s", USBVersion);

    amxd_trans_set_value(cstring_t, &trans, "Status", "Online");
    amxd_trans_set_value(cstring_t, &trans, "DeviceReference", devXPath);
    amxd_trans_set_value(cstring_t, &trans, "Device", device);

    amxc_string_setf(&value, "%04x", productID);
    amxd_trans_set_value(cstring_t, &trans, "Model", amxc_string_get(&value, 0));

    amxd_trans_set_value(cstring_t, &trans, "SerialNumber", serialNumber);
    amxd_trans_set_value(cstring_t, &trans, "Manufacturer", manufacturer);
    amxd_trans_set_value(cstring_t, &trans, "ProductClass", productClass);

    if((strncmp(USBVersion, "1.00", strlen("1.00") + 1) == 0) ||
       (strncmp(USBVersion, "1.10", strlen("1.10") + 1) == 0)) {
        amxd_trans_set_value(cstring_t, &trans, "ConnectionType", "USB 1.1");
    } else if(strncmp(USBVersion, "2.00", strlen("2.00") + 1) == 0) {
        amxd_trans_set_value(cstring_t, &trans, "ConnectionType", "USB 2.0");
    } else if((strncmp(USBVersion, "2.10", strlen("2.10") + 1) == 0) ||
              (strncmp(USBVersion, "3.00", strlen("3.00") + 1) == 0)) {
        amxd_trans_set_value(cstring_t, &trans, "ConnectionType", "USB 3.0");
    } else if(strncmp(USBVersion, "3.10", strlen("3.10") + 1) == 0) {
        amxd_trans_set_value(cstring_t, &trans, "ConnectionType", "USB 3.1");
    } else {
        SAH_TRACEZ_ERROR(ME, "PhysicalMedium ConnectionType unknown: set to USB 1.1");
        amxd_trans_set_value(cstring_t, &trans, "ConnectionType", "USB 1.1");
    }

    amxd_trans_set_value(bool, &trans, "Removable", true);
    amxd_trans_set_value(bool, &trans, "HotSwappable", true);
    amxd_trans_set_value(uint32_t, &trans, "Uptime", (unsigned long) time(NULL));

    rv = amxd_trans_apply(&trans, get_dm());
    when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);

    nbRetry = LSBLK_MAX_RETRY;
    do_lsblk_analysis(phyMedium, dev);
exit:
    free(serialNumber);
    free(manufacturer);
    free(device);
    free(productClass);
    free(USBVersion);
    free(devXPath);
    free(physicalmedium_path);
    amxd_trans_clean(&trans);
    amxc_string_clean(&value);
}

/**
 * Get the specific field name by index.
 *
 * @param fielddIndex The device field index.
 *
 * @return The feild name.
 */
static const char* get_field_name_by_index(int fieldIndex) {
    switch(fieldIndex) {
    case LSBLK_NAME_FIELD:      return "NAME";
    case LSBLK_UUID_FIELD:      return "UUID";
    case LSBLK_FSTYPE_FIELD:    return "FSTYPE";
    case LSBLK_SIZE_FIELD:      return "SIZE";
    case LSBLK_TYPE_FIELD:      return "TYPE";
    case LSBLK_PARTTYPE_FIELD:  return "PARTTYPE";
    case LSBLK_LABEL_FIELD:     return "LABEL";
    case LSBLK_PARTLABEL_FIELD: return "PARTLABEL";
    default: return "";
    }
}

/**
 * @brief  check if the USB disk is ready.
 *
 * @param devName Name of the device.
 * @return 1 on success, 0 on failure.
 */
static int is_disk_available(const char* device) {
    int found = 0;
    int fd = 0;
    when_null_trace(device, exit, ERROR, "device is NULL");
    fd = open(device, O_RDONLY);
    if(fd < 0) {
        SAH_TRACEZ_ERROR(ME, "cannot open %s - errno=%d (%s)", device, errno, strerror(errno));
    } else {
        close(fd);
        found = 1;
    }
exit:
    return found;
}

/**
 * Get the device's name fomr the system path (e,g. /dev/sda1 will return sda1).
 *
 * @param device The device path.
 * @param fielddIndex The device field index.
 * @param fields The device name to return.
 * @return 0 on success, 1 on failure.
 */
void get_device_name(const char* device, char* device_name) {
    size_t size = 0;
    when_null_trace(device, exit, ERROR, "Failed device is NULL");
    size = strlen(device);
    // Find the last '/' in the device path
    const char* last_slash = strrchr(device, '/');
    if(last_slash) {
        // Copy the part after the last '/' into device_name
        strlcpy(device_name, last_slash + 1, size - 1);
        device_name[size - 1] = '\0'; // Ensure null-termination
    } else {
        // If no '/' is found, assume the input is already the device name
        strlcpy(device_name, device, size - 1);
        device_name[size - 1] = '\0'; // Ensure null-termination
    }
exit:
    if(size == 0) {
        strlcpy(device_name, DEFAULT_DEV_NAME, strlen(DEFAULT_DEV_NAME));
    }
}

/**
 * Get the device's specific field information.
 *
 * @param device The device name.
 * @param fielddIndex The device field index.
 * @param fields The array to store the field information.
 * @return 0 on success, 1 on failure.
 */
static int get_device_field(const char* device, int fieldIndex, char** fields) {
    int ret = 1;
    FILE* fp = NULL;
    char results[1024] = {0};
    amxc_string_t cmd;
    amxc_string_init(&cmd, 0);
    amxc_string_setf(&cmd, "/dev/%s", device);

    when_false(is_disk_available(amxc_string_get(&cmd, 0)), exit);
    // Get the device field
    amxc_string_setf(&cmd, LSBLK_DEV_FIELD, device, get_field_name_by_index(fieldIndex));
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to do lsblk");
    if(fgets(results, sizeof(results), fp)) {
        char* line = strtok(results, "\n");
        if(line != NULL) {
            fields[fieldIndex] = strdup(trim_str(line));
        }
    }
    pclose(fp);
    ret = 0;
exit:
    amxc_string_clean(&cmd);
    return ret;
}

/**
 * @brief Callback function for the lsblk timer.
 *
 * @param timer The timer object.
 * @param priv Private data.
 */
static void lsblk_timer_cb(UNUSED amxp_timer_t* timer, UNUSED void* priv) {

    lsblk_info_t* lsblkinfo = (lsblk_info_t*) priv;

    when_null_trace(lsblkinfo, exit, ERROR, "lsblkinfo is NULL");

    do_lsblk_analysis(lsblkinfo->phyMedium, lsblkinfo->dev);
    amxc_var_delete(&lsblkinfo->dev);

exit:
    return;
}

/**
 * Perform lsblk analysis on the given physical medium.
 *
 * @param phyMedium The physical medium object.
 * @param dev The device information.
 */
void do_lsblk_analysis(amxd_object_t* phyMedium, amxc_var_t* dev) {
    FILE* fp = NULL;
    int rv = -1;
    char results[1024] = {0};
    char tmp[256] = "";
    char name[256] = "";
    const char* device = NULL;
    uint32_t nb_parts = 0;
    uint32_t capacity = 0;
    unsigned long long dev_size = 0;
    unsigned int i = 0, j = 0, found = 0;
    char* physicalmedium_path = NULL;
    amxc_string_t cmd;
    amxd_trans_t trans;
    amxd_trans_init(&trans);
    amxc_string_init(&cmd, 0);

    when_null_trace(phyMedium, exit, ERROR, "phyMedium is NULL");
    when_null_trace(dev, exit, ERROR, "dev is NULL");

    physicalmedium_path = amxd_object_get_path(phyMedium, AMXD_OBJECT_INDEXED);
    when_null_trace(physicalmedium_path, exit, ERROR, "Failed to get phyMedium path");

    device = amxc_var_dyncast(cstring_t, GET_ARG(dev, "device"));
    amxd_trans_select_pathf(&trans, "%s.", physicalmedium_path);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    // Get Physical Medium Name from LABEL,VENDOR
    while(j < 2 && found == 0) {
        when_false(is_disk_available(device), exit);
        amxc_string_setf(&cmd, LSBLK_DEV_LABEL, device, LSBLK_FEILDS[j++]);
        SAH_TRACEZ_INFO(ME, "Try %s", amxc_string_get(&cmd, 0));
        fp = popen(amxc_string_get(&cmd, 0), "r");
        when_null_trace(fp, exit, ERROR, "Failed to do lsblk analysis");
        if(fgets(results, sizeof(results), fp)) {
            char* line = strtok(results, "\n");
            if(line != NULL) {
                if(strlen(line)) {
                    strlcpy(tmp, line, sizeof(tmp));
                    char* token = strtok(line, " ");
                    if((token != NULL) && strlen(token)) {
                        found = 1;
                        break;
                    }
                    tmp[0] = '\0';
                }
            }
        }
        pclose(fp);
    }
    j = 0;
    i = 0;
    while(i < strlen(tmp) && tmp[i] == ' ') {
        i++;
    }
    while(i < strlen(tmp)) {
        if((tmp[i] == '\\') || (tmp[i] == '/')) {
            name[j++] = '_';
        } else if(tmp[i] != '\t') {
            name[j++] = tmp[i];
        }
        i++;
    }
    name[j] = '\0';
    trim_str(name);
    if(strlen(name) == 0) {
        int index = amxd_object_get_index(phyMedium);
        snprintf(name, sizeof(name), "%s_%d", DEFAULT_DEV_NAME, index);
    }
    amxd_trans_set_value(cstring_t, &trans, "Name", name);

    SAH_TRACEZ_NOTICE(ME, "Scanning Partitions...");

    when_false(is_disk_available(device), exit);

    amxc_string_setf(&cmd, LSBLK_CMD, device);
    fp = popen(amxc_string_get(&cmd, 0), "r");
    when_null_trace(fp, exit, ERROR, "Failed to do lsblk analysis");
    while(fgets(results, sizeof(results), fp) != NULL) {
        char* partFields[LSBLK_NB_FIELD];
        for(i = 0; i < LSBLK_NB_FIELD; i++) {
            partFields[i] = NULL;
        }

        SAH_TRACEZ_INFO(ME, "Lsblk: %s", results);
        partFields[LSBLK_NAME_FIELD] = strdup(trim_str(results));
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_UUID_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_FSTYPE_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_SIZE_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_TYPE_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_PARTTYPE_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_LABEL_FIELD, partFields)) {
            continue;
        }
        if(get_device_field(partFields[LSBLK_NAME_FIELD], LSBLK_PARTLABEL_FIELD, partFields)) {
            continue;
        }

        if(is_partition(partFields)) {
            nb_parts++;
            SAH_TRACEZ_INFO(ME, "Partition Number %d: Name: %s", nb_parts, partFields[LSBLK_NAME_FIELD]);
            dev_size = get_dev_size(partFields);
            capacity = (dev_size / 1024) / 1024;
            amxd_trans_set_value(uint32_t, &trans, "Capacity", capacity);
            amxd_trans_set_value(bool, &trans, "HotSwappable", true);
            rv = amxd_trans_apply(&trans, get_dm());
            when_failed_trace(rv, exit, ERROR, "Problem applying data model transaction - %i", rv);
            // Check the Part UUID
            if(!partFields[LSBLK_UUID_FIELD]) {
                partFields[LSBLK_UUID_FIELD] = partFields[LSBLK_NAME_FIELD];
            }
            amxd_object_t* logicalVolume = find_logicalvolume(partFields[LSBLK_UUID_FIELD]);
            if(logicalVolume == NULL) {
                logicalVolume = logicalvolume_create_object(partFields[LSBLK_UUID_FIELD]);
            }
            if(logicalVolume != NULL) {
                update_logicalvolume(phyMedium, logicalVolume, partFields);
                if(mount_volume(phyMedium, logicalVolume, partFields[LSBLK_NAME_FIELD]) == 0) {
                    // reload smb config
                    smb_reload_conf();
                }
            }
        }
        // free partFields
        for(i = 0; i < LSBLK_NB_FIELD; i++) {
            if(partFields[i] != NULL) {
                free(partFields[i]);
            }
        }
    }
    clean_ghost_logicalvolume();
    pclose(fp);
    if((nb_parts == 0) && (nbRetry-- != 0)) {
        goto redo;
    }
exit:
    free(physicalmedium_path);
    amxc_string_clean(&cmd);
    amxd_trans_clean(&trans);
    return;
redo:
    SAH_TRACEZ_ERROR(ME, "Partition not found... sleep a while before retry %d", nbRetry);
    free(physicalmedium_path);
    amxc_string_clean(&cmd);
    amxd_trans_clean(&trans);
    lsblk_info_t* new_lsblkinfo = NULL;
    new_lsblkinfo = (lsblk_info_t*) calloc(1, sizeof(lsblk_info_t));
    amxc_var_new(&new_lsblkinfo->dev);
    amxc_var_copy(new_lsblkinfo->dev, dev);
    new_lsblkinfo->phyMedium = phyMedium;

    amxp_timer_new(&lsblk_timer, lsblk_timer_cb, (void*) new_lsblkinfo);
    amxp_timer_start(lsblk_timer, 1000);
}
