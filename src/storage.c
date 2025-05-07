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

typedef struct {
    amxd_dm_t* dm;
    amxo_parser_t* parser;
    amxm_shared_object_t* so;
} app_t;

static app_t app;

/**
 * Get the data model instance.
 *
 * @return Pointer to the data model instance.
 */
amxd_dm_t* get_dm(void) {
    return app.dm;
}

/**
 * Get the parser instance.
 *
 * @return Pointer to the parser instance.
 */
amxo_parser_t* get_parser(void) {
    return app.parser;
}

/**
 * Get the configuration.
 *
 * @return Pointer to the configuration variable.
 */
amxc_var_t* get_config(void) {
    amxo_parser_t* parser = get_parser();
    return parser != NULL ? &(parser->config) : NULL;
}

/**
 * Trim leading and trailing whitespace from a string.
 *
 * @param str The string to trim.
 * @return Pointer to the trimmed string.
 */
char* trim_str(char* str) {
    char* end = NULL;
    if(str == NULL) {
        return NULL;
    }
    while(isspace((unsigned char) *str)) {
        str++;
    }

    if(*str == 0) {
        return str;
    }

    end = str + strlen(str) - 1;
    while(end > str && isspace((unsigned char) *end)) {
        end--;
    }

    end[1] = '\0';
    return str;
}

/**
 * Handle changes to the LogicalVolume object.
 *
 * @param data The data associated with the change event.
 */
void logicalvolume_changed(const amxc_var_t* const data) {
    int index = 0;
    bool enable = false;
    amxd_object_t* logicalvolume = NULL;

    when_null_trace(data, exit, ERROR, "logicalvolume data is NULL");
    logicalvolume = amxd_dm_signal_get_object(get_dm(), data);

    when_null_trace(logicalvolume, exit, ERROR, "LogicalVolume object is NULL");
    index = amxd_object_get_index(logicalvolume);
    when_false_trace(index > 0, exit, ERROR, "Index of the LogicalVolume object is < 0.");

    enable = amxd_object_get_value(bool, logicalvolume, "Enable", NULL);
    if(enable) {
        char name[PATH_MAX];
        char* ref = amxd_object_get_value(cstring_t, logicalvolume, "PhysicalReference", NULL);
        char* device = amxd_object_get_value(cstring_t, logicalvolume, "Device", NULL);
        when_null_trace(ref, exit, ERROR, "Problem get PhysicalReference ");
        amxd_object_t* phyMedium = amxd_dm_findf(get_dm(), "%s", strstr(ref, "StorageService."));
        when_null_trace(phyMedium, exit, ERROR, "Problem amxd_dm_findf ");
        free(ref);
        device = amxd_object_get_value(cstring_t, logicalvolume, "Device", NULL);
        when_null_trace(device, exit, ERROR, "Problem get Device");
        get_device_name(device, name);
        mount_volume(phyMedium, logicalvolume, name);
        free(device);
    } else {
        umount_volume(logicalvolume);
    }
exit:
    smb_reload_conf();
}

/**
 * Handle changes to the Folder object.
 *
 * @param data The data associated with the change event.
 */
void folder_changed(UNUSED const amxc_var_t* const data) {
    smb_reload_conf();
}

/**
 * Handle changes to the UserAccess object.
 *
 * @param data The data associated with the change event.
 */
void user_access_changed(UNUSED const amxc_var_t* const data) {
    smb_reload_conf();
}

/**
 * Handle changes to the UserAccount object.
 *
 * @param data The data associated with the change event.
 */
void useraccount_changed(UNUSED const amxc_var_t* const data) {
    smb_reload_conf();
}

