/*******************************************************************************
 * florence2_socket.h
 *
 * History:
 *  2025/03/04  - [Ying-Jie Xue] created
 *
 *
 * Copyright (c) 2025 Ambarella International LP
 *
 * This file and its contents ( "Software" ) are protected by intellectual
 * property rights including, without limitation, U.S. and/or foreign
 * copyrights. This Software is also the confidential and proprietary
 * information of Ambarella International LP and its licensors. You may not use, reproduce,
 * disclose, distribute, modify, or otherwise prepare derivative works of this
 * Software or any portion thereof except pursuant to a signed license agreement
 * or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
 * In the absence of such an agreement, you agree to promptly notify and return
 * this Software to Ambarella International LP.
 *
 * This file includes sample code and is only for internal testing and evaluation.  If you
 * distribute this sample code (whether in source, object, or binary code form), it will be
 * without any warranty or indemnity protection from Ambarella International LP or its affiliates.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
 * MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 ******************************************************************************/

#ifndef __FLORENCE_SOCKET_H__
#define __FLORENCE_SOCKET_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <sys/socket.h>
#include <arpa/inet.h>

#define FLORENCE_DEFAULT_IP_ADDR    "127.0.0.1"
#define FLORENCE_DEFAULT_PORT       (5002)

#define FLORENCE_RECV_TIMEOUT       (2)
#define SOCKET_BUFF_SZIE            (4096)

typedef struct socket_params_s {
	int socket_server_fd = -1;
	int socket_client_fd = -1;
	struct sockaddr_in serv_addr;
	struct sockaddr_in clie_addr;
	socklen_t addr_len = sizeof(struct sockaddr_in);
} socket_params_t;

int florence2_create_tcp_server(socket_params_t *params, const char *ip, int port);
int florence2_tcp_recv_data(socket_params_t *params, char *buf);
int florence2_tcp_send_data(socket_params_t *params, char *buf);
void florence2_tcp_server_exit(socket_params_t *params);

#ifdef __cplusplus
}
#endif

#endif
