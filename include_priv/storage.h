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
/**
 * @mainpage Overview
 * @version 1.0
 *
 * @section intro_sec Introduction
 *
 * This documentation presents the APIs used by storage service.
 *
 * The APIs expose the followings :
 *
 *  - Subscribe to the `tr181-usb` data model to receive notifications about the addition and removal of USB storage devices.
 *  - Manage the storage service data model.
 *  - Handle the mounting of device partitions.
 *  - Use the `checkdisk` binary to check for errors on each mounted volume.
 *  - Control the SMB daemon.
 *  - Provide the appropriate configuration for file sharing according to data model configuration updates made by the user via the Web UI.
 *
 *
 * @section copyright_sec Copyright
 *
 * SPDX-License-Identifier: BSD-2-Clause-Patent
 *
 * SPDX-FileCopyrightText: 2025 Sagemcom
 *
 * This code is subject to the terms of the BSD+Patent license.
 *
 * See LICENSE file for more details.
 *
 *
 * By using this library, third parties must ensure of their code is compatible with this license. Feel free to ask in case of doubt.
 *
 *
 *
 * @section changelog_sec Changelog
 *
 * Version 1.0 : First release of Storage Service limited data model
 *
 * @section architecture_sec Architecture overview
 *
 * @image html storage_overview.png "Architecture overview" width=1200px height=600px
 *
 * The global architecture can be represented by the above chart which is composed by the tr140-storage plugin that receives add/del notifications from tr181-usb and user configuration from Web UI to manager data model, the checkdisk binary that checks partitions errors for each mounted volume, and the mode-smb-amx that controls the SMB daemon and provides the adequate configuration for file sharing.
 *
 * @section usage_sec Usage Overview
 *
 * @subsection components_sec Components
 *
 * 1. **tr140-storage Plugin**:
 *   - Subscribes to the `tr181-usb` data model.
 *   - Manages the insertion, update, or removal of storage data model objects upon receiving notifications about USB storage devices.
 *   - Handles the mounting and unmounting of device partitions by retrieving partition information using open-source tools such as `lsblk` and `ntfs-3g`.
 *   - Performs error checks on newly created LogicalVolumes using `checkdisk` and `diskdev_cmds`, then updates the object's status accordingly.
 *
 * 2. **mod-smb-amx Module**:
 *   - Controls the SMB daemon and generates the file-sharing configuration.
 *   - Configures SMB sharing for an entire volume or a specific folder within the volume.
 *   - Supports configuring SMB sharing for authenticated users, groups of users, or guest access.
 *   - Allows setting SMB sharing with either read-only or read/write permissions for the shared content.
 *
 * @subsection workflow_sec Workflow
 *
 * 1. **USB Device Notifications**:
 *   - Upon receiving add and remove notifications of USB storage devices from `tr181-usb`, the plugin manages the storage data model objects.
 *   - For each newly created PhysicalMedium, the plugin handles the mounting and unmounting of device partitions.
 *
 * 2. **Partition Management**:
 *   - Retrieves partition information using tools like `lsblk` and `ntfs-3g`.
 *   - For each newly created LogicalVolume, performs error checks using `checkdisk` and `diskdev_cmds`.
 *
 * 3. **Configuration Updates**:
 *   - When a user configuration is applied via the Web UI, the plugin sends the necessary settings to the `mod-smb-amx` module.
 *   - The `mod-smb-amx` module generates the file-sharing configuration and controls the `ksmbd/cifsd` daemon.
 *
 * @subsection features_sec Features
 *
 * 1. **Mounting and Unmounting**:
 *   - Automatically mounts and unmounts device partitions.
 *   - Uses `lsblk` and `ntfs-3g` to retrieve partition information.
 *
 * 2. **Error Checking**:
 *   - Performs disk checks using `checkdisk` and `diskdev_cmds`.
 *   - Updates the status of LogicalVolumes based on the results of the disk checks.
 *
 * 3. **SMB Configuration**:
 *   - Configures SMB sharing for volumes and folders.
 *   - Supports authenticated user access, group access, and guest access.
 *   - Allows setting read-only or read/write permissions for shared content.
 *
 * 4. **FWController**:
 *   - By default mod-fw-amx will be used to open/close firewall ports for SMB protocol.
 *
 * The typical storage service usage flow is as follows:
 * 1. Upon receiving an Add/Del device notification from tr181-usb, the plugin manages the insertion, update, or removal of storage data model objects.
 * 2. For each newly created PhysicalMedium, the plugin handles the mounting and unmounting of the device's partitions by retrieving partition information using open-source tools such as lsblk and ntfs-3g.
 * 3. For each newly created LogicalVolume, which represents a device partition, the plugin performs error checks using checkdisk and diskdev_cmds, then updates the object's status accordingly.
 * 4. When a user configuration is applied via the Web UI, the plugin sends the necessary settings to the mod-smb-amx module, which generates the file-sharing configuration and controls the ksmbd/cifsd daemon.
 * 5. The mod-smb-amx module can configure SMB sharing either for an entire volume or for a specific folder within the volume.
 * 6. The mod-smb-amx can also set up SMB sharing for an authenticated user, a group of users, or for guest access.
 * 7. The mod-smb-amx supports configuring SMB sharing with either read-only or read/write permissions for the shared content.
 * 8. The mod-smb-amx starts or stops the ksmbd daemon using the following ksmbd script :
 *
   @code
 #!/bin/sh /etc/rc.common

   start() {
        if ! lsmod | grep ksmbd > /dev/null
        then
            insmod /lib/modules/$(uname -r)/ksmbd.ko
       fi
   }

   stop() {
       killall ksmbd.mountd
       ksmbd.control -s
       echo hard > /sys/class/ksmbd-control/kill_server
   }

   restart() {
       stop
       start
   }
   @endcode
 *
 * @section config_sec Configuration
 *
 * The following table lists the configuration required for the storage service:
 *
 * | Category              | Tokens                                                            | Default     |
 * |-----------------------|-------------------------------------------------------------------|-------------|
 * | `tr140-storageservice`| CONFIG_PACKAGE_tr140-storageservice                               | `yes`       |
 * |                       | CONFIG_AMX_TR140_STORAGE_SERVICE                                  | `yes`       |
 * |                       | CONFIG_AMX_TR140_STORAGE_SERVICE_FOLDER_AUTO_ADD_USB_DEVICES_ROOT | `yes`       |
 * |                       | CONFIG_AMX_TR140_STORAGE_SERVICE_ENABLE_NTFS_3G                   | `no`        |
 * |                       | CONFIG_AMX_TR140_STORAGE_SERVICE_RUN_AS_USER                      | `tr181_app` |
 * |                       | CONFIG_AMX_TR140_STORAGE_SERVICE_RUN_AS_GROUP                     | `tr181_app` |
 * |                       |                                                                   |             |
 * | `Kernel`              | CONFIG_EXT4_FS                                                    | `yes`       |
 * |                       | CONFIG_EXT3_FS                                                    | `yes`       |
 * |                       | CONFIG_FS_VFAT                                                    | `yes`       |
 * |                       | CONFIG_FS_FUSE                                                    | `yes`       |
 * |                       | CONFIG_FS_EXFAT                                                   | `yes`       |
 * |                       | CONFIG_HFS_FS                                                     | `yes`       |
 * |                       | CONFIG_HFSPLUS_FS                                                 | `yes`       |
 * |                       | CONFIG_NLS                                                        | `yes`       |
 * |                       | CONFIG_NLS_UTF8                                                   | `yes`       |
 * |                       | CONFIG_NLS_DEFAULT                                                | `iso8859-1` |
 * |                       | CONFIG_NLS_ISO8859_1                                              | `yes`       |
 * |                       | CONFIG_NLS_CODEPAGE_437                                           | `yes`       |
 * |                       | CONFIG_CRYPTO                                                     | `yes`       |
 * |                       | CONFIG_CRYPTO_MD4                                                 | `yes`       |
 * |                       | CONFIG_CRYPTO_MD5                                                 | `yes`       |
 * |                       | CONFIG_CRYPTO_HMAC                                                | `yes`       |
 * |                       | CONFIG_CRYPTO_ECB                                                 | `yes`       |
 * |                       | CONFIG_CRYPTO_LIB_DS                                              | `yes`       |
 * |                       | CONFIG_CRYPTO_SHA256                                              | `yes`       |
 * |                       | CONFIG_CRYPTO_CMAC                                                | `yes`       |
 * |                       | CONFIG_CRYPTO_SHA512                                              | `yes`       |
 * |                       | CONFIG_CRYPTO_CCM                                                 | `yes`       |
 * |                       | CONFIG_CRYPTO_GCM                                                 | `yes`       |
 * |                       | CONFIG_ASN1                                                       | `yes`       |
 * |                       | CONFIG_OID_REGISTRY                                               | `yes`       |
 * |                       | CONFIG_CRC32                                                      | `yes`       |
 *
 * @section test_sec Functional Tests
 *
 * - Plug USB storage device to the DUT.
 * - Check StorageService data model using ubus-cli.
 *
 * @subsection dm_sec Data Model
 * - The display result will look like below:
 *
   @code
   ubus-cli Device.Service.StorageService.?
   Device.Services.StorageService.1.LogicalVolume.1.

   Device.Services.StorageService.1.LogicalVolume.1.Capacity=100

   Device.Services.StorageService.1.LogicalVolume.1.Device="/dev/sda1"

   Device.Services.StorageService.1.LogicalVolume.1.Enable=1

   Device.Services.StorageService.1.LogicalVolume.1.EnableSMB=1

   Device.Services.StorageService.1.LogicalVolume.1.Encrypted=0

   Device.Services.StorageService.1.LogicalVolume.1.FileSystem="NTFS"

   Device.Services.StorageService.1.LogicalVolume.1.FolderNumberOfEntries=0

   Device.Services.StorageService.1.LogicalVolume.1.MountPoint="/mnt/sda1"

   Device.Services.StorageService.1.LogicalVolume.1.Name="IOT"

   Device.Services.StorageService.1.LogicalVolume.1.PhysicalReference="Device.Services.StorageService.PhysicalMedium.1."

   Device.Services.StorageService.1.LogicalVolume.1.SambaShareName="IOT"

   Device.Services.StorageService.1.LogicalVolume.1.Status="Online"

   Device.Services.StorageService.1.LogicalVolume.1.ThresholdLimit=0

   Device.Services.StorageService.1.LogicalVolume.1.ThresholdReached=0

   Device.Services.StorageService.1.LogicalVolume.1.UUID="28B2DD01B2DCD502"

   Device.Services.StorageService.1.LogicalVolume.1.UsedSpace=1

   StorageService.1.LogicalVolume.1.Folder.1.

   StorageService.1.LogicalVolume.1.Folder.1.Alias="cpe-Folder-3"

   StorageService.1.LogicalVolume.1.Folder.1.Enable=1

   StorageService.1.LogicalVolume.1.Folder.1.GroupAccessNumberOfEntries=0

   StorageService.1.LogicalVolume.1.Folder.1.Name="/mnt/sda1"

   StorageService.1.LogicalVolume.1.Folder.1.UserAccessNumberOfEntries=1

   StorageService.1.LogicalVolume.1.Folder.1.UserAccountAccess=2

   StorageService.1.LogicalVolume.1.Folder.1.Quota.

   StorageService.1.LogicalVolume.1.Folder.1.Quota.Capacity=0

   StorageService.1.LogicalVolume.1.Folder.1.Quota.Enable=0

   StorageService.1.LogicalVolume.1.Folder.1.Quota.ThresholdLimit=0

   StorageService.1.LogicalVolume.1.Folder.1.Quota.ThresholdReached=0

   StorageService.1.LogicalVolume.1.Folder.1.Quota.UsedSpace=0

   StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.

   StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Alias="cpe-UserAccess-1"

   StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Enable=1

   StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Permissions=7

   StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.UserReference="Device.Services.StorageService.1.UserAccount.1."

   Device.Services.StorageService.1.PhysicalMedium.1.

   Device.Services.StorageService.1.PhysicalMedium.1.Capacity=28804

   Device.Services.StorageService.1.PhysicalMedium.1.ConnectionType="USB 3.0"

   Device.Services.StorageService.1.PhysicalMedium.1.Device="/dev/sda"

   Device.Services.StorageService.1.PhysicalMedium.1.DeviceReference="Device.USB.USBHosts.Host.4.Device.1."

   Device.Services.StorageService.1.PhysicalMedium.1.FirmwareVersion=""

   Device.Services.StorageService.1.PhysicalMedium.1.Health="OK"

   Device.Services.StorageService.1.PhysicalMedium.1.HotSwappable=1

   Device.Services.StorageService.1.PhysicalMedium.1.InternalID="0951:0000:60A44CB463DFF36107539171"

   Device.Services.StorageService.1.PhysicalMedium.1.Manufacturer="Kingston"

   Device.Services.StorageService.1.PhysicalMedium.1.Model="0000"

   Device.Services.StorageService.1.PhysicalMedium.1.Name="Kingston"

   Device.Services.StorageService.1.PhysicalMedium.1.ProductClass="DataTraveler 3.0"

   Device.Services.StorageService.1.PhysicalMedium.1.Removable=1

   Device.Services.StorageService.1.PhysicalMedium.1.SMARTCapable=0

   Device.Services.StorageService.1.PhysicalMedium.1.SerialNumber="60A44CB463DFF36107539171"

   Device.Services.StorageService.1.PhysicalMedium.1.Status="Online"

   Device.Services.StorageService.1.PhysicalMedium.1.Uptime=1710263230

   Device.Services.StorageService.1.PhysicalMedium.1.Vendor=""

   Device.Services.StorageService.1.UserAccount.1.

   Device.Services.StorageService.1.UserAccount.1.Alias="prpluser"

   Device.Services.StorageService.1.UserAccount.1.AllowSMBAccess=1

   Device.Services.StorageService.1.UserAccount.1.Enable=1

   Device.Services.StorageService.1.UserAccount.1.Password=""

   Device.Services.StorageService.1.UserAccount.1.Username="prpluser"
   @endcode
 *
 *
 * @subsection smb_sec SMB Sharing
 *
 * @subsubsection dmconfig_sec Data model configuration
 * 1. The whole volume can be shared or a subdirectory (e,g. /mnt/sda1, /mnt/sda1/videos, ...)
 *   - nat_folder = 'ubus-cli Device.Services.StorageService.1.LogicalVolume.1.MountPoint'
 * 2. Create a folder and the user access
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.+
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.+
 * 3. Enable the share path
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.Name=$nas_folder
 * 4. Set the user access 0 for guest and 2 for user list
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccountAccess=2
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.UserReference=Device.Services.StorageService.1.UserAccount.1.
 * 5. Set the access rights 7 for read/write and 4 for read only
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Permissions=7
 * 6. Enable the share
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.Enable=1
 *    - ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Enable=1
 *
 * @subsubsection smbconfig_sec Generated SMB configuration
 * - When configured, the smb config file will look like below:
 *
   @code
   root@prplOS:/# cat /etc/ksmbd/ksmbd.conf
   [global]
        netbios name = PRPLOS
        workgroup = WORKGROUP
        server min protocol = SMB2_02
        server string = PRPLOS Sharing Files
        interfaces = br-lan
        bind interfaces only = yes
        ipc timeout = 10
        deadtime = 15
        map to guest = bad user
   [KINGSTON]
        comment = Share KINGSTON directory
        path = /mnt/sda1
        browseable = yes
        follow symlinks = no
        encoding = iso8859-1
        valid users = prpluser
        read only = yes
        write list = prpluser
   @endcode

 * @subsubsection smbaccess_sec Check access to the share
   @code
   :~$ smbclient -L 192.168.1.1
   Password for [XXXX.LOCAL]:

    Sharename       Type      Comment
    ---------       ----      -------
    ipc$            IPC       IPC share
    kingston        Disk      Share KINGSTON directory
   SMB1 disabled -- no workgroup available
   :~$
   :~$
   :~$ smbclient \\\\192.168.1.1\\kingston -U prpluser
   Password for [WORKGROUP\prpluser]:
   Try "help" to get a list of possible commands.
   smb: \> ls
   .                                   D        0  Thu Jan  1 01:00:00 2024
   ..                                  D        0  Thu Jan  1 01:00:00 2024
   videos                              D        0  Wed Jan 10 11:16:20 2024

   @endcode

 *
 *
 */