/**
 * Called when instances under `USB.USBHosts.Host.*Device.` are created.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
static void onAdd_subscription_callback(const char* const sig_name UNUSED,
                                        const amxc_var_t* const data,
                                        UNUSED void* const priv) {
    int rv = 0;
    char* ptr = NULL;
    const char* interfaceClass = NULL;
    char devPath[64] = {0};
    const char* path = NULL;
    amxc_var_t ret;
    amxc_var_init(&ret);
    when_null_trace(data, exit, ERROR, "Failed to get subscription data");
    path = GETP_CHAR(data, "path");
    when_null_trace(path, exit, ERROR, "Failed to get path");

    ptr = strstr(path, "Configuration");
    if(ptr == NULL) {
        SAH_TRACEZ_ERROR(ME, "Failed to find Device Configuration for %s", path);
        amxc_var_clean(&ret);
        goto exit;
    }
    memset(devPath, '\0', sizeof(devPath));
    strlcpy(devPath, path, ptr - path + 1);
    rv = amxb_get(amxb_be_who_has("USB."), devPath, 0, &ret, 10);
    if(rv) {
        SAH_TRACEZ_ERROR(ME, "Failed to amxb_get for %s", devPath);
        goto exit;
    }
    interfaceClass = GETP_CHAR(data, "parameters.InterfaceClass.to");
    when_null_trace(interfaceClass, exit, ERROR, "Failed to get InterfaceClass");
    if(strncmp(interfaceClass, DEV_STORAGE_CLASS, strlen(DEV_STORAGE_CLASS) + 1) == 0) {
        const amxc_var_t* usb_dm = amxc_var_get_first(&ret);
        const char* serialNumber = GET_CHAR(GET_ARG(usb_dm, devPath), "SerialNumber");
        uint32_t vendorID = GET_UINT32(GET_ARG(usb_dm, devPath), "VendorID");
        uint32_t productID = GET_UINT32(GET_ARG(usb_dm, devPath), "ProductID");
        const char* sysfsId = GET_CHAR(GET_ARG(usb_dm, devPath), "SysfsId");
        const char* sysDevName = GET_CHAR(GET_ARG(usb_dm, devPath), "SysDevName");
        const char* usbVersion = GET_CHAR(GET_ARG(usb_dm, devPath), "USBVersion");
        const char* deviceClass = GET_CHAR(GET_ARG(usb_dm, devPath), "DeviceClass");
        const char* manufacturer = GET_CHAR(GET_ARG(usb_dm, devPath), "Manufacturer");
        const char* productClass = GET_CHAR(GET_ARG(usb_dm, devPath), "ProductClass");
        const char* usbPort = GET_CHAR(GET_ARG(usb_dm, devPath), "USBPort");

        SAH_TRACEZ_NOTICE(ME, "Mass Storage %s-%s Added Usb:%s", sysfsId, sysDevName, usbVersion);

        // Format internalID
        amxc_string_t value;
        amxc_string_init(&value, 0);
        amxc_string_setf(&value, "%04x:%04x:%s", vendorID, productID, serialNumber);

        amxd_object_t* phyMedium = find_physicalmedium(&value);
        if(phyMedium == NULL) {
            phyMedium = physicalmedium_create_object(&value);
        }

        amxc_var_t dev;
        amxc_var_init(&dev);
        amxc_var_set_type(&dev, AMXC_VAR_ID_HTABLE);
        amxc_var_add_key(cstring_t, &dev, "deviceClass", deviceClass);
        amxc_var_add_key(cstring_t, &dev, "manufacturer", manufacturer);
        amxc_var_add_key(cstring_t, &dev, "productClass", productClass);
        amxc_var_add_key(cstring_t, &dev, "serialNumber", serialNumber);
        amxc_var_add_key(cstring_t, &dev, "USBVersion", usbVersion);
        amxc_string_setf(&value, "Device.%s", devPath);
        amxc_var_add_key(cstring_t, &dev, "devXPath", amxc_string_get(&value, 0));
        amxc_var_add_key(uint32_t, &dev, "vendorID", vendorID);
        amxc_var_add_key(uint32_t, &dev, "productID", productID);
        amxc_var_add_key(cstring_t, &dev, "device", sysDevName);
        amxc_var_add_key(cstring_t, &dev, "connectedPortXPath", usbPort);
        amxc_var_add_key(cstring_t, &dev, "interfaceClass", DEV_STORAGE_CLASS);

        if(phyMedium) {
            fill_physicalmedium(phyMedium, &dev);
        } else {
            SAH_TRACEZ_ERROR(ME, "Error: Mass Storage %s-%s failed to Add Usb:%s", sysfsId, sysDevName, usbVersion);
        }

        amxc_string_clean(&value);
        amxc_var_clean(&dev);
    }
exit:
    amxc_var_clean(&ret);
    return;
}

/**
 * Called when instances under `USB.USBHosts.Host.*Device.` are removed.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
static void onDelete_subscription_callback(const char* const sig_name UNUSED,
                                           const amxc_var_t* const data,
                                           UNUSED void* const priv) {
    const char* path = NULL;
    when_null_trace(data, exit, ERROR, "Failed to get subscription data");
    path = GETP_CHAR(data, "path");
    when_null_trace(path, exit, ERROR, "Failed to get path");

    if(strstr(path, "Configuration") == NULL) {
        amxc_var_t* params = GET_ARG(data, "parameters");
        const char* serialNumber = GETP_CHAR(params, "SerialNumber");
        uint32_t vendorID = GET_UINT32(params, "VendorID");
        uint32_t productID = GET_UINT32(params, "ProductID");
        const char* sysfsId = GET_CHAR(params, "SysfsId");
        const char* sysDevName = GET_CHAR(params, "SysDevName");
        const char* usbVersion = GET_CHAR(params, "USBVersion");

        // Format internalID
        amxc_string_t value;
        amxc_string_init(&value, 0);
        amxc_string_setf(&value, "%04x:%04x:%s", vendorID, productID, serialNumber);

        SAH_TRACEZ_NOTICE(ME, "Mass Storage %s-%s delete Usb:%s", sysfsId, sysDevName, usbVersion);
        amxd_object_t* phyMedium = find_physicalmedium(&value);
        if(phyMedium) {
            physicalmedium_delete_object(phyMedium);
        }

        amxc_string_clean(&value);
    }
exit:
    return;
}

/**
 * @brief
 * Function that lookup to USB.USBHosts.Host.*.Device. and update PhysicalMedium list
 *
 * @return 0 on success, non-zero on failure.
 */
