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
#ifndef __STORAGE_DM_H__
#define __STORAGE_DM_H__

#include "storage.h"


#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume. is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _logicalvolume_changed(const char* const sig_name,
                            const amxc_var_t* const data,
                            void* const priv);

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume.*.Folder. is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _folder_changed(const char* const sig_name,
                     const amxc_var_t* const data,
                     void* const priv);

/**
 * @brief Called when an instance in StorageService.*.LogicalVolume.*.Folder.*.UserAccess is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _user_access_changed(const char* const sig_name,
                          const amxc_var_t* const data,
                          void* const priv);

/**
 * @brief Called when StorageService.*.UserAccount.*.Password is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _user_info_changed(const char* const sig_name,
                        const amxc_var_t* const data,
                        void* const priv);

/**
 * @brief Called when an instance in StorageService.*.UserAccount. is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _useraccount_changed(const char* const sig_name,
                          const amxc_var_t* const data,
                          void* const priv);

/**
 * Handle User account add new instance.
 *
 * @param sig_name The signal name.
 * @param data The data associated with the event.
 * @param priv Private data.
 */
void _useraccount_added(const char* const sig_name,
                        const amxc_var_t* data,
                        UNUSED void* const priv);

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
                                   UNUSED const amxc_var_t* const data,
                                   UNUSED amxc_var_t* const retval,
                                   UNUSED void* priv);
/**
 * @brief Called when StorageService.*.NetworkServer.SMBEnable is updated.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _smb_conf_changed(const char* const sig_name,
                       const amxc_var_t* const data,
                       void* const priv);

/**
 * @brief Called when print_event events are enabled in the config.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _print_event(const char* const sig_name,
                  const amxc_var_t* const data,
                  void* const priv);

/**
 * @brief Called when the plugin is started.
 *
 * @param sig_name A signal name.
 * @param data A vector containing changed data.
 * @param priv A private user data.
 *
 */
void _app_start(const char* const sig_name,
                const amxc_var_t* const data,
                void* const priv);

#ifdef __cplusplus
}
#endif

#endif // __STORAGE_DM_H__