/**
 * @file   storage.h
 * @brief  Storage service APIs
 * @date   01/01/2025
 */

#ifndef __STORAGE_H__
#define __STORAGE_H__

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @file storage.h
 * @brief Header file for storage service functions and definitions.
 *
 * This file contains the declarations of functions and macros used in the storage service.
 * It includes functions for managing logical volumes, physical media, SMB controller, and main storage operations.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <mntent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/version.h>
#include <pwd.h>
#include <grp.h>
#include <ctype.h>
#include <stdint.h>
#if !defined(__GLIBC__) || (__GLIBC__ < 2) || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38) || !defined(__USE_MISC) || (__USE_MISC != 1)
/* __USE_MISC		Define things from 4.3BSD or System V Unix.*/
#include <bsd/string.h>
#endif
#include <limits.h>
#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxc/amxc_variant.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxo/amxo.h>
#include <amxm/amxm.h>
#include <amxd/amxd_transaction.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <netmodel/client.h>


#define LSBLK_CMD            "lsblk -nrb %s --output NAME"
#define LSBLK_PART_LABEL     "lsblk -nb /dev/%s -o LABEL"
#define LSBLK_DEV_LABEL      "lsblk -nb %s -o %s"
#define LSBLK_DEV_FIELD      "lsblk -nb /dev/%s -o %s"
#define DEFAULT_DEV_NAME     "DISK"
#define CHECK_DISK_BIN_NAME  "checkdisk"
#define FSCK_HFSPLUS         "fsck.hfsplus"
#define FSCK_HFSPLUS_OPT     "-fy"

