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

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <dirent.h>
#include <limits.h>
#include <debug/sahtrace.h>

#define ME "FS-CHECK"
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

const char* current_dir = ".";

int isValidDir (const char* dir);
int isBrowsable(const char* dir, unsigned int max_depth);


int main (int argc, char* argv[]) {
    int rv = 0;
    const char* dir = argc > 1 ? argv[1] : current_dir;

    /* Configure APP*/
    sahTraceOpen(ME, TRACE_TYPE_SYSLOG);
    sahTraceSetLevel(200);
    sahTraceAddZone(200, ME);

    rv = isBrowsable(dir, 1);
    SAH_TRACEZ_INFO(ME, "CheckDisk of %s %s", dir, rv? "FAILED":"SUCCEED");
    return rv;
}

int isValidDir (const char* dir) {
    int ret = 0;
    DIR* dp = NULL;
    struct dirent* entry = NULL;

    SAH_TRACEZ_INFO(ME, "Browsing %s", dir);
    if((dp = opendir(dir)) == NULL) {
        return -1;
    }

    while((entry = readdir(dp)) != NULL) {
        size_t len = PATH_MAX;
        char path[PATH_MAX] = {0};
        if(entry->d_type == DT_LNK) {
            // access() will return error if a sym link is broken. We only need to check that it exists
            continue;
        }
        //reset buffer
        memset(path, 0, len);

        len = strlen(dir) + strlen(entry->d_name) + 1;
        if(len > PATH_MAX) {
            ret = -1;
            break;
        }

        snprintf(path, len + 1, "%s/%s", dir, entry->d_name); // len +1 for the '/' char
        len = strlen(path);

        if(access(path, F_OK) != 0) {
            ret = -1;
            break;
        }
    }

    (void) closedir(dp);

    return ret;
}

int isBrowsable(const char* dir, unsigned int max_depth) {
    int ret = 0;
    DIR* dp = NULL;
    struct dirent* entry = NULL;
    if(max_depth == 0) {
        return ret;
    }

    if((dp = opendir(dir)) == NULL) {
        return -1;
    }

    while((entry = readdir(dp)) != NULL) {
        if((entry->d_type == DT_DIR) && (ret != -1)) {
            char path[PATH_MAX];

            if((strncmp(entry->d_name, ".", 1) == 0) || (strncmp(entry->d_name, "..", 2) == 0)) {
                continue;
            }

            snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name);
            if((ret = isValidDir(path)) != -1) {
                ret = isBrowsable(path, max_depth);
            }
        }
    }
    closedir(dp);
    return ret;
}
