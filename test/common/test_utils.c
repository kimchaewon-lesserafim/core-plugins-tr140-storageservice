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

#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <unistd.h>
#include <time.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>

#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>
#include <amxut/amxut_macros.h>

#include "../mocks/mock.h"
#include "test_utils.h"

#include "../mocks/mock.h"
#include "test_setup_teardown.h"
#include "storage.h"

typedef struct {
    amxc_htable_it_t it;
    char* subscriber;
    char* method;
    char* path;
} dummy_query_t;

static amxc_htable_t* query_table = NULL;

static amxd_status_t _getResult(amxd_object_t* object,
                                UNUSED amxd_function_t* func,
                                UNUSED amxc_var_t* args,
                                amxc_var_t* ret) {
    amxc_htable_it_t* it = NULL;
    dummy_query_t* q = NULL;
    char* path = NULL;
    char* end_of_path = NULL;

    path = amxd_object_get_path(object, AMXD_OBJECT_NAMED);
    end_of_path = strstr(path, ".Query");
    if(end_of_path != NULL) {
        *end_of_path = '\0';
    }

    it = amxc_htable_get(query_table, path);
    q = amxc_htable_it_get_data(it, dummy_query_t, it);
    assert_non_null(q);

    if(strcmp(q->method, "getFirstParameter") == 0) {
        amxc_var_set(cstring_t, ret, "eth0");
    }

    free(path);

    return amxd_status_ok;
}

static amxd_status_t _openQuery(UNUSED amxd_object_t* object,
                                UNUSED amxd_function_t* func,
                                amxc_var_t* args,
                                amxc_var_t* ret) {
    char* path = NULL;
    dummy_query_t* q = NULL;

    if(query_table == NULL) {
        amxc_htable_new(&query_table, 5);
    }

    q = calloc(1, sizeof(*q));
    q->subscriber = strdup(GETP_CHAR(args, "subscriber"));
    q->method = strdup(GETP_CHAR(args, "class"));
    path = amxd_object_get_path(object, AMXD_OBJECT_NAMED);
    amxc_htable_insert(query_table, path, &q->it);

    amxc_var_set(uint32_t, ret, 1);
    free(path);
    return amxd_status_ok;
}

static amxd_status_t _closeQuery(amxd_object_t* object,
                                 UNUSED amxd_function_t* func,
                                 UNUSED amxc_var_t* args,
                                 UNUSED amxc_var_t* ret) {
    char* path = NULL;
    amxc_htable_it_t* it = NULL;
    dummy_query_t* q = NULL;

    path = amxd_object_get_path(object, AMXD_OBJECT_NAMED);
    it = amxc_htable_take(query_table, path);
    q = amxc_htable_it_get_data(it, dummy_query_t, it);
    assert_non_null(q);

    amxc_htable_it_clean(&q->it, NULL);
    free(q->subscriber);
    free(q->path);
    free(q->method);
    free(q);

    if(amxc_htable_is_empty(query_table)) {
        amxc_htable_delete(&query_table, NULL);
    }

    free(path);

    return amxd_status_ok;
}

void test_init_dummy_fn_resolvers(amxo_parser_t* parser) {
    // NetModel
    amxo_resolver_ftab_add(parser, "getResult", AMXO_FUNC(_getResult));
    amxo_resolver_ftab_add(parser, "openQuery", AMXO_FUNC(_openQuery));
    amxo_resolver_ftab_add(parser, "closeQuery", AMXO_FUNC(_closeQuery));
}

void _test_trigger_wait(const char* signal) {
    amxp_sigmngr_emit_signal(NULL, signal, NULL);
}

char* read_file_to_string(const char* filename) {
    FILE* file = fopen(filename, "r");
    if(file == NULL) {
        // If the file cannot be opened, return NULL
        fail_msg("Error opening file");
        return NULL;
    }

    // Move to the end of the file to get the file size
    fseek(file, 0, SEEK_END);
    long unsigned file_size = ftell(file);
    fseek(file, 0, SEEK_SET);  // Rewind to the beginning of the file

    // Allocate memory for the file contents plus the null terminator
    char* content = (char*) malloc(file_size + 1);
    if(content == NULL) {
        fail_msg("Memory allocation failed");
        fclose(file);
        return NULL;
    }

    // Read the file contents into the allocated memory
    size_t bytes_read = fread(content, 1, file_size, file);
    if(bytes_read != file_size) {
        fail_msg("Error reading file");
        free(content);
        fclose(file);
        return NULL;
    }

    // Null-terminate the string
    content[file_size] = '\0';

    fclose(file);
    return content;
}