#define DEV_STORAGE_CLASS    "08"
#define LSBLK_MAX_RETRY       3
#define LSBLK_NAME_FIELD      0
#define LSBLK_UUID_FIELD      1
#define LSBLK_FSTYPE_FIELD    2
#define LSBLK_SIZE_FIELD      3
#define LSBLK_TYPE_FIELD      4
#define LSBLK_PARTTYPE_FIELD  5
#define LSBLK_LABEL_FIELD     6
#define LSBLK_PARTLABEL_FIELD 7
#define LSBLK_NB_FIELD        8
#define EXFAT_PARTTYPE        "exfat"
#define NTFS_3G_PARTTYPE      "ntfs3"
#define STORAGEVOLUME_DEFAULT "DEFAULT_VOLUME"
#define XSTR_ENCODING_UTF8    "UTF-8"
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/*********************************************************************************
* LogicalVolume functions
*********************************************************************************/
/**
 * @brief Create a new instance in StorageService.*.LogicalVolume.
 *
 * @param uuid A unique key to identify the logical volume.
 * @return A pointer to the created object on success, null on failure.
 */
amxd_object_t* logicalvolume_create_object(const char* uuid);

/**
 * @brief Find a logical volume in StorageService.*.LogicalVolume.
 *
 * @param uuid A unique key to identify the logical volume.
 * @return A pointer to the found object on success, null on failure.
 */
