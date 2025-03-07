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
    amxd_object_t* logicalvolume = NULL;

    when_null_trace(data, exit, ERROR, "logicalvolume data is NULL");
    logicalvolume = amxd_dm_signal_get_object(get_dm(), data);

    when_null_trace(logicalvolume, exit, ERROR, "LogicalVolume object is NULL");
    index = amxd_object_get_index(logicalvolume);
    when_false_trace(index > 0, exit, ERROR, "Index of the LogicalVolume object is < 0.");

exit:
    return;
}

/**
 * Handle changes to the Folder object.
 *
 * @param data The data associated with the change event.
 */
void folder_changed(UNUSED const amxc_var_t* const data) {
}

/**
 * Handle changes to the UserAccess object.
 *
 * @param data The data associated with the change event.
 */
void user_access_changed(UNUSED const amxc_var_t* const data) {
}

/**
 * Handle changes to the UserAccount object.
 *
 * @param data The data associated with the change event.
 */
void useraccount_changed(UNUSED const amxc_var_t* const data) {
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
    SAH_TRACEZ_NOTICE(ME, "app-start");
    load_modules(amxd_dm_findf(get_dm(), "StorageService."));
    init_user_accounts();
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