static int scan_usb_storage_devices(void) {
    int rv = -1;
    amxc_var_t ret;
    amxc_var_t* device_list = NULL;
    amxb_bus_ctx_t* bus_ctx = amxb_be_who_has("USB.");

    when_null_trace(bus_ctx, exit, ERROR, "Failed to get amxb bus_ctx");

    amxc_var_init(&ret);
    rv = amxb_get(bus_ctx, "USB.USBHosts.Host.*.Device.", 0, &ret, 5);

    when_false_trace(rv == AMXB_STATUS_OK, exit, ERROR, "Failed to get USB.USBHosts.Host.*.Device.");

    device_list = amxc_var_get_first(&ret);
    when_null_trace(device_list, exit, ERROR, "Empty device list");

    SAH_TRACEZ_NOTICE(ME, "Updating PhysicalMedium list ...");

    amxc_var_for_each(device, device_list) {
        amxc_string_t value;
        amxc_var_t intf_var;
        amxc_string_init(&value, 0);
        amxc_var_init(&intf_var);

        const char* dev_path = amxc_var_key(device);
        const char* serialNumber = GET_CHAR(device, "SerialNumber");
        uint32_t vendorID = GET_UINT32(device, "VendorID");
        uint32_t productID = GET_UINT32(device, "SerialNumber");
        const char* sysfsId = GET_CHAR(device, "SysfsId");
        const char* sysDevName = GET_CHAR(device, "SysDevName");
        const char* usbVersion = GET_CHAR(device, "USBVersion");
        const char* deviceClass = GET_CHAR(device, "DeviceClass");
        const char* manufacturer = GET_CHAR(device, "Manufacturer");
        const char* productClass = GET_CHAR(device, "ProductClass");
        const char* usbPort = GET_CHAR(device, "USBPort");
        const char* interfaceClass = NULL;

        if((serialNumber == NULL) || (sysfsId == NULL) || (sysDevName == NULL) || (deviceClass == NULL) ||
           (usbVersion == NULL) || (manufacturer == NULL) || (productClass == NULL) || (usbPort == NULL)) {
            continue;
        }

        SAH_TRACEZ_ERROR(ME, "Mass Storage %s-%s Added Usb:%s", sysfsId, sysDevName, usbVersion);

        // Format internalID
        amxc_string_setf(&value, "%04x:%04x:%s", vendorID, productID, serialNumber);

        amxd_object_t* phyMedium = find_physicalmedium(&value);
        if(phyMedium == NULL) {
            phyMedium = physicalmedium_create_object(&value);
        }

        amxc_string_setf(&value, "%sConfiguration.*.Interface.", dev_path);
        rv = amxb_get(bus_ctx, amxc_string_get(&value, 0), 0, &intf_var, 1);
        if(rv == AMXB_STATUS_OK) {
            amxc_var_t* intf_list = amxc_var_get_first(&intf_var);
            if(intf_list == NULL) {
                continue;
            }
            amxc_var_for_each(intf, intf_list) {
                interfaceClass = GET_CHAR(intf, "InterfaceClass");
                if(interfaceClass != NULL) {
                    break;
                }
            }
            if((interfaceClass != NULL) && (strncmp(interfaceClass, DEV_STORAGE_CLASS, strlen(DEV_STORAGE_CLASS) + 1) == 0)) {
                amxc_var_t dev;
                amxc_var_init(&dev);
                amxc_var_set_type(&dev, AMXC_VAR_ID_HTABLE);
                amxc_var_add_key(cstring_t, &dev, "deviceClass", deviceClass);
                amxc_var_add_key(cstring_t, &dev, "manufacturer", manufacturer);
                amxc_var_add_key(cstring_t, &dev, "productClass", productClass);
                amxc_var_add_key(cstring_t, &dev, "serialNumber", serialNumber);
                amxc_var_add_key(cstring_t, &dev, "USBVersion", usbVersion);
                amxc_string_setf(&value, "Device.%s", dev_path);
                amxc_var_add_key(cstring_t, &dev, "devXPath", amxc_string_get(&value, 0));
                amxc_var_add_key(uint32_t, &dev, "vendorID", vendorID);
                amxc_var_add_key(uint32_t, &dev, "productID", productID);
                amxc_var_add_key(cstring_t, &dev, "device", sysDevName);
                amxc_var_add_key(cstring_t, &dev, "connectedPortXPath", usbPort);
                amxc_var_add_key(cstring_t, &dev, "interfaceClass", DEV_STORAGE_CLASS);

                fill_physicalmedium(phyMedium, &dev);
                amxc_var_clean(&dev);
            }
        }
        amxc_var_clean(&intf_var);
        amxc_string_clean(&value);
    }
exit:
    amxc_var_clean(&ret);
    return rv;
}