amxd_object_t* find_logicalvolume(const char* uuid);

/**
 * @brief Delete a logical volume in StorageService.*.LogicalVolume.
 *
 * @param logicalvolume The object pointer to delete.
 * @return True on success, false on failure.
 */
int logicalvolume_delete_object(amxd_object_t* logicalvolume);

/**
 * @brief Update the volume Folders of with the logicalVolume information
 *
 * @param logicalVolume The object pointer to update its folders.
 */
void update_folders(amxd_object_t* logicalVolume);

/**
 * @brief Update a logical volume in StorageService.*.LogicalVolume.
 *
 * @param phyMedium The physical medium to be referenced by this logical volume.
 * @param logicalVolume The object pointer to update.
 * @param fields An array containing the logical volume parameters.
 */
void update_logicalvolume(amxd_object_t* phyMedium, amxd_object_t* logicalVolume, char** fields);

/**
 * @brief Mount a logical volume in StorageService.*.LogicalVolume.
 *
 * @param phyMedium The physical medium to be referenced by this logical volume.
 * @param logicalVolume The object pointer to mount.
 * @param name The directory name used to mount the logical volume.
 * @return 0 on success, non-zero on failure.
 */
int mount_volume(amxd_object_t* phyMedium, amxd_object_t* logicalVolume, const char* name);

