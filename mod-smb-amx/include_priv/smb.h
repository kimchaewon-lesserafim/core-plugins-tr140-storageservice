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

#ifndef __MOD_SMB_AMX_H__
#define __MOD_SMB_AMX_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(__GLIBC__) || (__GLIBC__ < 2) || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38) || !defined(__USE_MISC) || (__USE_MISC != 1)
/* __USE_MISC		Define things from 4.3BSD or System V Unix.*/
#include <bsd/string.h>
#endif
#include <unistd.h>
#include <fcntl.h>
#include <ctype.h>
#include <iconv.h>
#include <errno.h>
#include <sys/stat.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxm/amxm.h>
#include <netmodel/client.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define MOD_NAME                      "mod-smb-amx"
#define SMB_CONF_FILE                 "/etc/ksmbd/ksmbd.conf"
#define KSMBD_MOD                     "/etc/init.d/ksmbd_mod"
#define SMB_BINARY                    "ksmbd.mountd"
#define SMBADMIN_BINARY               "ksmbd.adduser"
#define KSMBD_START_INTERVAL          1
#define SMB_CONF_FILE_NAME            "ksmbd.conf"
#define SMB_PSWD_FILE_NAME            "ksmbdpwd.db"
#define SMB_CONF_FILE_PATH            "/etc/ksmbd"
#define SMB_LOCK_FILE_PATH            "/var/tmp/ksmbd.lock"

#define SMB_DEFAULT_NETBIOS_NAME      "Prpl"
#define SMB_DEFAULT_SERVER_STRING     "%s Sharing Files"

#define SMB_MASK                      (2)
#define READ_MASK                     (4)
#define WRITE_MASK                    (2)
#define XSTR_ENCODING_UTF8            "UTF-8"
#define SMB_DB_ENTRY_SIZE             1024

/**
 * @brief Write the SMB share configuration to the file referenced by the given file descriptor.
 *
 * @param fp The file descriptor to write the configuration to.
 */
void write_shares_conf(UNUSED FILE* fp);

/**
 * @brief Create the SMB configuration file.
 */
void create_ksmbd_conf_file(void);

/**
 * @brief Add a user to the SMB database.
 *
 * @param username The username to add.
 * @param password The password for the user.
 * @return unsigned int 0 if successful, otherwise an error code.
 */
unsigned int add_user_to_db(const char* username, const char* password);

/**
 * @brief Update a user to the SMB database.
 *
 * @param old_username The old username to update.
 * @param new_username The username to update.
 * @param password The password for the user.
 * @return unsigned int 0 if successful, otherwise an error code.
 */
unsigned int update_user_in_db(const char* odl_username, const char* new_username, const char* password);

/**
 * @brief Remove a given user/password from the SMB database smbpasswd.db.
 *
 * @param name The name of the user to remove.
 * @return unsigned int The result of the operation.
 */
unsigned int del_user_from_db(const char* name);

#ifdef __cplusplus
}
#endif

#endif // __MOD_SMB_AMX_H__