/**
 * Load a module.
 *
 * @param dir The directory containing the module.
 * @param module The module name.
 * @param controller The controller name.
 * @return True if the module was loaded successfully, false otherwise.
 */
static bool load_module(const char* dir, const char* module, const char* controller) {
    int rv = -1;
    const char* path = NULL;
    amxc_string_t path_str;
    amxc_string_init(&path_str, 0);

    when_null_trace(dir, exit, ERROR, "dir is NULL");
    when_null_trace(dir, exit, ERROR, "module is NULL");
    when_null_trace(dir, exit, ERROR, "controller is NULL");

    when_str_empty(module, exit);
    when_str_empty(dir, exit);

    amxc_string_setf(&path_str, "%s/%s.so", dir, module);
    path = amxc_string_get(&path_str, 0);

    SAH_TRACEZ_NOTICE(ME, "Load module[%s] for %s", path, controller);

    rv = amxm_so_open(&app.so, controller, path);
    if(rv != 0) {
        SAH_TRACEZ_ERROR(ME, "Failed to load module[%s]", path);
        goto exit;
    }

exit:
    amxc_string_clean(&path_str);
    return rv == 0;
}

/**
 * Load the SMB module.
 *
 * @param obj The data model object.
 * @return True if the module was loaded successfully, false otherwise.
 */