/**
 * @brief Umount a logical volume in StorageService.*.LogicalVolume.
 *
 * @param logicalVolume The object pointer to umount.
 * @return 0 on success, non-zero on failure.
 */
int umount_volume(amxd_object_t* logicalVolume);

/**
 * @brief Get a unique name for the logical volume.
 *
 * @param uuid A unique key to identify the logical volume.
 * @param name The name of the logical volume to return. In case the name already exists, an index is added to this name.
 */
void get_uniq_name(char* name, char* uuid);
/**
 * @brief Get the partition type based on the filesystem.
 *
 * @param fileSystem The filesystem of the partition.
 * @return The partition type on success, a default value on failure.
 */
const char* get_part_type(const char* fileSystem);

/**
 * @brief Perform a disk check for errors.
 *
 * @param logicalVolume The object pointer to check.
 */
void do_disk_check(amxd_object_t* logicalVolume);

/**
 * @brief Set the partition used space.
 *
 * @param logicalVolume The object pointer.
 * @param mountPoint The mount directory used to calculate the used space.
 */
void set_fs_usedspace(amxd_object_t* logicalVolume, const char* mountPoint);

/**
 * @brief Clean ghost logical volumes whose physical medium reference no longer exists.
 */
void clean_ghost_logicalvolume(void);

