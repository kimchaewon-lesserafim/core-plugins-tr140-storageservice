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

#if !defined(__MOCK_NETMODEL_H__)
#define __MOCK_NETMODEL_H__

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include "netmodel/client.h"

bool __wrap_netmodel_initialize(void);

void __wrap_netmodel_cleanup(void);

netmodel_query_t* __wrap_netmodel_openQuery_getAddrs(const char* intf,
                                                     const char* subscriber,
                                                     const char* flag,
                                                     const char* traverse,
                                                     netmodel_callback_t handler,
                                                     void* userdata);

void __wrap_netmodel_closeQuery(netmodel_query_t* query);

#endif // __MOCK_NETMODEL_H__
