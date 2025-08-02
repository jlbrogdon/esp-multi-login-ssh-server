/* openeth_connect.h
 *
 * Copyright (C) 2014-2024 wolfSSL Inc.
 *
 * This file is part of wolfSSH.
 *
 * wolfSSH is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfSSH is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with wolfSSH.  If not, see <http://www.gnu.org/licenses/>.
 */
#ifndef _OPENETH_CONNECT_H_
#define _OPENETH_CONNECT_H_

#include <esp_idf_version.h>
#include <esp_log.h>
#include <stdbool.h>

#define NETIF_DESC_ETH "netif_openeth"

bool openeth_ready(void);

int openeth_init(void);

#endif /* ifndef _OPENETH_CONNECT_H_ */