/**
 * @brief Create a new instance in StorageService.*.LogicalVolume.*.Folder.
 *
 * @param logicalvolume The object pointer of the logical volume.
 * @param name A unique key to identify the folder.
 * @return A pointer to the created object on success, null on failure.
 */
amxd_object_t* folder_create_object(amxd_object_t* logicalvolume, const char* name);

/**
 * @brief Delete a logical volume in StorageService.*.LogicalVolume.*.Folder.
 *
 * @param logicalvolume The object pointer of the logical volume.
 * @param folder The object pointer to delete.
 * @return True on success, false on failure.
 */
int folder_delete_object(amxd_object_t* logicalvolume, amxd_object_t* folder);

#ifdef STORAGE_FEATURE_FOLDER_AUTO_ADD_DEVICE_ROOT
/**
 * @brief Add a logical volume name in Folder. This function is used to enable sharing the whole partition.
 *
 * @param logicalVolume The object pointer.
 * @param name The name of the folder.
 * @return True on success, false on failure.
 */
void add_root_folder(amxd_object_t* logicalVolume, const char* name);

/**
 * @brief Delete a logical volume name from Folder. This function is used to disable sharing the whole partition.
 *
 * @param logicalVolume The object pointer.
 * @return True on success, false on failure.
 */
void del_root_folder(amxd_object_t* logicalVolume);
#endif

/*********************************************************************************
* PhysicalMedium functions
*********************************************************************************/
/**
 * @brief Get the USB port number on which the device is attached.
 *
 * @param phyMedium The physical medium object pointer.
 * @return A port number.
 */
uint32_t get_port(amxd_object_t* phyMedium);

/**
 * @brief Get the USB host name.
 *
 * @param phyMedium The physical medium object pointer.
 * @return The USB host name.
 */
const char* get_usb_hostname(amxd_object_t* phyMedium);

/**
 * Get the device's name fomr the system path (e,g. /dev/sda1 will return sda1).
 *
 * @param device The device path.
 * @param fielddIndex The device field index.
 * @param fields The device name to return.
 * @return 0 on success, 1 on failure.
 */
void get_device_name(const char* device, char* device_name);

/**
 * @brief Perform lsblk command result analysis. This function will extract device and its volumes' information.
 *
 * @param phyMedium The physical medium object pointer.
 * @param dev Variable containing the system device name.
 */
void do_lsblk_analysis(amxd_object_t* phyMedium, amxc_var_t* dev);

/**
 * @brief Create a new instance in StorageService.*.PhysicalMedium.
 *
 * @param id A unique key to identify the physical medium.
 * @return A pointer to the created object on success, null on failure.
 */