static bool load_smb_module(amxd_object_t* obj) {
    const char* module = amxc_var_constcast(cstring_t, amxd_object_get_param_value(obj, "SMBController"));
    const char* dir = GETP_CHAR(get_config(), "modules.storage-directory");

    return load_module(dir, module, "smb");
}

/**
 * Load the firewall module.
 *
 * @param obj The data model object.
 * @return True if the module was loaded successfully, false otherwise.
 */
static bool load_firewall_module(amxd_object_t* obj) {
    const char* module = amxc_var_constcast(cstring_t, amxd_object_get_param_value(obj, "FWController"));
    const char* dir = GETP_CHAR(get_config(), "modules.fw-directory");

    return load_module(dir, module, "fw");
}

/**
 * Load all necessary modules.
 *
 * @param obj The data model object.
 * @return True if all modules were loaded successfully, false otherwise.
 */
static bool load_modules(amxd_object_t* obj) {
    bool rv = true;

    rv &= load_smb_module(obj);
    rv &= load_firewall_module(obj);

    return rv;
}

/**
 * Unload all loaded modules.
 */
static void unload_modules(void) {
    app.so = NULL;
    amxm_close_all();
}

/**
 * Initialize the application.
 *
 * @param dm The data model instance.
 * @param parser The parser instance.
 * @return 0 on success, non-zero on failure.
 */
static int init(amxd_dm_t* dm, amxo_parser_t* parser) {
    int rv = -1;
    when_null_trace(dm, exit, ERROR, "dm is NULL");
    when_null_trace(parser, exit, ERROR, "parser is NULL");

    memset(&app, 0, sizeof(app));
    app.dm = dm;
    app.parser = parser;
    when_false_trace(netmodel_initialize(), exit, ERROR, "Failed to initialize libnetmodel!");

    rv = 0;
exit:
    return rv;
}

/**
 * Clean up the application.
 *
 * @return 0 on success.
 */
static int cleanup(void) {
    smb_destroy_firewall_rules();
    unload_modules();
    netmodel_cleanup();
    app.dm = NULL;
    app.parser = NULL;
    return 0;
}

/**
 * Application start callback.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _app_start(UNUSED const char* const sig_name,
                UNUSED const amxc_var_t* const data,
                UNUSED void* const priv) {
    int rv = 0;
    SAH_TRACEZ_NOTICE(ME, "app-start");
    load_modules(amxd_dm_findf(get_dm(), "StorageService."));
    init_user_accounts();

    rv = amxb_subscribe(amxb_be_who_has("USB."), "USB.USBHosts.Host.",
                        "notification == 'dm:object-changed' && path matches 'USB.USBHosts.Host.[0-9]+.Device.[0-9]+.Configuration.[0-9].Interface.[0-9].$' && contains('parameters.InterfaceClass')",
                        onAdd_subscription_callback,
                        NULL);
    if(rv != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Error subscribing to add USB.USBHosts.Host.*Device.");
    }

    rv = amxb_subscribe(amxb_be_who_has("USB."), "USB.USBHosts.Host.*.Device.",
                        "notification in ['dm:instance-removed']", onDelete_subscription_callback, NULL);
    if(rv != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Error subscribing to remove USB.USBHosts.Host.*Device.");
    }

    rv = scan_usb_storage_devices();
    if(rv != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Error scanning for USB device");
    }
    smb_start_stop();
}

/**
 * Main entry point for the application.
 *
 * @param reason The reason for the call.
 * @param dm The data model instance.
 * @param parser The parser instance.
 * @return 0 on success, non-zero on failure.
 */
int _main(int reason, amxd_dm_t* dm, amxo_parser_t* parser) {
    int retval = 0;
    switch(reason) {
    case AMXO_START:
        SAH_TRACEZ_NOTICE(ME, "entrypoint - start");
        retval = init(dm, parser);
        break;

    case AMXO_STOP:
        SAH_TRACEZ_NOTICE(ME, "entrypoint - stop");
        retval = cleanup();
        break;
    }

    return retval;
}
