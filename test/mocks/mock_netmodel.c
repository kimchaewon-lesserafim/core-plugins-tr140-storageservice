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

#include "mock_netmodel.h"

#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char* address;
    const char* family;
    const char* flags;
    const char* netdev_name;
    const char* netmodel_intf;
} mock_netmodel_getAddrs_ip_t;

typedef struct {
    netmodel_callback_t handler;
    mock_netmodel_getAddrs_ip_t* ips;
} mock_netmodel_getAddrs_intf_t;

mock_netmodel_getAddrs_ip_t getAddr_ips_loopback[] = {
    {
        .address = "127.0.0.1",
        .family = "IPv4",
        .flags = "permanent",
        .netdev_name = "lo",
        .netmodel_intf = "ip-loopback",
    },
    {
        .address = "::1",
        .family = "IPv6",
        .flags = "permanent",
        .netdev_name = "lo",
        .netmodel_intf = "ip-loopback",
    },
    {
        0
    }
};

mock_netmodel_getAddrs_ip_t getAddr_ips_lan[] = {
    {
        .address = "192.168.1.1",
        .family = "IPv4",
        .flags = "permanent",
        .netdev_name = "br-lan",
        .netmodel_intf = "ip-lan",
    },
    {
        .address = "2a02:f0f0:f0:f0f0::1",
        .family = "IPv6",
        .flags = "permanent",
        .netdev_name = "br-lan",
        .netmodel_intf = "ip-lan",
    },
    {
        0
    }
};

typedef struct {
    mock_netmodel_getAddrs_intf_t loopback;
    mock_netmodel_getAddrs_intf_t lan;
} mock_netmodel_getAddrs_t;

typedef struct {
    void* init;
    mock_netmodel_getAddrs_t getAddrs;
} mock_netmodel_t;
static mock_netmodel_t mock_netmodel = {
    .getAddrs = {
        .loopback = {
            .handler = NULL,
            .ips = getAddr_ips_loopback,
        },
        .lan = {
            .handler = NULL,
            .ips = getAddr_ips_lan,
        },
    }
};

#define STR_HAS_PREFIX(str, prefix) (strncmp(str, prefix, strlen(prefix)) == 0)

bool __wrap_netmodel_initialize(void) {
    mock_netmodel.init = malloc(sizeof(void*)); // warn that netmodel is not cleaned by showing mem leak
    return true;
}

void __wrap_netmodel_cleanup(void) {
    free(mock_netmodel.init);
    return;
}

static void mock_load_getAddrs_intf(amxc_var_t* data, mock_netmodel_getAddrs_intf_t* interface) {
    assert_non_null(interface);
    for(mock_netmodel_getAddrs_ip_t* ip = interface->ips; ip->address != NULL; ip++) {
        amxc_var_t* var = amxc_var_add_new(data);
        amxc_var_set_type(var, AMXC_VAR_ID_HTABLE);
        amxc_var_add_key(cstring_t, var, "Address", ip->address);
        amxc_var_add_key(cstring_t, var, "Family", ip->family);
        amxc_var_add_key(cstring_t, var, "Flags", ip->flags);
        amxc_var_add_key(cstring_t, var, "NetDevName", ip->netdev_name);
        amxc_var_add_key(cstring_t, var, "NetModelIntf", ip->netmodel_intf);
    }
}

netmodel_query_t* __wrap_netmodel_openQuery_getAddrs(const char* intf,
                                                     const char* subscriber,
                                                     UNUSED const char* flag,
                                                     const char* traverse,
                                                     netmodel_callback_t handler,
                                                     void* userdata) {
    mock_netmodel_getAddrs_intf_t* interface = NULL;
    amxc_var_t data;
    amxc_var_init(&data);
    amxc_var_set_type(&data, AMXC_VAR_ID_LIST);

    assert_non_null(intf);
    assert_non_null(subscriber);
    assert_non_null(traverse);
    assert_non_null(handler);
    assert_true(strcmp(subscriber, "tr181-syslog") == 0);

    assert_true(STR_HAS_PREFIX(intf, "Device.IP.Interface.") || STR_HAS_PREFIX(intf, "Device.Logical.Interface."));

    if(strcmp(intf, "Device.IP.Interface.1") == 0) {
        interface = &mock_netmodel.getAddrs.loopback;
    } else if(strcmp(intf, "Device.Logical.Interface.1") == 0) {
        interface = &mock_netmodel.getAddrs.loopback;
    } else if(strcmp(intf, "Device.Logical.Interface.2") == 0) {
        interface = &mock_netmodel.getAddrs.lan;
    } else {
        fail_msg("No known interface given: %s", intf);
    }

    assert_non_null(interface);
    interface->handler = handler;
    mock_load_getAddrs_intf(&data, interface);
    handler("", &data, userdata);

    amxc_var_clean(&data);
    return malloc(sizeof(netmodel_query_t*));
}

void __wrap_netmodel_closeQuery(netmodel_query_t* query) {
    assert_non_null(query);
    free(query);
}