amxd_object_t* physicalmedium_create_object(amxc_string_t* id);

/**
 * @brief Fill a physical medium parameters with the given device information.
 *
 * @param phyMedium The physical medium object pointer.
 * @param dev Variable containing the system device information.
 */
void fill_physicalmedium(amxd_object_t* phyMedium, amxc_var_t* dev);

/**
 * @brief Delete a physical medium in StorageService.*.PhysicalMedium.
 *
 * @param physicalmedium The object pointer to delete.
 * @return True on success, false on failure.
 */
int physicalmedium_delete_object(amxd_object_t* physicalmedium);

/**
 * @brief Find a physical medium in StorageService.*.PhysicalMedium.
 *
 * @param id A unique key to identify the physical medium.
 * @return A pointer to the found object on success, null on failure.
 */
amxd_object_t* find_physicalmedium(amxc_string_t* id);

/*********************************************************************************
* UserAccount functions
*********************************************************************************/

/**
 * @brief Find all user accounts at startup and add them to smb controller
 *
 */
void init_user_accounts(void);

/*********************************************************************************
* SMB controller functions
*********************************************************************************/
/**
 * @brief Destroy SMB firewall rules.
 */
void smb_destroy_firewall_rules(void);

/**
 * @brief Send start-stop command to the mod-smb-amx module.
 */
void smb_start_stop(void);

/**
 * @brief Send SMB reset configuration to the mod-smb-amx module.
 */
void smb_reset_conf(void);

/**
 * @brief Send SMB reload configuration to the mod-smb-amx module.
 */
void smb_reload_conf(void);

/**
 * @brief Send add user to the SMB controller
 *
 * @param args The pointer to the user config
 */
void smb_add_user(amxc_var_t* args);

/**
 * @brief Send update user to the SMB controller
 *
 * @param args The pointer to the user config
 */
void smb_update_user(amxc_var_t* args);

/**
 * @brief Add share to the SMB controller
 *
 * @param args The pointer to the share config
 */
void smb_add_share(amxc_var_t* args);

/*********************************************************************************
* Main storage functions
*********************************************************************************/
/**
 * @brief Trim a string and return the trimmed string.
 *
 * @param str The string to be trimmed.
 * @return The trimmed string.
 */
char* trim_str(char* str);

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume. is updated.
 *
 * @param data The variable representing the updated instance.
 */
void logicalvolume_changed(const amxc_var_t* const data);

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume.*.Folder. is updated.
 *
 * @param data The variable representing the updated instance.
 */
void folder_changed(UNUSED const amxc_var_t* const data);

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume.*.Folder.*.UserAccess is updated.
 *
 * @param data The variable representing the updated instance.
 */
void user_access_changed(UNUSED const amxc_var_t* const data);

/**
 * @brief Called when StorageService.*.UserAccount.*.Password is updated.
 *
 * @param data The variable representing the updated instance.
 */
void user_info_changed(const amxc_var_t* const data);

/**
 * @brief Called when an instance in StorageService.*.UserAccount. is updated.
 *
 * @param data The variable representing the updated instance.
 */
void useraccount_changed(const amxc_var_t* const data);

/**
 * @brief Called when an instance in StorageService.*.UserAccount. is added.
 *
 * @param data The variable representing the added instance.
 */
void user_added(const amxc_var_t* data);

/**
 * @brief The main function of the storage plugin.
 *
 * @param reason The reason for calling the main function.
 * @param dm The data model pointer.
 * @param parser The parser pointer.
 * @return An integer representing the result of the main function.
 */
int _main(int reason, amxd_dm_t* dm, amxo_parser_t* parser);

/**
 * @brief Get the data model pointer of storage.
 *
 * @return The data model pointer.
 */
amxd_dm_t* get_dm(void);

/**
 * @brief Get the parser pointer of storage.
 *
 * @return The parser pointer.
 */
amxo_parser_t* get_parser(void);

/**
 * @brief Get the config pointer of storage.
 *
 * @return The config pointer.
 */
amxc_var_t* get_config(void);

#ifdef __cplusplus
}
#endif

#endif // __STORAGE_H__
